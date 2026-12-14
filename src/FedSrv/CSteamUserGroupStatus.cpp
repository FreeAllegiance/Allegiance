#include "pch.h"

// The MSAlleg Steam Group ID. // TODO - Move this into the config file.
static const uint64 c_moderatorsGroupID = 103582791460031578ull;

// The MSAllegDev Steam Group ID. // TODO - Move this into the config file.
static const uint64 c_developersGroupID = 103582791460166537ull;

// Returns true if the user is a member of the group. If the answer is not cached yet, a request is sent and this
// waits up to maxWaitMs for it (pumping Steam only if this is the receive thread); otherwise it answers false.
bool CSteamUserGroupStatus::IsMemberOfGroup(CSteamID userID, CSteamID groupID, DWORD maxWaitMs)
{
	bool isMember = false;
	bool isOfficer = false;

	if (userID.IsValid() == false)
		return false;

	if (SteamDispatcher::TryGetGroupStatus(userID, groupID, isMember, isOfficer) == true)
		return isMember;

	// No request on its way means no reply is coming: don't wait for one.
	if (SteamDispatcher::RequestGroupStatus(userID, groupID) == false)
		return false;

	DWORD dwStart = GetTickCount();
	while (GetTickCount() - dwStart < maxWaitMs && SteamDispatcher::IsShuttingDown() == false)
	{
		SteamDispatcher::WaitStep(50);

		// Checked before the cache, so a reply that lands in between is still seen below.
		bool pending = SteamDispatcher::IsGroupStatusPending(userID, groupID);

		if (SteamDispatcher::TryGetGroupStatus(userID, groupID, isMember, isOfficer) == true)
			return isMember;

		if (pending == false)
			break;
	}

	return false;
}

void CSteamUserGroupStatus::PrefetchStaffStatus(CSteamID steamID)
{
	if (steamID.IsValid() == false)
		return;

	SteamDispatcher::RequestGroupStatus(steamID, CSteamID(c_moderatorsGroupID));
	SteamDispatcher::RequestGroupStatus(steamID, CSteamID(c_developersGroupID));
}

bool CSteamUserGroupStatus::TryGetStaffStatus(CSteamID steamID, bool &isStaff)
{
	isStaff = false;
	if (steamID.IsValid() == false)
		return true;

	bool isModerator = false, isDeveloper = false, isOfficer = false;
	bool knowModerator = SteamDispatcher::TryGetGroupStatus(steamID, CSteamID(c_moderatorsGroupID), isModerator, isOfficer);
	bool knowDeveloper = SteamDispatcher::TryGetGroupStatus(steamID, CSteamID(c_developersGroupID), isDeveloper, isOfficer);

	// Either one being a member is enough to know.
	if ((knowModerator && isModerator) || (knowDeveloper && isDeveloper))
	{
		isStaff = true;
		return true;
	}

	if (knowModerator && knowDeveloper)
		return true;

	PrefetchStaffStatus(steamID);
	return false;
}

bool CSteamUserGroupStatus::IsMemberOfModeratorsGroup(CSteamID steamID, DWORD maxWaitMs)
{
	return IsMemberOfGroup(steamID, CSteamID(c_moderatorsGroupID), maxWaitMs);
}

bool CSteamUserGroupStatus::IsMemberOfDevelopersGroup(CSteamID steamID, DWORD maxWaitMs)
{
	return IsMemberOfGroup(steamID, CSteamID(c_developersGroupID), maxWaitMs);
}
