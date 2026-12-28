#pragma once
#ifdef STEAM_APP_ID

#include <memory>
#include <vector>

// BT - STEAM

// The player's Steam groups that have a tag. Steam takes up to a few seconds to list their officers, so this asks for all
// of them at once and the game goes on starting. The tags are there once every group answered or had its time.
class SteamClans
{
private:
	struct Group
	{
		CSteamID	m_id;
		ZString		m_tag;
		bool		m_bAnswered = false;
		CCallResult< Group, ClanOfficerListResponse_t > m_result;

		void OnOfficerList(ClanOfficerListResponse_t *pCallback, bool bIOFailure);
	};

	std::vector<std::unique_ptr<Group>> m_groups; // empty once the tags are there
	DWORD m_dwAsked;
	TVector<CallsignTagInfo, DefaultEquals, DefaultCompare>	m_availableCallsignTags; 

	bool IsTimeUp() const;
	void AddTag(const Group& group);

public:
	SteamClans();

	void Update(); // every frame, after SteamAPI_RunCallbacks

	// True while this group's officers aren't known yet. The player's name in the lobby depends on them.
	bool IsLoading(uint64 steamGroupID) const;

	// Returns once IsLoading is false, which is right away unless the player uses this group's tag and signs in very early.
	void WaitFor(uint64 steamGroupID);

	TVector<CallsignTagInfo, DefaultEquals, DefaultCompare> * GetAvailableCallsignTags();
};

#endif
