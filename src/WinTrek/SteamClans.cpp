#include "pch.h"
#include "SteamClans.h"

// BT - STEAM
#ifdef STEAM_APP_ID

static const int c_maxGroups = 10;
static const DWORD c_msForOfficers = 3000;

SteamClans::SteamClans() :
	m_dwAsked(GetTickCount())
{
	int nGroups = SteamFriends()->GetClanCount();
	for (int i = 0; i < nGroups && (int)m_groups.size() < c_maxGroups; ++i)
	{
		CSteamID groupSteamID = SteamFriends()->GetClanByIndex(i);
		ZString szGroupTag = SteamFriends()->GetClanTag(groupSteamID);

		// Don't do the expensive officer call unless there is actually a tag associated with the group.
		if(szGroupTag.GetLength() == 0)
			continue;

		std::unique_ptr<Group> pgroup(new Group());
		pgroup->m_id = groupSteamID;
		pgroup->m_tag = szGroupTag;
		pgroup->m_result.Set(SteamFriends()->RequestClanOfficerList(groupSteamID), pgroup.get(), &Group::OnOfficerList);
		m_groups.push_back(std::move(pgroup));
	}
}

void SteamClans::Group::OnOfficerList(ClanOfficerListResponse_t *pCallback, bool bIOFailure)
{
	m_bAnswered = true;
}

bool SteamClans::IsTimeUp() const
{
	return GetTickCount() - m_dwAsked >= c_msForOfficers;
}

void SteamClans::Update()
{
	if (m_groups.empty())
		return;

	int cAnswered = 0;
	for (const auto& pgroup : m_groups)
	{
		if (pgroup->m_bAnswered)
			cAnswered++;
	}
	if (cAnswered < (int)m_groups.size() && !IsTimeUp())
		return;

	debugf("Steam groups: %d of %d with a tag answered in %d ms\n", cAnswered, (int)m_groups.size(), (int)(GetTickCount() - m_dwAsked));

	// in Steam's order, whatever order the answers came in
	for (const auto& pgroup : m_groups)
	{
		if (pgroup->m_bAnswered)
			AddTag(*pgroup);
	}
	m_groups.clear();
}

void SteamClans::AddTag(const Group& group)
{
	CSteamID currentUser;
	if (SteamUser() != nullptr)
		currentUser = SteamUser()->GetSteamID();

	int nOfficers = SteamFriends()->GetClanOfficerCount(group.m_id);
	bool isOfficer = false;
	for (int j = 0; j < nOfficers; j++)
	{
		if (currentUser == SteamFriends()->GetClanOfficerByIndex(group.m_id, j))
		{
			isOfficer = true;
			break;
		}
	}

	CallsignTagInfo callsignInfo(group.m_tag, group.m_id.ConvertToUint64(), m_availableCallsignTags.GetCount(), isOfficer);

	if (callsignInfo.m_callsignTag.GetLength() > 0 && m_availableCallsignTags.Find(callsignInfo) < 0)
		m_availableCallsignTags.PushEnd(callsignInfo);
}

bool SteamClans::IsLoading(uint64 steamGroupID) const
{
	for (const auto& pgroup : m_groups)
	{
		if (pgroup->m_id.ConvertToUint64() == steamGroupID)
			return !pgroup->m_bAnswered && !IsTimeUp();
	}
	return false;
}

void SteamClans::WaitFor(uint64 steamGroupID)
{
	if (m_groups.empty() || steamGroupID == 0)
		return;

	// Answers only arrive in here. On a slow PC the time can be up before the first frame, with the answers waiting.
	SteamAPI_RunCallbacks();
	while (IsLoading(steamGroupID))
	{
		Sleep(10);
		SteamAPI_RunCallbacks();
	}
}

TVector<CallsignTagInfo, DefaultEquals, DefaultCompare> * SteamClans::GetAvailableCallsignTags()
{
	return &m_availableCallsignTags;
}

#endif
