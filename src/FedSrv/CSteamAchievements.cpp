#include "pch.h"

#include <inttypes.h> // BT - STEAM
#include <algorithm>

// BT - STEAM

CSteamAchievements::CSteamAchievements(CSteamID &steamID) :
	m_steamID(steamID),
	m_dwLastStatsWait(0),
	m_gotStatsStoredResponse(false),
	m_gotSuccessfulStatsStoredResponse(false),
    m_nanAchievementEarned(false),
	m_pendingStatDeltas(),
	m_hasPendingStats(false)
{
	sprintf(m_szSteamID, "%" PRIu64, steamID.ConvertToUint64());

	// Do not call InitiateStatsRequest() from here, the constructor must complete first
}

CSteamAchievements::~CSteamAchievements()
{
	// The player is leaving: last chance for awards still waiting for the stats.
	if (m_hasPendingStats == true && SteamDispatcher::IsShuttingDown() == false && SteamDispatcher::IsPumpThread() == true)
		FlushPendingStats();

	if (m_hasPendingStats == true)
		debugf("CSteamAchievements (%s) - stats never arrived from Steam; pending awards dropped.\n", m_szSteamID);
}

bool CSteamAchievements::AreStatsLoaded()
{
	if (SteamDispatcher::GetUserStatsState(m_steamID) == SteamDispatcher::StatsLoaded)
		return true;

	// No-op if a request is already in flight.
	SteamDispatcher::RequestUserStats(m_steamID, false);
	return false;
}

void CSteamAchievements::FlushPendingStats()
{
	if (m_hasPendingStats == false || AreStatsLoaded() == false)
		return;

	m_hasPendingStats = false;

	std::vector<EAchievements> achievements;
	achievements.swap(m_pendingAchievements);

	int deltas[g_nMaximumSteamStatCount];
	memcpy(deltas, m_pendingStatDeltas, sizeof(deltas));
	memset(m_pendingStatDeltas, 0, sizeof(m_pendingStatDeltas));

	for (size_t i = 0; i < achievements.size(); i++)
		SetAchievement(achievements[i]);

	for (int i = 0; i < g_nMaximumSteamStatCount; i++)
	{
		if (deltas[i] > 0)
			ApplyStatDelta((EStats)i, deltas[i]);
	}

	SaveStats();
}

void CSteamAchievements::AddToStat(EStats theStat, int delta)
{
	if (delta <= 0)
		return;

	if (AreStatsLoaded() == true)
	{
		ApplyStatDelta(theStat, delta);
		return;
	}

	m_pendingStatDeltas[theStat] += delta;
	m_hasPendingStats = true;
}

void CSteamAchievements::ApplyStatDelta(EStats theStat, int delta)
{
	int tempStat;
	if (GetStat(theStat, &tempStat) == false) // only set the stat if get passes, otherwise we risk resetting it
		return;

	int newValue = tempStat + delta;
	SetStat(theStat, newValue);

	switch (theStat)
	{
	case EStats::MINER_KILLS:
		if (newValue >= 50)
			SetAchievement(EAchievements::KILL_50_MINERS_1_16);
		break;

	case EStats::FORCE_EJECT:
		if (newValue >= 100)
			SetAchievement(EAchievements::FORCE_100_EJECTS_1_15);
		break;

	case EStats::SUM_SCORE_2:
		CheckRank(newValue);
		break;

	case EStats::PLAYER_WINS:
		if (newValue >= 10)
			SetAchievement(EAchievements::WIN_10_GAMES_1_17);
		if (newValue >= 50)
			SetAchievement(EAchievements::WIN_50_GAMES_1_18);
		if (newValue >= 100)
			SetAchievement(EAchievements::WIN_100_GAMES_1_19);
		break;
	}
}


void CSteamAchievements::InitiateStatsRequest()
{
	// Do not block here. The login process takes long enough that the stats should have arrived before
	// anything needs them. SteamDispatcher owns the request and its reply (see CSteamDispatcher.h).
	SteamDispatcher::RequestUserStats(m_steamID, false);
}


// Always use this to ensure that stats are available before you try to get or set anything. Because the stats
// are requested when the user logs in, this should almost always return immediately.
//
// This runs on the receive thread, so every millisecond spent here freezes the whole server. It used
// to send a new request and spin for up to 10 seconds on *every* call while stats were missing. Now a missing
// request is re-sent at most once at a time, and the wait is short and happens at most once per 30 seconds per
// player; after that, calls fail fast until Steam answers.
bool CSteamAchievements::InitiateStatsRequestAndWaitForStatsFromSteamServer()
{
	const DWORD c_dwMaxWaitMs = 1000;
	const DWORD c_dwWaitCooldownMs = 30 * 1000;

	if (SteamDispatcher::GetUserStatsState(m_steamID) == SteamDispatcher::StatsLoaded)
		return true;

	// No-op if a request is already in flight.
	SteamDispatcher::RequestUserStats(m_steamID, false);

	DWORD dwNow = GetTickCount();
	if (m_dwLastStatsWait == 0 || dwNow - m_dwLastStatsWait > c_dwWaitCooldownMs)
	{
		m_dwLastStatsWait = dwNow | 1; // never 0, which means "never waited"

		DWORD dwStart = GetTickCount();
		while (SteamDispatcher::GetUserStatsState(m_steamID) == SteamDispatcher::StatsPending
			&& GetTickCount() - dwStart < c_dwMaxWaitMs)
		{
			SteamDispatcher::WaitStep(10);
		}
	}

	return SteamDispatcher::GetUserStatsState(m_steamID) == SteamDispatcher::StatsLoaded;
}

bool CSteamAchievements::GetStat(EStats theStat, int * pVal)
{
	// Must block until steam triggers the callback before you can actually use the stats. 
	InitiateStatsRequestAndWaitForStatsFromSteamServer();

	if (SteamGameServerStats()->GetUserStat(m_steamID, m_Stats[theStat], pVal) == false)
	{
		debugf("SteamGameServerStats()->GetUserStat (%s) - response not recieved from Steam Server\n", m_szSteamID);
		return false;
	}
	return true;
}

bool CSteamAchievements::SetStat(EStats theStat, int val)
{
	// Must block until steam triggers the callback before you can actually use the stats. 
	if (InitiateStatsRequestAndWaitForStatsFromSteamServer() == false)
	{
		debugf("InitiateStatsRequestAndWaitForStatsFromSteamServer (%s) - response not recieved from Steam Server\n", m_szSteamID);
		return false;
	}

	if (SteamGameServerStats()->SetUserStat(m_steamID, m_Stats[theStat], val) == false)
	{
		debugf("SteamGameServerStats()->SetUserStat (%s) - Failed to set stat.\n", m_szSteamID);
		return false;
	}
	return true;
}

bool CSteamAchievements::GetAchievement(EAchievements achievement)
{
	bool toReturn;

	// Must block until steam triggers the callback before you can actually use the stats. 
	InitiateStatsRequestAndWaitForStatsFromSteamServer();

	if (SteamGameServerStats()->GetUserAchievement(m_steamID, m_Achievements[achievement], &toReturn) == false)
	{
		debugf("SteamGameServerStats()->GetUserAchievement (%s) - response not recieved from Steam Server\n", m_szSteamID);
		return false;
	}
	return true;
}
bool CSteamAchievements::SetAchievement(EAchievements achievement)
{
	// Must have the stats from Steam before you can change them. Don't wait for them (this is the receive
	// thread): keep the award, and FlushPendingStats grants and stores it once they arrive.
	if (AreStatsLoaded() == false)
	{
		if (std::find(m_pendingAchievements.begin(), m_pendingAchievements.end(), achievement) == m_pendingAchievements.end())
			m_pendingAchievements.push_back(achievement);
		m_hasPendingStats = true;

		debugf("CSteamAchievements (%s) - stats not loaded yet; achievement %d will be granted when they arrive.\n", m_szSteamID, (int)achievement);
		return false;
	}

	// Now that we have the stats back from the server, we can update them.
	if (SteamGameServerStats()->SetUserAchievement(m_steamID, m_Achievements[achievement]) == false)
	{
		debugf("SteamGameServerStats()->SetUserAchievement (%s) - Could not set achievement for user.\n", m_szSteamID);
		return false;
	}

	return true;
}

bool CSteamAchievements::SaveStats()
{
	// Nothing can have changed before the stats are loaded; what is waiting for them is stored when it is applied.
	if (AreStatsLoaded() == false)
		return false;

	SteamAPICall_t hSteamApiCall = SteamGameServerStats()->StoreUserStats(m_steamID);
	m_UserStatsStoredCallResult.Set(hSteamApiCall, this, &CSteamAchievements::OnUserStatsStored);

	return true;

	// No Need to block, Steam will guarantee completion after this point.

	//// Timeout after 10 seconds.
	//for (int i = 0; i < 100 && m_gotStatsStoredResponse == false; i++)
	//{
	//	SteamGameServer_RunCallbacks();
	//	Sleep(100);
	//}

	//if (m_gotStatsStoredResponse == false)
	//{
	//	debugf("SteamGameServerStats()->StoreUserStats - response not received from Steam server.\n");
	//	return false;
	//}

	//if (m_gotSuccessfulStatsStoredResponse == false)
	//{
	//	debugf("SteamGameServerStats()->StoreUserStats - unsuccessful response storing steam stats for user to steam.");
	//	return false;
	//}

	//return true;
}

void CSteamAchievements::OnUserStatsStored(GSStatsStored_t *pCallback, bool bIOFailure)
{
	// we may get callbacks for other games' stats arriving, ignore them
	if (m_steamID == pCallback->m_steamIDUser)
	{
		if (k_EResultOK == pCallback->m_eResult)
		{
			m_gotSuccessfulStatsStoredResponse = true;
			debugf("OnUserStatsStored(): Stored stats for Steam (%s) \n", m_szSteamID);
		}
		else
		{
			char buffer[128];
			_snprintf(buffer, 128, "OnUserStatsStored(): StatsStored (%s) - failed, %d\n", m_szSteamID, pCallback->m_eResult);
			debugf(buffer);
		}

		m_gotStatsStoredResponse = true;
	}
}

// This is only for testing, and shouldn't be used normally.
bool CSteamAchievements::RemoveAchievement(EAchievements achievement)
{
	// Must have the stats from Steam before you can actually use them.
	if (InitiateStatsRequestAndWaitForStatsFromSteamServer() == false)
	{
		debugf("SteamGameServerStats()->RequestUserStats (%s) - stats not available from Steam server.\n", m_szSteamID);
		return false;
	}

	// Now that we have the stats back from the server, we can update them.
	if (SteamGameServerStats()->ClearUserAchievement(m_steamID, m_Achievements[achievement]) == false)
	{
		debugf("SteamGameServerStats()->SetUserAchievement (%s) - Could not set achievement for user.\n", m_szSteamID);
		return false;
	}

	SteamAPICall_t hSteamApiCall = SteamGameServerStats()->StoreUserStats(m_steamID);
	m_UserStatsStoredCallResult.Set(hSteamApiCall, this, &CSteamAchievements::OnUserStatsStored);

	// Timeout after 10 seconds. Testing only: this blocks the calling thread. WaitStep only pumps Steam on the receive thread.
	for (int i = 0; i < 100 && m_gotStatsStoredResponse == false; i++)
	{
		SteamDispatcher::WaitStep(100);
	}

	if (m_gotStatsStoredResponse == false)
	{
		debugf("SteamGameServerStats()->StoreUserStats (%s) - response not received from Steam server.\n", m_szSteamID);
		return false;
	}

	if (m_gotSuccessfulStatsStoredResponse == false)
	{
		debugf("SteamGameServerStats()->StoreUserStats (%s) - unsuccessful response storing steam stats for user to steam.\n", m_szSteamID);
		return false;
	}

	// If not then we can't set achievements yet
	return false;
}

void CSteamAchievements::AwardBetaParticipation()
{
	time_t  timev;
	time(&timev);

	time_t startTime = 1504567654; // 9/4/2017
	time_t endTime = 1506729599; // 9/29/2017 23:59:59 UTC

	if (timev > startTime && timev < endTime)
		SetAchievement(EAchievements::BETA_ACHIEVEMENT_1_0);
}

void CSteamAchievements::AwardKillAchievement(PilotType pt)
{
	switch (pt)
	{
	case c_ptBuilder:
	{
		SetAchievement(EAchievements::FIRST_CON_KILL_1_2);
		break;
	}
	case c_ptMiner:
	{
		SetAchievement(EAchievements::FIRST_MINER_KILL_1_1);
		break;
	}
	case c_ptPlayer:
	{
		SetAchievement(EAchievements::FIRST_FORCE_EJECT_1_3);
		break;
	}
	};
}
void CSteamAchievements::AwardBaseKillOrCapture(bool kill)
{
	if (kill)
		SetAchievement(EAchievements::FIRST_BASE_KILL_1_4);
	else //Capture
		SetAchievement(EAchievements::FIRST_BASE_CAP_1_5);

}

void CSteamAchievements::AwardIGCAchievements(AchievementMask am)
{
	if ((am & c_achmProbeKill) > 0)
		SetAchievement(EAchievements::FIRST_PROBE_KILL_1_9);
	if ((am & c_achmProbeSpot) > 0)
		SetAchievement(EAchievements::PROBE_SPOT_1_10);
    if ((am & c_achmNewRepair) > 0 && !m_nanAchievementEarned)
    {
        SetAchievement(EAchievements::NANITE_REPAIR_1_11);
        m_nanAchievementEarned = true; //I was concerned about potentially calling set achievement too much
    }
	if ((am & c_achmGarrSpot) > 0)
		SetAchievement(EAchievements::SPOT_GARRISON_1_14);

}

void CSteamAchievements::AwardRecoverTechAchievement()
{
	if (SetAchievement(EAchievements::RECOVER_TECH_1_8))
		SaveStats();
}

void CSteamAchievements::AwardPodPickup()
{
	SetAchievement(EAchievements::PICKUP_POD_1_13);
}

void CSteamAchievements::AwardGetRescued()
{
	SetAchievement(EAchievements::GET_RESCUED_1_12);
}


void CSteamAchievements::AddUserStats(PlayerScoreObject*  ppso, IshipIGC * pIship)
{
	// Each is applied now if Steam has the stats, otherwise once it does (see AddToStat); the achievements
	// and rank that depend on the new totals are checked in ApplyStatDelta.
	int minerKills = ppso->GetMinerKills();
	AddToStat(EStats::MINER_KILLS, minerKills);

	int conKills = ppso->GetBuilderKills();
	AddToStat(EStats::CON_KILLS, conKills);

	int forceEjects = ppso->GetPlayerKills();
	AddToStat(EStats::FORCE_EJECT, forceEjects);

	int baseKills = ppso->GetBaseKills();
	AddToStat(EStats::BASE_KILLS, baseKills);

	//int(ppso->GetBaseCaptures()), int(ppso->GetScore()), ppso->GetAssists(), ppso->);

	int baseCaps = ppso->GetBaseCaptures();
	AddToStat(EStats::BASE_CAPS, baseCaps);

	int score = ppso->GetScore();
	AddToStat(EStats::SUM_SCORE_2, score);

	if (ppso->GetWinner())
		AddToStat(EStats::PLAYER_WINS, 1);

	if (ppso->GetLoser())
		AddToStat(EStats::PLAYER_LOSS, 1);

	int repair = floor(100 * ppso->GetRepair());
	AddToStat(EStats::REPAIR_PERCENT, repair);
}

int CSteamAchievements::GetCommELO()
{
	bool getSucceed;
	int playerELO;

	getSucceed = GetStat(EStats::COMM_ELO, &playerELO);
	if (getSucceed)
		return playerELO;
	else
		return -1;

}

void CSteamAchievements::UpdateCommanderStats(int opponentELO, bool win)
{
	bool getSucceed;
	int numGames;
	double K;
	int playerELO;
	double expectedScore;

	getSucceed = GetStat(EStats::COMM_GAMES, &numGames);
	getSucceed = getSucceed && GetStat(EStats::COMM_ELO, &playerELO);
	if (getSucceed)
	{
		
		playerELO = playerELO*numGames + opponentELO + 400 * (win?1:-1);
		
		numGames += 1;
		if (playerELO > 0)
			playerELO = floor(playerELO / numGames);
		else
			playerELO = 0;

		SetStat(EStats::COMM_GAMES, numGames);
		SetStat(EStats::COMM_ELO, playerELO);

	}
	
}

static DWORD WINAPI UpdateLeaderboardThread(LPVOID pThreadParameter)
{
	std::string url = std::string((char *)pThreadParameter);
	delete[] (char *)pThreadParameter;

#ifndef _DEBUG // catch exceptions in FZRetail, in debug builds use the debugger
	try {
#endif
		// Split "http://host[:port]/path?query" into host and path. A configured URL with no path
		// (or a malformed one) must not throw out of this thread: an uncaught exception terminates the server.
		size_t pathStart = url.find('/', 8);
		if (pathStart == std::string::npos)
		{
			debugf("UpdateLeaderboardThread: LeaderboardUpdateUrl has no path, skipping: %s\n", url.c_str());
			SteamGameServer_ReleaseCurrentThreadMemory();
			return 0;
		}

		std::string host = url.substr(0, pathStart);
		std::string path = url.substr(pathStart);
		httplib::Client client(host);
		httplib::Result result = client.Get(path);

		if (result)
		{
			int response = result->status;

			debugf("Leaderboard Update(%ld): %s\n", response, url);
		}
		else
		{
			debugf("UpdateLeaderboardThread failed to send request: %s\n", url);
		}
#ifndef _DEBUG
	}
	catch (...) {
		debugf("UpdateLeaderboardThread failed to send request: %s\n", url);
	}
#endif

	// Only while Steam is up (see LogonThread): the server may be shutting down by the time the request finishes.
	{
		SteamDispatcher::CSteamCallScope steamCall;
		if (steamCall.Entered())
			SteamGameServer_ReleaseCurrentThreadMemory();
	}

	return 0;
}

void CSteamAchievements::UpdateLeaderboard(PlayerScoreObject*  ppso)
{
	// Servers that do not report to a leaderboard have no LeaderboardUpdateUrl in the registry.
	if (g.szLeaderboardUpdateUrl[0] == '\0')
		return;

	char steamID[100];
	sprintf(steamID, "%" PRIu64, this->m_steamID.ConvertToUint64());


	ZString url = ZString(g.szLeaderboardUpdateUrl) + ZString("?apiKey=") + ZString(g.szApiKey);

	url += "&steamID=" + ZString(steamID);
	url += "&assists=" + ZString(ppso->GetAssists());
	url += "&baseCaptures=" + ZString(ppso->GetBaseCaptures());
	url += "&baseKills=" + ZString(ppso->GetBaseKills());
	url += "&ejects=" + ZString(ppso->GetEjections());
	url += "&kills=" + ZString(ppso->GetKills());
	url += "&score=" + ZString(ppso->GetScore());
	url += "&playtimeMinutes=" + ZString(int(ppso->GetTimePlayed() / 60));
	url += "&constructorKills=" + ZString(ppso->GetBuilderKills());
	url += "&minerKills=" + ZString(ppso->GetMinerKills());
	url += "&commandTimeMinutes=" + ZString(int(ppso->GetTimeCommanded() / 60));

	char * szUrl = new char[2064];
	strcpy(szUrl, (char *)(PCC)url);

	DWORD dwId;
	CreateThread(NULL, 0, UpdateLeaderboardThread, szUrl, 0, &dwId);
}

bool CSteamAchievements::CheckRank(int currentScore)
{
	int currentRank, earnedRank;
	bool getSucceed;
	getSucceed = GetStat(EStats::PLAYER_RANK_2, &currentRank);
	if (getSucceed)
	{
		if (currentRank >= 5)
			SetAchievement(EAchievements::RANK_5_1_6);
		if (currentRank >= 10)
			SetAchievement(EAchievements::RANK_10_1_7);
	}


	earnedRank = currentRank;
	if (getSucceed && (currentRank < 50))
	{
		if (currentScore > RANK_REQUIREMENTS[earnedRank + 1])
		{
			earnedRank++;
			SetStat(EStats::PLAYER_RANK_2, earnedRank);
			return true; //add return for a future level up splash
		}
	}
	return false;
}

// For the logon thread, which must not own a Steam call result or pump Steam. The receive thread
// sends the request and SteamDispatcher records the reply; this thread only waits (up to 10 seconds, as before).
RankID CSteamAchievements::GetRankFromAnyThread(CSteamID steamID)
{
	// Refresh: the user may be reconnecting, and Steam may have dropped the stats it held from last time.
	SteamDispatcher::RequestUserStats(steamID, true);

	// Wait for this refresh's reply, not just for stats already loaded from an earlier request.
	for (int i = 0; i < 10 * 20 && SteamDispatcher::IsUserStatsRequestInFlight(steamID) && SteamDispatcher::IsShuttingDown() == false; i++)
		SteamDispatcher::WaitStep(50);

	// Held across the state check and GetUserStat, so Steam can't be shut down in between.
	SteamDispatcher::CSteamCallScope steamCall;
	if (steamCall.Entered() == false)
	{
		debugf("GetRankFromAnyThread (%" PRIu64 ") - server is shutting down.\n", steamID.ConvertToUint64());
		return 0;
	}

	if (SteamDispatcher::GetUserStatsState(steamID) != SteamDispatcher::StatsLoaded)
	{
		debugf("GetRankFromAnyThread (%" PRIu64 ") - stats not available from Steam server.\n", steamID.ConvertToUint64());
		return 0;
	}

	int rank;
	if (SteamGameServerStats()->GetUserStat(steamID, "PLAYER_RANK_2", &rank) == false)
	{
		debugf("GetRankFromAnyThread (%" PRIu64 ") - GetUserStat failed.\n", steamID.ConvertToUint64());
		return 0;
	}

	return RankID(rank);
}

RankID CSteamAchievements::GetRank()
{
	int rank;
	bool getSucceed;

	int currentScore;
	getSucceed = GetStat(EStats::SUM_SCORE_2, &currentScore);

	getSucceed = GetStat(EStats::PLAYER_RANK_2, &rank);
	if (getSucceed)
		return RankID(rank);
	else
		return 0;
}