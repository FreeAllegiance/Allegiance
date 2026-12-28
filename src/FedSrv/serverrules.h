#ifndef _SERVERRULES_H_
#define _SERVERRULES_H_

#include <functional>
#include <vector>

// Rules of the server as plain functions, so that src/UnitTests can check them without a running match. Each is called from the
// place it was taken out of, and needs the headers of pch.h first.

// Maps (FedSrv.CPP): whether the host of a game may choose these settings' map. Yes for a map the server makes itself, for the map
// the game has already (whoever runs the server may have started it with one), and for a map on the server's own list (maps.txt)
// with the number of teams it was made for. Nothing else: hosts pick from the server's map list only.
bool HostMayPickMap(const MissionParams& mpAsked, const MissionParams& mpNow, const StaticMapInfo* rgMaps, int cMaps);

// Waiting rooms (fsmission.cpp): whether this kind of game has one, for the players that the server places. Games the server lists by itself have
// one too (whoever joined one alone got the game setup, which can't start without a second team). Without one stay
// training, games that need an invitation or squads, games with bots for a team, and games that start by themselves.
inline bool GameHasWaitingRoom(const MissionParams& mp, bool bPaused, bool bByInvitation)
{
  return !bPaused && mp.bAllowRestart && !mp.bAutoRestart && !mp.bAutoStart && !mp.bDrones && !mp.bSquadGame
      && !bByInvitation && mp.nTotalMaxPlayersPerGame != 1; // training
}

// A line of maps.txt, "teams,name,file": false if it can't be right.
bool ReadMapLine(const char* szLine, StaticMapInfo& map);

// Administrators (FedSrv.CPP): the Steam ID that a line of admins.txt starts with, or 0 if it doesn't start with a person's ID.
// Anything after the ID is for people to read, such as a name.
uint64_t ReadAdminLine(const char* szLine);

// Kill bonus (fsship.cpp): the bonus cash for docking with this much cash that players dropped, with this kill bonus (0.25 for
// 25%). To the nearest dollar, but always less than half, which rounding a small amount could reach.
Money GetKillBonusCash(Money playerCash, float bonus);

// Loot (fsship.cpp): where the cash a player docks with goes, with their loot setting (bContributes) on or off. Nobody contributes
// in a waiting room. bToLeader: to their team's leader, if it has one; otherwise it stays with the player. bKeptLoot: it counts as
// loot they kept, which can pay for pilot upgrades. Only waiting-room cash with the setting on is neither.
struct LootBanking
{
  bool bToLeader;
  bool bKeptLoot;
};
LootBanking GetLootBanking(bool bContributes, bool bWaitingRoom);

// Team picks in a waiting room (teampicks.cpp).

// Whether a player who picks a team has to wait for its commander to accept them: not if the team accepts everyone (auto accept),
// not if that commander already accepted them on it, and not if it has no commander or they command it themselves.
bool PickHasToBeAccepted(bool bAutoAccept, bool bAcceptedOnThatTeam, bool bOtherCommander);

// Why a player can't pick a team (or NA for any), if they can't. They command a team: they can't pick another, and picking their
// own changes nothing. Otherwise not when the owner locked the teams, nor a team that is closed, refused them, or is full.
enum PickRefusal
{
  c_prNone,
  c_prCommandsIt,       // they command that team already
  c_prCommandsAnother,
  c_prLocked,
  c_prClosed,
  c_prRefused,
  c_prFull
};
PickRefusal GetPickRefusal(SideID sideID, SideID sideCommands, bool bLocked, bool bOpen, bool bRefused, int cPickedByOthers,
                           int nMaxPlayersPerTeam);

// Whether a commander accepting a player changes anything: yes if the team refused them before, or if they picked it and wait.
bool PickAcceptChanges(bool bWasRefused, bool bPicked, bool bAccepted);

// Whether a player that the commander of sideID rejects is still wanted by any other team that is open. rgbOpen: which teams of the
// match are open. refused: the SideMask of the teams that refused them so far.
bool HasOtherTeamLeft(SideID sideID, const bool rgbOpen[c_cSidesMax], unsigned char refused);

// What a commander's rejection does. The owner can't be left without any team, so that one is refused. A player no other team
// wants leaves the game.
enum PickRejection
{
  c_prjRefused,
  c_prjRejected,
  c_prjRejectedAndLeaves
};
PickRejection GetPickRejection(bool bOtherTeamLeft, bool bOwner);

// Ready check (readycheck.cpp).

// A team of a game without a waiting room, as its Start sees it.
struct StartTeam
{
  ZString strName;
  bool    bActive;
  int     cPlayers;
};

// Everything that keeps these teams from starting a match, for people to read, with the owner's own numbers, or empty if nothing does.
// Each team in the order of the game: too small, too large, not ready (a team that is too small is never ready), and then
// whether the teams are uneven, by size or, with the balance setting on Auto, by rank. An empty team that is off doesn't count
// when the game allows empty teams. bSizesOnly: don't look at who is ready. A waiting room asks this about the teams it would make.
// Who can start at any size (StartsAtAnySize, src/Inc/startrules.h) isn't asked here.
// The three functions are asked as CFSMission::GetStartBlockers always asked them: getRankSum(i) once for each team that counts, in
// order, getReady(i) only for a team that could be ready, and getRankThreshold() only when the sizes are balanced and it is Auto.
ZString GetStartBlockers(const MissionParams& mp, const std::vector<StartTeam>& teams, bool bSizesOnly,
                         const std::function<int(int)>& getRankSum, const std::function<bool(int)>& getReady,
                         const std::function<int()>& getRankThreshold);

// A waiting room's ready check is over once the match can't start, everyone is ready, or the time is up.
bool IsReadyCheckOver(bool bCanStart, int cReady, int cPlayers, bool bTimeLeft);

// How many ready players the match needs: one if the owner pressed Start, otherwise as many as the automatic start needs.
int GetReadyNeeded(int cNeededToStart, bool bStartPressed);

// Whether enough are ready for the match when the ready check is over, or the check is called off. The sizes of the teams come after this.
bool ReadyCheckStarts(bool bCanStart, int cReady, int cNeeded);

// The countdown to the match after that (c_secondsToMatch). bCanPlay is false as soon as too few are left or the teams don't fit any more.
// It always ends: at zero the match starts once, or it is called off and somebody has to press Start again.
enum class MatchCountdown { Runs, Starts, CalledOff };
MatchCountdown GetMatchCountdown(bool bCanPlay, bool bTimeLeft);

// Whether a match that is about to start waits for the owner's changes in Game setup (bUnsaved). Their game is asked to save them, and the
// match waits for that until the time is up. Then it starts without them, so nobody can hold up the others.
bool WaitsForSettings(bool bUnsaved, bool bAsked, bool bTimeLeft);

#endif
