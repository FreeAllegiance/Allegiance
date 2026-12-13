#pragma once

class CSteamValidation
{

private:
	DWORD				m_dwThreadID;
	CSQLQuery *			m_sqlQuery;
	CQLogonStatsData *	m_logonStatsData;
	int					m_characterID;
	bool				m_bAuthenticationComplete = false;
	ZString				m_responseText;
	bool				m_isValid = false;

public:
	CSteamValidation(DWORD dwThreadID, int characterID, CSQLQuery * pQuery, CQLogonStatsData * pqd);

	void BeginSteamAuthentication();

private:
	RankID GetRankForSteamID(CSteamID steamID);

	// Handles Steam's verdict on the client (auth, license check, VAC status, etc...). BT - STEAM - This is no
	// longer a Steam callback: SteamDispatcher receives the reply on the receive thread and this logon thread
	// picks it up, so a reply can never run against this object from another thread.
	void OnValidateAuthTicketResponse(EAuthSessionResponse eAuthSessionResponse);


};