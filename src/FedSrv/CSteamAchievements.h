#pragma once

#include <vector>

// Note, even if you remove a value from this list, you must NEVER remove it from m_Achievements
// or the Enum to string assignments will not line up, and you will be handing out wrong achievements!
enum EAchievements
{
	BETA_ACHIEVEMENT_1_0 = 0,
	FIRST_MINER_KILL_1_1 = 1,
	FIRST_CON_KILL_1_2 = 2,
	FIRST_FORCE_EJECT_1_3 = 3,
	FIRST_BASE_KILL_1_4 = 4,
	FIRST_BASE_CAP_1_5 = 5,
	RANK_5_1_6 = 6,
	RANK_10_1_7 = 7,
	RECOVER_TECH_1_8 = 8,
	FIRST_PROBE_KILL_1_9 = 9,
	PROBE_SPOT_1_10 = 10,
    NANITE_REPAIR_1_11 = 11,
	GET_RESCUED_1_12 = 12,
	PICKUP_POD_1_13 = 13,
	SPOT_GARRISON_1_14 = 14,
	FORCE_100_EJECTS_1_15 = 15,
	KILL_50_MINERS_1_16 = 16,
	WIN_10_GAMES_1_17 = 17,
	WIN_50_GAMES_1_18 = 18,
	WIN_100_GAMES_1_19 = 19

	
	// Don't forget to update g_nMaximumSteamAchievementCount and m_Achievements!
};

// Keep in sync with m_Stats!
enum EStats
{
	MINER_KILLS = 0,
	CON_KILLS = 1,
	FORCE_EJECT = 2,
	BASE_KILLS = 3,
	BASE_CAPS = 4,
	SUM_SCORE = 5,
	PLAYER_RANK = 6,
	PLAYER_WINS = 7,
	PLAYER_LOSS = 8,
	REPAIR_PERCENT = 9,
	COMM_ELO = 10,
	COMM_GAMES = 11,
	SUM_SCORE_2 = 12,
	PLAYER_RANK_2 = 13

	// Don't forget to update g_nMaximumSteamStatCount and m_Stats!
};
const int g_nMaximumSteamAchievementCount = 20; // Always keep this in sync with the number of achievments in EAchievements!
const int g_nMaximumSteamStatCount = 14; // Always keep this in sync with the number of stats in EStats!

// BT - STEAM
                            // 0   1    2    3      4  
const int RANK_REQUIREMENTS[51] = { 0, 100, 220, 364, 536, 744, 992, 1291, 1649, 2079, 2595, 3215, 3958, 4849, 5919, 7203,
8744, 10593,12811, 15474, 18668, 22502, 27103, 32623, 39248, 47198, 56737, 68185, 81922, 98406, 118188, 141925, 170410,
204593, 245611, 294834, 353900, 424781, 509837, 611904, 734385, 881362, 1057735, 1269382, 1523359, 1828131, 2193857, 2632728, 3159374, 3791349, 4549719};

class CSteamAchievements
{
private:
	CSteamID	m_steamID;
	char		m_szSteamID[64];
	DWORD		m_dwLastStatsWait; // GetTickCount() of the last wait for stats on this player, 0 if never
	bool		m_gotStatsStoredResponse;
	bool		m_gotSuccessfulStatsStoredResponse;
    bool        m_nanAchievementEarned;

	// Awards and stat increments made before Steam has this player's stats (receive thread only). Steam's stats
	// can't be changed until they are loaded, so they wait here and FlushPendingStats applies them afterwards.
	std::vector<EAchievements>	m_pendingAchievements;
	int							m_pendingStatDeltas[g_nMaximumSteamStatCount];
	bool						m_hasPendingStats;

	CCallResult< CSteamAchievements, GSStatsStored_t > m_UserStatsStoredCallResult;

	// Keep in sync with EAchievements
	const char * m_Achievements[g_nMaximumSteamAchievementCount] =
	{
		// Never remove an item from this list! (see note above).
		"BETA_ACHIEVEMENT_1_0",
		"FIRST_MINER_KILL_1_1",
		"FIRST_CON_KILL_1_2",
		"FIRST_FORCE_EJECT_1_3",
		"FIRST_BASE_KILL_1_4",
		"FIRST_BASE_CAP_1_5",
		"RANK_5_1_6",
		"RANK_10_1_7",
		"RECOVER_TECH_1_8",
		"FIRST_PROBE_KILL_1_9",
		"PROBE_SPOT_1_10",
        "NANITE_REPAIR_1_11",
		"GET_RESCUED_1_12",
		"PICKUP_POD_1_13",
		"SPOT_GARRISON_1_14",
		"FORCE_100_EJECTS_1_15",
		"KILL_50_MINERS_1_16",
		"WIN_10_GAMES_1_17",
		"WIN_50_GAMES_1_18",
		"WIN_100_GAMES_1_19",
	};

	// Keep in sync with EStats! 
	const char * m_Stats[g_nMaximumSteamStatCount] =
	{
		// Never remove an item from this list! (see note above).
		"MINER_KILLS",
		"CON_KILLS",
		"FORCE_EJECT",
		"BASE_KILLS",
		"BASE_CAPS",
		"SUM_SCORE",
		"PLAYER_RANK",
		"PLAYER_WINS",
		"PLAYER_LOSS",
		"REPAIR_PERCENT",
		"COMM_ELO",
		"COMM_GAMES",
		"SUM_SCORE_2",
		"PLAYER_RANK_2"
	};

	bool GetAchievement(EAchievements achievement);
	bool SetAchievement(EAchievements achievement);

	bool GetStat(EStats theStat, int * pVal);
	bool SetStat(EStats theStat, int val);

	bool InitiateStatsRequestAndWaitForStatsFromSteamServer();
	bool CheckRank(int currentScore);

	// Never waits: true if Steam has the stats, otherwise asks for them (if not already asked) and returns false.
	bool AreStatsLoaded();

	// Adds delta (if positive) to the stat now, or once the stats are loaded. ApplyStatDelta does it now,
	// along with the achievements and rank that depend on the new value.
	void AddToStat(EStats theStat, int delta);
	void ApplyStatDelta(EStats theStat, int delta);

	

public:
	CSteamAchievements(CSteamID &steamID);
	~CSteamAchievements();

	// Receive thread only. Applies and stores the awards and stat increments that were waiting for the stats,
	// once Steam has them; does nothing otherwise. Called periodically for every player.
	void FlushPendingStats();

	void InitiateStatsRequest();

	RankID GetRank();
	static RankID GetRankFromAnyThread(CSteamID steamID);

	bool RemoveAchievement(EAchievements achievement);

	void AwardBetaParticipation();
	void AwardKillAchievement(PilotType pt);
	void AwardBaseKillOrCapture(bool kill);
	void AwardIGCAchievements(AchievementMask am);
	void AwardRecoverTechAchievement();
	void AwardPodPickup();
	void AwardGetRescued();
	
	void AddUserStats(PlayerScoreObject*  ppso, IshipIGC* pIship);
	void UpdateCommanderStats(int opponentELO, bool win);
	int GetCommELO();

	void UpdateLeaderboard(PlayerScoreObject*  ppso);
	
	bool SaveStats();


	// Steam Call Results
	void OnUserStatsStored(GSStatsStored_t *pCallback, bool bIOFailure);
	
};
