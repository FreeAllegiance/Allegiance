#pragma once

// Ends what BeginAuthSession started. Until then Steam refuses the same player's next logon here. 0 means that there is no session.
void EndSteamSession(uint64_t steamID);

class CSteamValidation
{

private:
	DWORD				m_dwThreadID;
	CSQLQuery *			m_sqlQuery;
	CQLogonStatsData *	m_logonStatsData;
	uint64_t			m_steamID = 0; // a copy, because Steam can answer after the data is gone
	int					m_characterID;
	bool				m_bAuthenticationComplete = false;
	ZString				m_responseText;
	bool				m_isValid = false;

public:
	CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLogonStatsData * pqd);

	void BeginSteamAuthentication();

private:
	RankID GetRankForSteamID(CSteamID steamID);

	// Tells us a client has been authenticated and approved to play by Steam (passes auth, license check, VAC status, etc...)
	STEAM_GAMESERVER_CALLBACK(CSteamValidation, OnValidateAuthTicketResponse, ValidateAuthTicketResponse_t);

	void OnValidateAuthTicketResponse(CSteamID m_SteamID, EAuthSessionResponse eAuthSessionResponse, CSteamID ownerSteamID);


};