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

	// BT - STEAM - Main thread only: StartListening after SteamGameServer_Init, StopListening before
	// SteamGameServer_Shutdown. Steam's validation replies are recorded there and picked up by logon threads.
	static void StartListening();
	static void StopListening();

private:
	// Handles Steam's verdict on the client (auth, license check, VAC status, etc...). Called on the logon thread.
	void OnValidateAuthTicketResponse(EAuthSessionResponse eAuthSessionResponse);


};