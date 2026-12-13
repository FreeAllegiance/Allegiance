#include "pch.h"

#include <inttypes.h>
#include <list>
#include <map>
#include <vector>

// BT - STEAM - See CSteamDispatcher.h for why this exists.

namespace
{
	// A stats request that never answers is dropped after this long, so a new one can be sent.
	const DWORD c_dwStatsRequestTimeoutMs = 60 * 1000;

	// A group status request that never answers can be re-sent after this long.
	const DWORD c_dwGroupRequestRetryMs = 10 * 1000;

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
	};

	struct StatsStatus
	{
		bool	loaded = false;
		bool	failed = false;
		bool	inFlight = false;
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
	};

	CLock									g_lock;			// guards everything below except g_requests
	DWORD									g_dwPumpThreadID = 0;
	std::map<uint64, EAuthSessionResponse>	g_authResults;
	std::map<GroupKey, GroupStatus>			g_groupStatus;
	std::map<uint64, StatsStatus>			g_statsStatus;
	std::vector<uint64>						g_queuedStatsRequests;

	CListener *								g_pListener = NULL;		// receive thread only
	std::list<CStatsRequest *>				g_requests;				// receive thread only

	void SetStatsResult(CSteamID userID, bool success)
	{
		CAutoLock lock(g_lock);
		StatsStatus &status = g_statsStatus[userID.ConvertToUint64()];
		status.inFlight = false;
		status.loaded = success;
		status.failed = !success;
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
		CAutoLock lock(g_lock);
		g_authResults[pResponse->m_SteamID.ConvertToUint64()] = pResponse->m_eAuthSessionResponse;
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
	}

	void WaitStep(DWORD dwMilliseconds)
	{
		if (IsPumpThread())
			RunCallbacks();

		Sleep(dwMilliseconds);
	}

	void ResetAuthResult(uint64 steamID)
	{
		CAutoLock lock(g_lock);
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

	void RequestGroupStatus(CSteamID userID, CSteamID groupID)
	{
		if (userID.IsValid() == false)
			return;

		GroupKey key = { userID.ConvertToUint64(), groupID.ConvertToUint64() };
		{
			CAutoLock lock(g_lock);
			GroupStatus &status = g_groupStatus[key];
			if (status.pending && GetTickCount() - status.dwRequestedAt < c_dwGroupRequestRetryMs)
				return;

			status.pending = true;
			status.dwRequestedAt = GetTickCount();
		}

		// A plain interface call: it only sends the request. The reply arrives through CListener.
		if (SteamGameServer()->RequestUserGroupStatus(userID, groupID) == false)
		{
			CAutoLock lock(g_lock);
			g_groupStatus[key].pending = false;
		}
	}

	bool TryGetGroupStatus(CSteamID userID, CSteamID groupID, bool &isMember, bool &isOfficer)
	{
		GroupKey key = { userID.ConvertToUint64(), groupID.ConvertToUint64() };

		CAutoLock lock(g_lock);
		std::map<GroupKey, GroupStatus>::iterator it = g_groupStatus.find(key);
		if (it == g_groupStatus.end() || it->second.known == false)
			return false;

		isMember = it->second.isMember;
		isOfficer = it->second.isOfficer;
		return true;
	}

	void RequestUserStats(CSteamID userID, bool refresh)
	{
		if (userID.IsValid() == false)
			return;

		{
			CAutoLock lock(g_lock);
			StatsStatus &status = g_statsStatus[userID.ConvertToUint64()];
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
