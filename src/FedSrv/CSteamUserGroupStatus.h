#pragma once

// BT - STEAM - Steam group membership checks.
//
// Answers come from SteamDispatcher's cache. Callers on the receive thread should pass maxWaitMs = 0 (the default)
// so the server never freezes waiting for Steam; PrefetchStaffStatus is called when a player joins so the answer
// is already cached by the time it is needed. Before this, every check spun for up to 10 seconds, pumping Steam
// from whatever thread called it.
class CSteamUserGroupStatus
{
private:
	static bool IsMemberOfGroup(CSteamID userID, CSteamID groupID, DWORD maxWaitMs);

public:
	// Starts the moderator and developer group requests for this player, so later checks are answered from cache.
	static void PrefetchStaffStatus(const char *strSteamID);

	static bool IsMemberOfModeratorsGroup(const char *strSteamID, DWORD maxWaitMs = 0);

	static bool IsMemberOfDevelopersGroup(const char *strSteamID, DWORD maxWaitMs = 0);
	static bool IsMemberOfDevelopersGroup(CSteamID steamID, DWORD maxWaitMs = 0);
};
