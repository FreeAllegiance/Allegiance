#pragma once

// Single-threaded Steam callback dispatch.
//
// Steam replies (callbacks and call results) are only delivered when SteamGameServer_RunCallbacks()
// is called, and they run on whichever thread called it. Previously the receive thread, every logon
// thread and the stats / group-status helpers all pumped Steam, so a reply could run on one thread
// while the object it belonged to was being used or destroyed on another, and the receive thread
// froze while those helpers spun waiting for answers.
//
// Now only the receive thread pumps (RunCallbacks), and every callback object lives in this module
// and is created and destroyed on that thread. Other threads ask for work to be done and poll for
// the result; they never pump.
namespace SteamDispatcher
{
	enum EStatsState
	{
		StatsUnknown,	// never requested
		StatsPending,	// a request is in flight and no result has arrived yet
		StatsLoaded,	// the last request succeeded; GetUserStat / SetUserStat can be used
		StatsFailed		// the last request failed or timed out
	};

	// Receive thread only.
	void Startup();			// before the receive loop starts pumping
	void Shutdown();		// after the receive loop stops, before SteamGameServer_Shutdown()
	void RunCallbacks();	// the only place SteamGameServer_RunCallbacks() may be called
	bool IsPumpThread();

	// Any thread. True once Shutdown has started: requests are turned away and cached state is gone,
	// so waiting loops should stop.
	bool IsShuttingDown();

	// A thread other than the receive thread brackets each Steam interface call it makes with these
	// (use CSteamCallScope). Shutdown waits for open scopes to close before Steam is shut down, and
	// EnterSteamCall returns false from then on: the call must not be made.
	bool EnterSteamCall();
	void LeaveSteamCall();

	class CSteamCallScope
	{
	public:
		CSteamCallScope() : m_entered(EnterSteamCall()) {}
		~CSteamCallScope() { if (m_entered) LeaveSteamCall(); }
		bool Entered() const { return m_entered; }
	private:
		CSteamCallScope(const CSteamCallScope &);
		CSteamCallScope &operator=(const CSteamCallScope &);
		bool m_entered;
	};

	// Waits a short time. On the receive thread it also pumps, so the caller's reply can arrive;
	// anywhere else it only sleeps and relies on the receive thread to deliver the reply.
	void WaitStep(DWORD dwMilliseconds);

	// Logon validation (any thread). Call BeginAuthAttempt before BeginAuthSession, poll TryTakeAuthResult,
	// then call EndAuthAttempt once done. BeginAuthAttempt returns false, and changes nothing, while another
	// logon for the same Steam ID is still waiting for its reply.
	bool BeginAuthAttempt(uint64 steamID);
	void EndAuthAttempt(uint64 steamID);
	bool TryTakeAuthResult(uint64 steamID, EAuthSessionResponse &response);

	// Steam group membership (any thread). Results are cached for a limited time and refreshed in the background
	// while Steam keeps answering (i.e. while the user is connected); one that is too old is not returned at all.
	// RequestGroupStatus returns true if a request is now waiting for its reply, false if none could be sent
	// (Steam only answers for users authenticated with this server), so a caller knows whether waiting can help.
	bool RequestGroupStatus(CSteamID userID, CSteamID groupID);
	bool IsGroupStatusPending(CSteamID userID, CSteamID groupID);
	bool TryGetGroupStatus(CSteamID userID, CSteamID groupID, bool &isMember, bool &isOfficer);

	// User stats (any thread). With refresh false, nothing is sent if the stats are already loaded.
	// Never sends a second request while one is in flight.
	void RequestUserStats(CSteamID userID, bool refresh);
	EStatsState GetUserStatsState(CSteamID userID);
	bool IsUserStatsRequestInFlight(CSteamID userID);
}
