#pragma once

class CSteamValidation
{

private:
	DWORD			m_dwThreadID;
	CSQLQuery *		m_sqlQuery;
	CQLobbyLogonData *	m_lobbyLogonData;
	int				m_characterID;
	bool			m_bAuthenticationComplete = false;

public:
	CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLobbyLogonData * pqd);

	void BeginSteamAuthentication();

	// Main thread only: StartListening after SteamGameServer_Init, StopListening before
	// SteamGameServer_Shutdown. Steam's validation replies are recorded there and picked up by logon threads.
	static void StartListening();
	static void StopListening();

	// Shutdown: RequestStop (main thread) makes logon threads give up without calling Steam again.
	static void RequestStop();
	static bool IsStopping();

private:
	// Handles Steam's verdict on the client (auth, license check, VAC status, etc...). Called on the logon thread.
	void OnValidateAuthTicketResponse(EAuthSessionResponse eAuthSessionResponse);

	// Refuses the logon with this reason, ends the attempt, leaves the logon critical section and hands the query back.
	void FailLogon(const char * szReason);


};