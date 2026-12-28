#pragma once

// Steam group membership checks.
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
	// All of these take a Steam ID that Steam has authenticated, never one taken from what a client sent
	// (such as its CD key): the cached answers would let anyone claim another user's group membership.

	// Starts the moderator and developer group requests for this player, so later checks are answered from cache.
	static void PrefetchStaffStatus(CSteamID steamID);

	// Never waits. Returns false if Steam's answer for either group isn't cached yet (and asks for it): the caller
	// can't tell a moderator from a normal player then. An invalid Steam ID is known not to be staff.
	static bool TryGetStaffStatus(CSteamID steamID, bool &isStaff);

	static bool IsMemberOfModeratorsGroup(CSteamID steamID, DWORD maxWaitMs = 0);
	static bool IsMemberOfDevelopersGroup(CSteamID steamID, DWORD maxWaitMs = 0);
};
