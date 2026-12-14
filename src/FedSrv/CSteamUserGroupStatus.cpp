#include "pch.h"

// The MSAlleg Steam Group ID. // TODO - Move this into the config file.
static const uint64 c_moderatorsGroupID = 103582791460031578ull;

// The MSAllegDev Steam Group ID. // TODO - Move this into the config file.
static const uint64 c_developersGroupID = 103582791460166537ull;

static CSteamID SteamIDFromString(const char *strSteamID)
{
	return CSteamID((uint64)strtoull(strSteamID, NULL, 0));
}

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

void CSteamUserGroupStatus::PrefetchStaffStatus(const char *strSteamID)
{
	CSteamID steamID = SteamIDFromString(strSteamID);
	if (steamID.IsValid() == false)
		return;

	SteamDispatcher::RequestGroupStatus(steamID, CSteamID(c_moderatorsGroupID));
	SteamDispatcher::RequestGroupStatus(steamID, CSteamID(c_developersGroupID));
}

bool CSteamUserGroupStatus::IsMemberOfModeratorsGroup(const char *strSteamID, DWORD maxWaitMs)
{
	return IsMemberOfGroup(SteamIDFromString(strSteamID), CSteamID(c_moderatorsGroupID), maxWaitMs);
}

bool CSteamUserGroupStatus::IsMemberOfDevelopersGroup(const char *strSteamID, DWORD maxWaitMs)
{
	return IsMemberOfDevelopersGroup(SteamIDFromString(strSteamID), maxWaitMs);
}

bool CSteamUserGroupStatus::IsMemberOfDevelopersGroup(CSteamID steamID, DWORD maxWaitMs)
{
	return IsMemberOfGroup(steamID, CSteamID(c_developersGroupID), maxWaitMs);
}
