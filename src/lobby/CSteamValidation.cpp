#include "pch.h"

#include <inttypes.h>
#include <map>
#include <set>

// Steam replies run on whichever thread calls SteamGameServer_RunCallbacks(), which here is the main
// thread (CLobbyApp::ProcessMsgPump). Each logon thread used to register its own callback object, so the reply ran
// on the main thread against an object the logon thread could be destroying (e.g. after its 30 second timeout), and
// the main thread then left a critical section the logon thread had entered. Now a single listener, created and
// destroyed on the main thread, records the replies, and each logon thread polls for its own.
namespace
{
	class CAuthResultListener
	{
	public:
		STEAM_GAMESERVER_CALLBACK(CAuthResultListener, OnValidateAuthTicketResponse, ValidateAuthTicketResponse_t);
	};

	struct CAuthResultsLock
	{
		CRITICAL_SECTION cs;
		CAuthResultsLock()  { InitializeCriticalSection(&cs); }
		~CAuthResultsLock() { DeleteCriticalSection(&cs); }
	};

	CAuthResultsLock						g_authResultsLock;
	std::set<uint64>						g_authInProgress;				// Steam IDs with a logon waiting; guarded by g_authResultsLock
	std::map<uint64, EAuthSessionResponse>	g_authResults;					// replies for those only; guarded by g_authResultsLock
	CAuthResultListener *					g_pAuthResultListener = NULL;	// main thread only
	volatile LONG							g_stopping = 0;					// set once, at shutdown

	void CAuthResultListener::OnValidateAuthTicketResponse(ValidateAuthTicketResponse_t *pResponse)
	{
		// Only keep replies a logon is waiting for. Steam also sends this after a logon has timed out, or later
		// for an existing session (ticket cancelled, VAC ban); nobody would take those, so they would only pile up.
		uint64 steamID = pResponse->m_SteamID.ConvertToUint64();
		EnterCriticalSection(&g_authResultsLock.cs);
		if (g_authInProgress.count(steamID) != 0)
			g_authResults[steamID] = pResponse->m_eAuthSessionResponse;
		LeaveCriticalSection(&g_authResultsLock.cs);
	}

	// Starts waiting for this Steam ID's reply, clearing any stale one.
	void BeginAuthAttempt(uint64 steamID)
	{
		EnterCriticalSection(&g_authResultsLock.cs);
		g_authInProgress.insert(steamID);
		g_authResults.erase(steamID);
		LeaveCriticalSection(&g_authResultsLock.cs);
	}

	// Stops waiting: a reply that arrives from now on is dropped. Call before leaving the logon critical
	// section, so it can't end the next logon's attempt for the same Steam ID.
	void EndAuthAttempt(uint64 steamID)
	{
		EnterCriticalSection(&g_authResultsLock.cs);
		g_authInProgress.erase(steamID);
		g_authResults.erase(steamID);
		LeaveCriticalSection(&g_authResultsLock.cs);
	}

	bool TryTakeAuthResult(uint64 steamID, EAuthSessionResponse &response)
	{
		bool found = false;
		EnterCriticalSection(&g_authResultsLock.cs);
		std::map<uint64, EAuthSessionResponse>::iterator it = g_authResults.find(steamID);
		if (it != g_authResults.end())
		{
			response = it->second;
			g_authResults.erase(it);
			found = true;
		}
		LeaveCriticalSection(&g_authResultsLock.cs);
		return found;
	}
}

void CSteamValidation::StartListening()
{
	if (g_pAuthResultListener == NULL)
		g_pAuthResultListener = new CAuthResultListener();
}

void CSteamValidation::StopListening()
{
	delete g_pAuthResultListener;
	g_pAuthResultListener = NULL;
}

void CSteamValidation::RequestStop()
{
	InterlockedExchange(&g_stopping, 1);
}

bool CSteamValidation::IsStopping()
{
	return InterlockedCompareExchange(&g_stopping, 0, 0) != 0;
}

void CSteamValidation::FailLogon(const char * szReason)
{
	m_lobbyLogonData->fValid = false;
	m_lobbyLogonData->fRetry = false;
	m_lobbyLogonData->szReason = new char[strlen(szReason) + 1];
	m_lobbyLogonData->characterID = m_characterID;
	Strcpy(m_lobbyLogonData->szReason, szReason);
	EndAuthAttempt(m_lobbyLogonData->steamID);
	LeaveCriticalSection(g_pLobbyApp->GetLogonCS());
	PostThreadMessage(_Module.dwThreadID, wm_sql_querydone, (WPARAM)NULL, (LPARAM)m_sqlQuery);

	m_bAuthenticationComplete = true;
}

CSteamValidation::CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLobbyLogonData * pqd)
{
	m_dwThreadID = dwThreadID;
	m_sqlQuery = pQuery;
	m_lobbyLogonData = pqd;
	m_characterID = characterID;
}

void CSteamValidation::BeginSteamAuthentication()
{
	// A logon that was queued for the logon critical section when shutdown began must not call Steam.
	if (IsStopping() == true)
	{
		FailLogon("The lobby is shutting down. Please try again later.");
		return;
	}

	// Clear any stale reply for this user before asking, so the reply we wait for is ours. Every way out
	// below ends the attempt before leaving the logon critical section.
	BeginAuthAttempt(m_lobbyLogonData->steamID);

	EBeginAuthSessionResult result = SteamGameServer()->BeginAuthSession(m_lobbyLogonData->steamAuthTicket, m_lobbyLogonData->steamAuthTicketLength, m_lobbyLogonData->steamID);

	ZString responseMessage;

	switch (result)
	{
	case k_EBeginAuthSessionResultOK:
		responseMessage = "Authentication In Progress.";
		break;

	case k_EBeginAuthSessionResultInvalidTicket:
		responseMessage = "Couldn't begin authorization: Invalid Ticket.";
		break;

	case k_EBeginAuthSessionResultDuplicateRequest:
		responseMessage = "Couldn't begin authorization: Duplicate Request.";
		break;

	case k_EBeginAuthSessionResultInvalidVersion:
		responseMessage = "Couldn't begin authorization: Invalid Version.";
		break;

	case k_EBeginAuthSessionResultGameMismatch:
		responseMessage = "Couldn't begin authorization: Game Mismatch - You need to update to the latest version.";
		break;

	case k_EBeginAuthSessionResultExpiredTicket:
		responseMessage = "Couldn't begin authorization: Expired Ticket.";
		break;

	default:
		responseMessage = "Couldn't begin authorization: unknown error code returned: " + ZString((int)result);
		break;
	}

	if (result != k_EBeginAuthSessionResultOK)
	{
		// If we failed to start the Steam Auth, then give a query response now. Otherwise, the querey response will be triggered when call back succeeds.
		FailLogon(responseMessage);
		return;
	}

	// Hang around until steam responds. The main thread pumps Steam; we only pick up the recorded reply.
	// At shutdown the main thread stops pumping, so no reply is coming: stop waiting.
	for (int i = 0; i < 300 && m_bAuthenticationComplete == false && IsStopping() == false; i++)
	{
		EAuthSessionResponse response;
		if (TryTakeAuthResult(m_lobbyLogonData->steamID, response) == true)
		{
			OnValidateAuthTicketResponse(response);
			break;
		}

		Sleep(100);
	}

	if (m_bAuthenticationComplete == false)
	{
		if (IsStopping() == true)
			FailLogon("The lobby is shutting down. Please try again later.");
		else
			FailLogon("Timeout waiting for Authorization callback from Steam.");
	}
}

// Runs on the logon thread, which entered the logon critical section, so it is the thread that may leave it.
void CSteamValidation::OnValidateAuthTicketResponse(EAuthSessionResponse eAuthSessionResponse)
{
	char steamID[64];
	sprintf(steamID, "%" PRIu64, m_lobbyLogonData->steamID);


	ZString strSteamID = steamID;

	ZString responseText;

	switch (eAuthSessionResponse)
	{
	case k_EAuthSessionResponseOK:
		responseText = "Steam has verified the user is online, the ticket is valid and ticket has not been reused.";
		break;

	case k_EAuthSessionResponseUserNotConnectedToSteam:
		responseText = "The user in question is not connected to steam.";
		break;

	case k_EAuthSessionResponseNoLicenseOrExpired:
		responseText = "The license has expired.";
		break;

	case k_EAuthSessionResponseVACBanned:
		responseText = "The user is VAC banned for this game.";
		break;

	case k_EAuthSessionResponseLoggedInElseWhere:
		responseText = "The user account has logged in elsewhere and the session containing the game instance has been disconnected.";
		break;

	case k_EAuthSessionResponseVACCheckTimedOut:
		responseText = "VAC has been unable to perform anti-cheat checks on this user";
		break;

	case k_EAuthSessionResponseAuthTicketCanceled:
		responseText = "The ticket has been canceled by the issuer";
		break;

	case k_EAuthSessionResponseAuthTicketInvalidAlreadyUsed:
		responseText = "This ticket has already been used, it is not valid.";
		break;

	case k_EAuthSessionResponseAuthTicketInvalid:
		responseText = "This ticket is not from a user instance currently connected to steam.";
		break;

	case k_EAuthSessionResponsePublisherIssuedBan:
		responseText = "The user is banned for this game. The ban came via the web api and not VAC.";
		break;

	default:
		responseText = "Unknown response code: " + ZString((int)eAuthSessionResponse);
		break;
	}

	ZDebugOutput("Steam Validation Response Received for steamID: " + strSteamID + ", response code: " + ZString(eAuthSessionResponse)  + " - " + responseText + "\n");

	m_lobbyLogonData->fValid = eAuthSessionResponse == k_EAuthSessionResponseOK;
	m_lobbyLogonData->fRetry = false;
	m_lobbyLogonData->szReason = new char[strlen(responseText) + 1];
	m_lobbyLogonData->characterID = m_characterID;
	Strcpy(m_lobbyLogonData->szReason, responseText);
	EndAuthAttempt(m_lobbyLogonData->steamID);
	LeaveCriticalSection(g_pLobbyApp->GetLogonCS());
	PostThreadMessage(_Module.dwThreadID, wm_sql_querydone, (WPARAM)NULL, (LPARAM)m_sqlQuery);

	m_bAuthenticationComplete = true;
}