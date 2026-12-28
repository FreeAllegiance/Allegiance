#include "pch.h"

#include <inttypes.h>

CSteamValidation::CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLogonStatsData * pqd)
{
	m_dwThreadID = dwThreadID;
	m_sqlQuery = pQuery;
	m_logonStatsData = pqd;
	m_characterID = characterID;
}

void CSteamValidation::BeginSteamAuthentication()
{
	// Claim this Steam ID's auth reply (clearing any stale one) and release it whatever way we leave.
	// While another logon for the same Steam ID is still waiting, this one is turned away as a duplicate,
	// without touching that logon's reply.
	struct AuthAttempt
	{
		uint64 steamID;
		bool claimed;
		explicit AuthAttempt(uint64 id) : steamID(id), claimed(SteamDispatcher::BeginAuthAttempt(id)) {}
		~AuthAttempt() { if (claimed) SteamDispatcher::EndAuthAttempt(steamID); }
	} attempt(m_logonStatsData->steamID);

	// Not claimed also covers a server that is shutting down; that is reported below.
	EBeginAuthSessionResult result = k_EBeginAuthSessionResultDuplicateRequest;
	if (attempt.claimed)
	{
		SteamDispatcher::CSteamCallScope steamCall;
		if (steamCall.Entered())
			result = SteamGameServer()->BeginAuthSession(m_logonStatsData->steamAuthTicket, m_logonStatsData->steamAuthTicketLength, m_logonStatsData->steamID);
	}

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
		responseMessage = "Couldn't begin authorization: Game Mismatch.";
		break;

	case k_EBeginAuthSessionResultExpiredTicket:
		responseMessage = "Couldn't begin authorization: Expired Ticket.";
		break;

	default:
		responseMessage = "Couldn't begin authorization: unknown error code returned: " + ZString((int)result);
		break;
	}

	if (result != k_EBeginAuthSessionResultOK && SteamDispatcher::IsShuttingDown())
		responseMessage = "Couldn't begin authorization: the server is shutting down.";

	if (result != k_EBeginAuthSessionResultOK)
	{
		// If we failed to start the Steam Auth, then give a query response now. Otherwise, the querey response will be triggered when call back succeeds.
		m_logonStatsData->fValid = result == k_EBeginAuthSessionResultOK;
		m_logonStatsData->fRetry = false;
		//m_logonStatsData->szReason = new char[strlen(responseMessage) + 1];
		m_logonStatsData->characterID = m_characterID;
		
		Strcpy(m_logonStatsData->szReason, responseMessage);
		//LeaveCriticalSection(g_pLobbyApp->GetLogonCS());
		PostThreadMessage(m_dwThreadID, wm_sql_querydone, (WPARAM)NULL, (LPARAM)m_sqlQuery);

		m_bAuthenticationComplete = true;
		return;
	}

	// Hang around until steam responds. This is a logon thread: it must not pump Steam itself. The receive
	// thread pumps and SteamDispatcher stores the reply, which we pick up here.
	for (int i = 0; i < 300 && m_bAuthenticationComplete == false && SteamDispatcher::IsShuttingDown() == false; i++)
	{
		EAuthSessionResponse response;
		if (SteamDispatcher::TryTakeAuthResult(m_logonStatsData->steamID, response) == true)
		{
			OnValidateAuthTicketResponse(response);
			break;
		}

		Sleep(100);
	}

	if (m_bAuthenticationComplete == false)
	{
		responseMessage = "Timeout waiting for Authorization callback from Steam.";

		m_logonStatsData->fValid = false;
		m_logonStatsData->fRetry = false;
		//m_logonStatsData->szReason = new char[strlen(responseMessage) + 1];
		m_logonStatsData->characterID = m_characterID;
		Strcpy(m_logonStatsData->szReason, responseMessage);
		//LeaveCriticalSection(g_pLobbyApp->GetLogonCS());
		PostThreadMessage(m_dwThreadID, wm_sql_querydone, (WPARAM)NULL, (LPARAM)m_sqlQuery);
	}
	else
	{
		if (strlen(m_logonStatsData->szPassword) == 0)
			strcpy(m_logonStatsData->szPassword, "PORKPORKPORK1234");

		// Kick off the rank retrieval from the lobby. The response from that request will complete the client logon, and then the user will be allowed into the server.
		/*BEGIN_PFM_CREATE(g.fmLobby, pfmPlayerRank, LS, PLAYER_RANK)
		FM_VAR_PARM(PCC(m_logonStatsData->szCharacterName), CB_ZTS)
		FM_VAR_PARM(PCC(responseText), CB_ZTS)
		FM_VAR_PARM(PCC(m_logonStatsData->szPassword), CB_ZTS)
		FM_VAR_PARM(PCC(m_logonStatsData->szCDKey), CB_ZTS)
		END_PFM_CREATE

		pfmPlayerRank->characterID = m_logonStatsData->characterID;
		pfmPlayerRank->fCanCheat = m_logonStatsData->fCanCheat;
		pfmPlayerRank->fRetry = m_logonStatsData->fRetry;
		pfmPlayerRank->dwCookie = m_logonStatsData->dwCookie;
		pfmPlayerRank->fValid = eAuthSessionResponse == k_EAuthSessionResponseOK;
		pfmPlayerRank->dwConnectionID = m_logonStatsData->dwConnectionID;
		g.fmLobby.SendMessages(g.fmLobby.GetServerConnection(), FM_GUARANTEED, FM_FLUSH);*/

		// The receive thread found a failed DRM check but left the developer bypass to us: Steam only answers
		// group requests for authenticated users, and this thread can wait for the answer without stalling anyone.
		if (m_isValid == true && m_logonStatsData->fDrmFailed == true
			&& CSteamUserGroupStatus::IsMemberOfDevelopersGroup(CSteamID(m_logonStatsData->steamID), 3000) == false)
		{
			debugf("steam DRM check failed: %s\n", m_logonStatsData->szDrmHash);

			m_isValid = false;
			m_logonStatsData->fRetry = false;
			m_responseText = "Your client has failed a DRM check. Please go back to your Steam app and reverify your installation. This action has been logged.";

			// The auth session started above succeeded; the user is not joining, so close it.
			SteamDispatcher::CSteamCallScope steamCall;
			if (steamCall.Entered())
				SteamGameServer()->EndAuthSession(CSteamID(m_logonStatsData->steamID));
		}

		strcpy(m_logonStatsData->szReason, m_responseText);

		m_logonStatsData->characterID = m_logonStatsData->characterID;
		m_logonStatsData->fCanCheat = m_logonStatsData->fCanCheat;
		m_logonStatsData->fRetry = m_logonStatsData->fRetry;
		m_logonStatsData->dwCookie = m_logonStatsData->dwCookie;
		m_logonStatsData->fValid = m_isValid;
		m_logonStatsData->dwConnectionID = m_logonStatsData->dwConnectionID;

		if (m_isValid == true)
			m_logonStatsData->rank = GetRankForSteamID(m_logonStatsData->steamID);
		else
			m_logonStatsData->rank = 0;

		m_logonStatsData->sigma = 0;
		m_logonStatsData->mu = 0;
		m_logonStatsData->commandRank = 0;
		m_logonStatsData->commandSigma = 0;
		m_logonStatsData->commandMu = 0;

		PostThreadMessage(g.idReceiveThread, wm_sql_querydone, (WPARAM)NULL, (LPARAM)m_sqlQuery);
	}

}

void CSteamValidation::OnValidateAuthTicketResponse(EAuthSessionResponse eAuthSessionResponse)
{
	char steamID[64];
	sprintf(steamID, "%" PRIu64, m_logonStatsData->steamID);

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

	m_responseText = responseText;
	m_isValid = eAuthSessionResponse == k_EAuthSessionResponseOK;

	m_bAuthenticationComplete = true;
}



RankID CSteamValidation::GetRankForSteamID(CSteamID steamID)
{
	// Runs on the logon thread, so it must not own a Steam call result or pump Steam.
	// The receive thread sends the request and records the reply; we wait for it here.
	return CSteamAchievements::GetRankFromAnyThread(steamID);
}