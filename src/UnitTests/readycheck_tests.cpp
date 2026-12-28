// Ready check: when a waiting room's ready check ends and whether the match starts, and what keeps a classic game from starting
// (src/FedSrv/serverrules.h, called by CFSMission::UpdateReadyCheck and GetStartBlockers in readycheck.cpp).
// tools/ready-check-test.ps1 goes through the ready check in a real game: the automatic start is called off with 1 of 2 ready and 2
// needed, and the owner's Start starts the match with 1 of 2. What else a start needs is in startrules_tests.cpp.
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

#include <string>
#include <vector>

namespace
{

StartTeam Team(const char* szName, int cPlayers, bool bActive = true)
{
  StartTeam team;
  team.strName = szName;
  team.bActive = bActive;
  team.cPlayers = cPlayers;
  return team;
}

// GetStartBlockers with these ready flags and rank sums, counting what it asks
struct Blockers
{
  std::vector<bool> rgbReady;
  std::vector<int>  rgRankSum;
  int               rankThreshold = 1000;
  std::vector<int>  ranksAsked, readyAsked;
  int               cThresholdAsked = 0;

  std::string Get(const MissionParams& mp, const std::vector<StartTeam>& teams, bool bSizesOnly = false)
  {
    const ZString str = GetStartBlockers(mp, teams, bSizesOnly,
      [this](int i) { ranksAsked.push_back(i); return i < (int)rgRankSum.size() ? rgRankSum[i] : 1; },
      [this](int i) { readyAsked.push_back(i); return i < (int)rgbReady.size() && rgbReady[i]; },
      [this]() { cThresholdAsked++; return rankThreshold; });
    return std::string((PCC)str);
  }
};

}

TEST_SUITE("Ready check")
{
  TEST_CASE("the countdown after it runs to zero and starts the match then, or is called off as soon as the match can't be played")
  {
    CHECK(GetMatchCountdown(true, true) == MatchCountdown::Runs);
    CHECK(GetMatchCountdown(true, false) == MatchCountdown::Starts);
    CHECK(GetMatchCountdown(false, true) == MatchCountdown::CalledOff);
    CHECK(GetMatchCountdown(false, false) == MatchCountdown::CalledOff);  // at zero too
  }

  TEST_CASE("the automatic start is called off when 1 of 2 are ready and 2 are needed")
  {
    CHECK(IsReadyCheckOver(true, 1, 2, false));       // the time is up
    const int cNeeded = GetReadyNeeded(2, false);
    CHECK(cNeeded == 2);
    CHECK_FALSE(ReadyCheckStarts(true, 1, cNeeded));
  }

  TEST_CASE("the owner's Start starts the match with however many are ready, even 1 of 2")
  {
    const int cNeeded = GetReadyNeeded(2, true);
    CHECK(cNeeded == 1);
    CHECK(ReadyCheckStarts(true, 1, cNeeded));
    CHECK_FALSE(ReadyCheckStarts(true, 0, cNeeded));
  }

  TEST_CASE("the check waits while players haven't answered and there is time")
  {
    CHECK_FALSE(IsReadyCheckOver(true, 1, 2, true));
    CHECK_FALSE(IsReadyCheckOver(true, 0, 5, true));
  }

  TEST_CASE("the check is over as soon as everyone is ready")
  {
    CHECK(IsReadyCheckOver(true, 2, 2, true));
    CHECK(ReadyCheckStarts(true, 2, GetReadyNeeded(2, false)));
  }

  TEST_CASE("when the match can't start, the check is over and called off")
  {
    CHECK(IsReadyCheckOver(false, 0, 2, true));
    CHECK_FALSE(ReadyCheckStarts(false, 2, 1));
  }

  TEST_CASE("enough ready players start the automatic match without everyone")
  {
    CHECK(ReadyCheckStarts(true, 3, GetReadyNeeded(3, false)));
    CHECK_FALSE(ReadyCheckStarts(true, 2, GetReadyNeeded(3, false)));
  }

  TEST_CASE("the owner has changes in Game setup that aren't saved: the match waits for them, but not for long")
  {
    CHECK(WaitsForSettings(true, false, false));        // their game wasn't asked yet
    CHECK(WaitsForSettings(true, true, true));          // it was, and they are on their way
    CHECK_FALSE(WaitsForSettings(false, true, true));   // here they are, so the match starts at once
    CHECK_FALSE(WaitsForSettings(true, true, false));   // they never came
    CHECK_FALSE(WaitsForSettings(false, false, false)); // nothing to save
  }

  TEST_CASE("a classic game is refused while Team 1 is away and Team 2 is empty, both reasons in team order")
  {
    MissionParams mp;
    Blockers blockers;
    blockers.rgbReady = { false, false };
    CHECK(blockers.Get(mp, { Team("Team 1", 1), Team("Team 2", 0) }) == "Team 1 is not ready; Team 2 has 0 players and needs 1");
  }

  TEST_CASE("with Team 2 switched off and empty teams allowed, only Team 1's readiness counts")
  {
    MissionParams mp;
    mp.bAllowEmptyTeams = true;
    Blockers blockers;
    blockers.rgbReady = { false, false };
    CHECK(blockers.Get(mp, { Team("Team 1", 1), Team("Team 2", 0, false) }) == "Team 1 is not ready");
    CHECK(blockers.ranksAsked == std::vector<int>{ 0 });    // the team that doesn't count isn't asked
  }

  TEST_CASE("ready teams of the right sizes can start")
  {
    MissionParams mp;
    Blockers blockers;
    blockers.rgbReady = { true, true };
    CHECK(blockers.Get(mp, { Team("Team 1", 2), Team("Team 2", 2) }) == "");
  }

  TEST_CASE("a team that is too small is never asked whether it is ready")
  {
    MissionParams mp;
    mp.nMinPlayersPerTeam = 2;
    Blockers blockers;
    blockers.rgbReady = { true, false };
    CHECK(blockers.Get(mp, { Team("Team 1", 2), Team("Team 2", 1) }) == "Team 2 has 1 player and needs 2");
    CHECK(blockers.readyAsked == std::vector<int>{ 0 });
  }

  TEST_CASE("with sizes only, nobody's readiness counts")
  {
    MissionParams mp;
    Blockers blockers;
    blockers.rgbReady = { false, false };
    CHECK(blockers.Get(mp, { Team("Team 1", 1), Team("Team 2", 1) }, true) == "");
    CHECK(blockers.readyAsked.empty());
  }

  TEST_CASE("a team above the maximum size is named")
  {
    MissionParams mp;
    mp.nMaxPlayersPerTeam = 3;
    mp.iMaxImbalance = 10;
    Blockers blockers;
    blockers.rgbReady = { true, true };
    CHECK(blockers.Get(mp, { Team("Team 1", 4), Team("Team 2", 3) }) == "Team 1 has 4 players and can have 3");
  }

  TEST_CASE("teams that differ by more players than the balance setting allows are unbalanced")
  {
    MissionParams mp;
    mp.iMaxImbalance = 1;
    Blockers blockers;
    blockers.rgbReady = { true, true };
    CHECK(blockers.Get(mp, { Team("Team 1", 3), Team("Team 2", 1) }) == "Team 1 has 3 players and Team 2 has 1, but a team may be only 1 ahead");
    CHECK(blockers.Get(mp, { Team("Team 1", 2), Team("Team 2", 1) }) == "");
    CHECK(blockers.cThresholdAsked == 0);   // only Auto balances by rank
  }

  TEST_CASE("with the balance setting on Auto, teams whose ranks differ by more than the threshold are unbalanced")
  {
    MissionParams mp;
    mp.iMaxImbalance = 0x7ffe;
    Blockers blockers;
    blockers.rgbReady = { true, true };
    blockers.rgRankSum = { 30, 10 };
    blockers.rankThreshold = 19;
    CHECK(blockers.Get(mp, { Team("Team 1", 2), Team("Team 2", 2) }) == "the ranks on Team 1 are too far above those on Team 2");
    blockers.rankThreshold = 20;
    CHECK(blockers.Get(mp, { Team("Team 1", 2), Team("Team 2", 2) }) == "");
    CHECK(blockers.cThresholdAsked == 2);
  }

  TEST_CASE("every reason is listed, the teams' first and then the balance")
  {
    MissionParams mp;
    mp.nMinPlayersPerTeam = 2;
    mp.iMaxImbalance = 1;
    Blockers blockers;
    blockers.rgbReady = { false, false, false };
    CHECK(blockers.Get(mp, { Team("Team 1", 4), Team("Team 2", 1), Team("Team 3", 2) })
          == "Team 1 is not ready; Team 2 has 1 player and needs 2; Team 3 is not ready; Team 1 has 4 players and Team 2 has 1, but a team may be only 1 ahead");
    CHECK(blockers.ranksAsked == std::vector<int>{ 0, 1, 2 });
  }
}
