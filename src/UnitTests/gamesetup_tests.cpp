// Game setup: which settings a game may have (MissionParams::Invalid, src/Igc/igc.h). The server checks every setup a player sends
// with it, in a waiting room's Game setup as on a classic team screen, and the balance setting that tools/randomize-test.ps1 switches
// between Auto and 1 has to pass it. tools/game-setup-test.ps1 checks in a real game that the match is played with what was chosen.
#include "../FedSrv/pch.h"
#include "doctest/doctest.h"

#include <string>

namespace
{

// What a player's setup screen sends, before they change anything: the defaults, with a winning condition
MissionParams FromClient()
{
  MissionParams mp;
  if (mp.IsNoWinningConditionsGame())
    mp.iGoalConquestPercentage = 100;
  return mp;
}

std::string Why(const MissionParams& mp, bool bFromClient = true)
{
  const char* sz = mp.Invalid(bFromClient);
  return sz ? sz : "";
}

}

TEST_SUITE("Game setup")
{
  TEST_CASE("the default settings are valid, from a player and from the server")
  {
    const MissionParams mp = FromClient();
    CHECK(Why(mp) == "");
    CHECK(Why(mp, false) == "");
  }

  TEST_CASE("the balance setting can be Auto or 1, as the Balance / Flush button needs")
  {
    MissionParams mp = FromClient();
    mp.iMaxImbalance = 0x7ffe;
    CHECK(Why(mp) == "");
    mp.iMaxImbalance = 1;
    CHECK(Why(mp) == "");
  }

  TEST_CASE("a game has 2 to 6 teams")
  {
    MissionParams mp = FromClient();
    for (int n = 2; n <= 6; n++)
    {
      mp.nTeams = n;
      CHECK(Why(mp) == "");
    }
    mp.nTeams = 1;
    CHECK(Why(mp) == "Number of teams must be between 2 and 6.");
    mp.nTeams = 7;
    CHECK(Why(mp) == "Number of teams must be between 2 and 6.");
  }

  TEST_CASE("a player may set 1 to 100 players a team, the server up to 200")
  {
    MissionParams mp = FromClient();
    mp.nMaxPlayersPerTeam = 100;
    CHECK(Why(mp) == "");
    mp.nMaxPlayersPerTeam = 101;
    CHECK(Why(mp) == "Maximum number of players must be between 1 and 100.");
    CHECK(Why(mp, false) == "");
    mp.nMaxPlayersPerTeam = 201;
    CHECK(Why(mp, false) == "Maximum number of players must be between 1 and 200.");
    mp.nMaxPlayersPerTeam = 0;
    CHECK(Why(mp) == "Maximum number of players must be between 1 and 100.");
  }

  TEST_CASE("the minimum team size is at least 1 and not above the maximum")
  {
    MissionParams mp = FromClient();
    mp.nMaxPlayersPerTeam = 10;
    mp.nMinPlayersPerTeam = 10;
    CHECK(Why(mp) == "");
    mp.nMinPlayersPerTeam = 11;
    CHECK(Why(mp) == "Minimum number of players must not be greater than the maximum number of players.");
    mp.nMinPlayersPerTeam = 0;
    CHECK(Why(mp) == "Minimum number of players must be 1 or greater.");
  }

  TEST_CASE("a player has to choose a winning condition")
  {
    MissionParams mp = FromClient();
    mp.iGoalConquestPercentage = 0;
    mp.iGoalTerritoryPercentage = 100;
    mp.nGoalTeamKills = 0;
    mp.dtGameLength = 0.0f;
    mp.fGoalTeamMoney = 0;
    mp.nGoalArtifactsCount = 0;
    mp.nGoalFlagsCount = 0;
    REQUIRE(mp.IsNoWinningConditionsGame());
    CHECK(Why(mp) == "You must choose one or more winning conditions.");
    mp.nGoalTeamKills = 20;
    CHECK(Why(mp) == "");
  }

  TEST_CASE("a player can't set the admin-only automatic restart")
  {
    MissionParams mp = FromClient();
    mp.bAutoRestart = true;
    CHECK(Why(mp) == "HACK: one or more admin-only flags are set.");
    CHECK(Why(mp, false) == "");
  }

  TEST_CASE("starting miners can't outnumber the most miners a team may have")
  {
    MissionParams mp = FromClient();
    mp.nMaxDronesPerTeam = 4;
    mp.nInitialMinersPerTeam = 4;
    CHECK(Why(mp) == "");
    mp.nInitialMinersPerTeam = 5;
    CHECK(Why(mp) == "Initial miners per team must be less than max miners per team.");
  }

  TEST_CASE("conquest can't be played with invulnerable bases")
  {
    MissionParams mp = FromClient();
    mp.iGoalConquestPercentage = 100;
    mp.bInvulnerableStations = true;
    CHECK(Why(mp).find("You can't play a conquest game with invulnerable stations") == 0);
  }
}
