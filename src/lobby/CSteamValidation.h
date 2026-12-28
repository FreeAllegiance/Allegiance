#pragma once

// Ends what BeginAuthSession started. Until then Steam refuses the same player's next logon here. 0 means that there is no session.
void EndSteamSession(uint64_t steamID);

class CSteamValidation
{

private:
	DWORD			m_dwThreadID;
	CSQLQuery *		m_sqlQuery;
	CQLobbyLogonData *	m_lobbyLogonData;
	uint64_t		m_steamID = 0; // a copy, because Steam can answer after the data is gone
	int				m_characterID;
	volatile bool	m_bAuthenticationComplete = false; // set last, because this can be gone right after it
	volatile LONG	m_fAnswered = FALSE; // Steam's answer and the time limit can come together. Only the first one counts

public:
	CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLobbyLogonData * pqd);

	void BeginSteamAuthentication();

private:
	// Tells us a client has been authenticated and approved to play by Steam (passes auth, license check, VAC status, etc...)
	STEAM_GAMESERVER_CALLBACK(CSteamValidation, OnValidateAuthTicketResponse, ValidateAuthTicketResponse_t);

	void OnValidateAuthTicketResponse(CSteamID m_SteamID, EAuthSessionResponse eAuthSessionResponse, CSteamID ownerSteamID);


};