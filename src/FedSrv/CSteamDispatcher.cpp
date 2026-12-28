#include "pch.h"

#include <inttypes.h>
#include <list>
#include <map>
#include <set>
#include <vector>

// See CSteamDispatcher.h for why this exists.

namespace
{
	// A stats request that never answers is dropped after this long, so a new one can be sent.
	const DWORD c_dwStatsRequestTimeoutMs = 60 * 1000;

	// A group status request that never answers can be re-sent after this long.
	const DWORD c_dwGroupRequestRetryMs = 10 * 1000;

	// A known group status is refreshed when it is used after this long, so a change (such as a user removed
	// from the moderators group) takes effect without a reconnect.
	const DWORD c_dwGroupStatusRefreshMs = 2 * 60 * 1000;

	// A known group status older than this is not used at all: privileged checks fail until a fresh one arrives.
	const DWORD c_dwGroupStatusMaxAgeMs = 10 * 60 * 1000;

	// Stats state for a user that nobody has asked about for this long is dropped (asking again reloads it).
	const DWORD c_dwStatsStatusIdleMs = 30 * 60 * 1000;

	// How often RunCallbacks drops expired cache entries.
	const DWORD c_dwPruneIntervalMs = 60 * 1000;

	// How long Shutdown waits for other threads to finish the Steam calls they are making. Each is a single
	// short call (no waiting inside), so this is only a safety limit.
	const DWORD c_dwShutdownDrainMs = 5 * 1000;

	class CLock
	{
	public:
		CLock()  { InitializeCriticalSection(&m_cs); }
		~CLock() { DeleteCriticalSection(&m_cs); }
		void Enter() { EnterCriticalSection(&m_cs); }
		void Leave() { LeaveCriticalSection(&m_cs); }
	private:
		CRITICAL_SECTION m_cs;
	};

	class CAutoLock
	{
	public:
		explicit CAutoLock(CLock &lock) : m_lock(lock) { m_lock.Enter(); }
		~CAutoLock() { m_lock.Leave(); }
	private:
		CLock &m_lock;
	};

	struct GroupKey
	{
		uint64 user;
		uint64 group;
		bool operator<(const GroupKey &other) const
		{
			return user != other.user ? user < other.user : group < other.group;
		}
	};

	struct GroupStatus
	{
		bool	known = false;
		bool	isMember = false;
		bool	isOfficer = false;
		bool	pending = false;
		DWORD	dwRequestedAt = 0;
		DWORD	dwKnownAt = 0;		// when the last reply arrived, if known
	};

	struct StatsStatus
	{
		bool	loaded = false;
		bool	failed = false;
		bool	inFlight = false;
		DWORD	dwLastUsed = 0;		// last request or state check, for pruning
	};

	// Owns one RequestUserStats call result. Created, run and destroyed on the receive thread only.
	class CStatsRequest
	{
	public:
		CStatsRequest(CSteamID userID, SteamAPICall_t hCall) :
			m_userID(userID),
			m_dwIssuedAt(GetTickCount()),
			m_done(false)
		{
			// Without the game server flag, SteamGameServer_RunCallbacks() would not deliver the result.
			m_callResult.SetGameserverFlag();
			m_callResult.Set(hCall, this, &CStatsRequest::OnUserStatsReceived);
		}

		void OnUserStatsReceived(GSStatsReceived_t *pCallback, bool bIOFailure);

		CSteamID	m_userID;
		DWORD		m_dwIssuedAt;
		bool		m_done;

	private:
		CCallResult<CStatsRequest, GSStatsReceived_t> m_callResult;
	};

	// Owns the broadcast callbacks. Created and destroyed on the receive thread only.
	class CListener
	{
	public:
		STEAM_GAMESERVER_CALLBACK(CListener, OnValidateAuthTicketResponse, ValidateAuthTicketResponse_t);
		STEAM_GAMESERVER_CALLBACK(CListener, OnUserGroupStatus, GSClientGroupStatus_t);
		STEAM_GAMESERVER_CALLBACK(CListener, OnUserStatsUnloaded, GSStatsUnloaded_t);
	};

	CLock									g_lock;			// guards everything below except g_requests
	DWORD									g_dwPumpThreadID = 0;
	std::set<uint64>						g_authInProgress;	// Steam IDs with a logon waiting for its auth reply
	std::map<uint64, EAuthSessionResponse>	g_authResults;		// replies for those Steam IDs only
	std::map<GroupKey, GroupStatus>			g_groupStatus;
	std::map<uint64, StatsStatus>			g_statsStatus;
	std::vector<uint64>						g_queuedStatsRequests;
	bool									g_shuttingDown = false;	// set by Shutdown; no new work after that
	int										g_activeSteamCalls = 0;	// EnterSteamCall scopes still open

	DWORD									g_dwLastPrune = 0;		// receive thread only
	CListener *								g_pListener = NULL;		// receive thread only
	std::list<CStatsRequest *>				g_requests;				// receive thread only

	void SetStatsResult(CSteamID userID, bool success)
	{
		CAutoLock lock(g_lock);
		StatsStatus &status = g_statsStatus[userID.ConvertToUint64()];
		status.inFlight = false;
		status.failed = !success;
		status.dwLastUsed = GetTickCount();

		// A failed refresh does not throw away stats Steam already holds; only GSStatsUnloaded clears them.
		if (success)
			status.loaded = true;
	}

	// Receive thread only. Drops cache entries that have expired, so Steam IDs sent by clients that never
	// authenticate (or players who left long ago) don't pile up. Requests still waiting are kept, and so are
	// stats Steam still holds (GSStatsUnloaded says when it drops them). Returns the group statuses that are
	// due for a refresh, so the caller can ask again without holding the lock.
	std::vector<GroupKey> PruneCaches()
	{
		std::vector<GroupKey> refresh;
		DWORD dwNow = GetTickCount();
		CAutoLock lock(g_lock);

		for (std::map<GroupKey, GroupStatus>::iterator it = g_groupStatus.begin(); it != g_groupStatus.end();)
		{
			const GroupStatus &status = it->second;
			bool waiting = status.pending && dwNow - status.dwRequestedAt < c_dwGroupRequestRetryMs;
			bool fresh = status.known && dwNow - status.dwKnownAt < c_dwGroupStatusMaxAgeMs;
			if (waiting || fresh)
			{
				if (fresh && waiting == false && dwNow - status.dwKnownAt >= c_dwGroupStatusRefreshMs)
					refresh.push_back(it->first);
				++it;
			}
			else
				it = g_groupStatus.erase(it);
		}

		for (std::map<uint64, StatsStatus>::iterator it = g_statsStatus.begin(); it != g_statsStatus.end();)
		{
			if (it->second.inFlight || it->second.loaded || dwNow - it->second.dwLastUsed < c_dwStatsStatusIdleMs)
				++it;
			else
				it = g_statsStatus.erase(it);
		}

		return refresh;
	}

	// Receive thread only. The caller has already marked the request in flight.
	void IssueStatsRequest(CSteamID userID)
	{
		SteamAPICall_t hCall = SteamGameServerStats()->RequestUserStats(userID);
		if (hCall == k_uAPICallInvalid)
		{
			debugf("SteamDispatcher: RequestUserStats(%" PRIu64 ") could not be sent.\n", userID.ConvertToUint64());
			SetStatsResult(userID, false);
			return;
		}

		g_requests.push_back(new CStatsRequest(userID, hCall));
	}

	void CStatsRequest::OnUserStatsReceived(GSStatsReceived_t *pCallback, bool bIOFailure)
	{
		bool success = bIOFailure == false && pCallback->m_eResult == k_EResultOK;

		if (success)
			debugf("OnUserStatsReceived(): Received stats and achievements from Steam (%" PRIu64 ")\n", m_userID.ConvertToUint64());
		else
			debugf("OnUserStatsReceived(): RequestStats (%" PRIu64 ") - failed, result %d, IO failure %d\n",
				m_userID.ConvertToUint64(), (int)pCallback->m_eResult, (int)bIOFailure);

		SetStatsResult(m_userID, success);

		// Deleted by RunCallbacks once Steam has finished dispatching, never from inside the callback.
		m_done = true;
	}

	void CListener::OnValidateAuthTicketResponse(ValidateAuthTicketResponse_t *pResponse)
	{
		uint64 steamID = pResponse->m_SteamID.ConvertToUint64();

		// Only keep replies a logon is waiting for. Steam also sends this later for an existing session
		// (e.g. a VAC ban); nobody would take those, so they would only pile up.
		CAutoLock lock(g_lock);
		if (g_authInProgress.count(steamID) != 0)
			g_authResults[steamID] = pResponse->m_eAuthSessionResponse;
	}

	void CListener::OnUserGroupStatus(GSClientGroupStatus_t *pStatus)
	{
		GroupKey key = { pStatus->m_SteamIDUser.ConvertToUint64(), pStatus->m_SteamIDGroup.ConvertToUint64() };

		CAutoLock lock(g_lock);
		GroupStatus &status = g_groupStatus[key];
		status.known = true;
		status.pending = false;
		status.isMember = pStatus->m_bMember;
		status.isOfficer = pStatus->m_bOfficer;
		status.dwKnownAt = GetTickCount();
	}

	// Steam has dropped this user's stats; they must be requested again before they can be used.
	void CListener::OnUserStatsUnloaded(GSStatsUnloaded_t *pUnloaded)
	{
		CAutoLock lock(g_lock);
		std::map<uint64, StatsStatus>::iterator it = g_statsStatus.find(pUnloaded->m_steamIDUser.ConvertToUint64());
		if (it != g_statsStatus.end())
		{
			// A request in flight keeps its inFlight flag; its reply sets loaded again.
			it->second.loaded = false;
			it->second.failed = false;
		}
	}
}

namespace SteamDispatcher
{
	void Startup()
	{
		g_dwPumpThreadID = GetCurrentThreadId();
		if (g_pListener == NULL)
			g_pListener = new CListener();
	}

	void Shutdown()
	{
		assert(IsPumpThread());

		// Turn away new work and drop all cached state, so a logon thread still waiting (e.g. for a rank refresh)
		// stops at its next check and can't find stats loaded from before.
		{
			CAutoLock lock(g_lock);
			g_shuttingDown = true;
			g_queuedStatsRequests.clear();
			g_statsStatus.clear();
			g_groupStatus.clear();
			g_authResults.clear();
		}

		// Wait for Steam calls other threads are making right now, so none is still running (or starts)
		// once the caller shuts Steam down.
		DWORD dwStart = GetTickCount();
		for (;;)
		{
			{
				CAutoLock lock(g_lock);
				if (g_activeSteamCalls == 0)
					break;
			}

			if (GetTickCount() - dwStart > c_dwShutdownDrainMs)
			{
				debugf("SteamDispatcher: Steam calls still running on other threads at shutdown.\n");
				break;
			}

			Sleep(10);
		}

		for (std::list<CStatsRequest *>::iterator it = g_requests.begin(); it != g_requests.end(); ++it)
			delete *it;
		g_requests.clear();

		delete g_pListener;
		g_pListener = NULL;
	}

	bool IsPumpThread()
	{
		return g_dwPumpThreadID != 0 && GetCurrentThreadId() == g_dwPumpThreadID;
	}

	bool IsShuttingDown()
	{
		CAutoLock lock(g_lock);
		return g_shuttingDown;
	}

	bool EnterSteamCall()
	{
		CAutoLock lock(g_lock);
		if (g_shuttingDown)
			return false;

		g_activeSteamCalls++;
		return true;
	}

	void LeaveSteamCall()
	{
		CAutoLock lock(g_lock);
		assert(g_activeSteamCalls > 0);
		g_activeSteamCalls--;
	}

	void RunCallbacks()
	{
		if (IsPumpThread() == false)
		{
			assert(false);
			return;
		}

		// Send the stats requests other threads have asked for, so their call results are owned here.
		std::vector<uint64> queued;
		{
			CAutoLock lock(g_lock);
			queued.swap(g_queuedStatsRequests);
		}
		for (size_t i = 0; i < queued.size(); i++)
			IssueStatsRequest(CSteamID(queued[i]));

		SteamGameServer_RunCallbacks();

		// Drop finished requests, and requests Steam never answered (destroying one cancels it).
		DWORD dwNow = GetTickCount();
		for (std::list<CStatsRequest *>::iterator it = g_requests.begin(); it != g_requests.end();)
		{
			CStatsRequest *pRequest = *it;
			if (pRequest->m_done == false && dwNow - pRequest->m_dwIssuedAt > c_dwStatsRequestTimeoutMs)
			{
				debugf("SteamDispatcher: RequestUserStats(%" PRIu64 ") timed out.\n", pRequest->m_userID.ConvertToUint64());
				SetStatsResult(pRequest->m_userID, false);
				pRequest->m_done = true;
			}

			if (pRequest->m_done)
			{
				delete pRequest;
				it = g_requests.erase(it);
			}
			else
				++it;
		}

		if (dwNow - g_dwLastPrune > c_dwPruneIntervalMs)
		{
			g_dwLastPrune = dwNow;

			// Keep known group statuses fresh without waiting for them to be used, so a moderator who has been
			// idle still has their rights when they next need them. Steam only answers for users authenticated
			// with this server, so for players who have left the request is not sent and the entry ages out.
			std::vector<GroupKey> refresh = PruneCaches();
			for (size_t i = 0; i < refresh.size(); i++)
				RequestGroupStatus(CSteamID(refresh[i].user), CSteamID(refresh[i].group));
		}
	}

	void WaitStep(DWORD dwMilliseconds)
	{
		if (IsPumpThread())
			RunCallbacks();

		Sleep(dwMilliseconds);
	}

	bool BeginAuthAttempt(uint64 steamID)
	{
		CAutoLock lock(g_lock);
		if (g_shuttingDown)
			return false;

		if (g_authInProgress.insert(steamID).second == false)
			return false; // another logon for this Steam ID owns the reply; leave it alone

		g_authResults.erase(steamID);
		return true;
	}

	void EndAuthAttempt(uint64 steamID)
	{
		CAutoLock lock(g_lock);
		g_authInProgress.erase(steamID);
		g_authResults.erase(steamID);
	}

	bool TryTakeAuthResult(uint64 steamID, EAuthSessionResponse &response)
	{
		CAutoLock lock(g_lock);
		std::map<uint64, EAuthSessionResponse>::iterator it = g_authResults.find(steamID);
		if (it == g_authResults.end())
			return false;

		response = it->second;
		g_authResults.erase(it);
		return true;
	}

	bool RequestGroupStatus(CSteamID userID, CSteamID groupID)
	{
		if (userID.IsValid() == false)
			return false;

		GroupKey key = { userID.ConvertToUint64(), groupID.ConvertToUint64() };
		{
			CAutoLock lock(g_lock);
			if (g_shuttingDown)
				return false;

			GroupStatus &status = g_groupStatus[key];
			if (status.pending && GetTickCount() - status.dwRequestedAt < c_dwGroupRequestRetryMs)
				return true; // an earlier request was sent and is still waiting for its reply

			status.pending = true;
			status.dwRequestedAt = GetTickCount();
		}

		// A plain interface call: it only sends the request. The reply arrives through CListener.
		bool sent = false;
		{
			CSteamCallScope steamCall;
			if (steamCall.Entered())
				sent = SteamGameServer()->RequestUserGroupStatus(userID, groupID);
		}

		if (sent == false)
		{
			CAutoLock lock(g_lock);
			std::map<GroupKey, GroupStatus>::iterator it = g_groupStatus.find(key);
			if (it != g_groupStatus.end())
				it->second.pending = false;
		}

		return sent;
	}

	bool IsGroupStatusPending(CSteamID userID, CSteamID groupID)
	{
		GroupKey key = { userID.ConvertToUint64(), groupID.ConvertToUint64() };

		CAutoLock lock(g_lock);
		std::map<GroupKey, GroupStatus>::iterator it = g_groupStatus.find(key);
		return it != g_groupStatus.end() && it->second.pending
			&& GetTickCount() - it->second.dwRequestedAt < c_dwGroupRequestRetryMs;
	}

	bool TryGetGroupStatus(CSteamID userID, CSteamID groupID, bool &isMember, bool &isOfficer)
	{
		GroupKey key = { userID.ConvertToUint64(), groupID.ConvertToUint64() };

		bool refresh = false;
		{
			CAutoLock lock(g_lock);
			std::map<GroupKey, GroupStatus>::iterator it = g_groupStatus.find(key);
			if (it == g_groupStatus.end() || it->second.known == false)
				return false;

			DWORD dwAge = GetTickCount() - it->second.dwKnownAt;
			if (dwAge >= c_dwGroupStatusMaxAgeMs)
			{
				// Too old to trust. The caller requests a fresh one.
				it->second.known = false;
				return false;
			}

			isMember = it->second.isMember;
			isOfficer = it->second.isOfficer;
			refresh = dwAge >= c_dwGroupStatusRefreshMs;
		}

		// Still usable, but ask again so a change on Steam's side shows up soon.
		if (refresh)
			RequestGroupStatus(userID, groupID);

		return true;
	}

	void RequestUserStats(CSteamID userID, bool refresh)
	{
		if (userID.IsValid() == false)
			return;

		{
			CAutoLock lock(g_lock);
			if (g_shuttingDown)
				return;

			StatsStatus &status = g_statsStatus[userID.ConvertToUint64()];
			status.dwLastUsed = GetTickCount();
			if (status.inFlight || (status.loaded && refresh == false))
				return;

			status.inFlight = true;

			if (IsPumpThread() == false)
			{
				g_queuedStatsRequests.push_back(userID.ConvertToUint64());
				return;
			}
		}

		IssueStatsRequest(userID);
	}

	bool IsUserStatsRequestInFlight(CSteamID userID)
	{
		CAutoLock lock(g_lock);
		std::map<uint64, StatsStatus>::iterator it = g_statsStatus.find(userID.ConvertToUint64());
		return it != g_statsStatus.end() && it->second.inFlight;
	}

	EStatsState GetUserStatsState(CSteamID userID)
	{
		CAutoLock lock(g_lock);
		std::map<uint64, StatsStatus>::iterator it = g_statsStatus.find(userID.ConvertToUint64());
		if (it == g_statsStatus.end())
			return StatsUnknown;

		it->second.dwLastUsed = GetTickCount();

		// A refresh in flight does not hide stats that are already loaded.
		if (it->second.loaded)
			return StatsLoaded;
		if (it->second.inFlight)
			return StatsPending;
		if (it->second.failed)
			return StatsFailed;
		return StatsUnknown;
	}
}
