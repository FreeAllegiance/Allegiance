// Which games have a waiting room (GameHasWaitingRoom in src/FedSrv/serverrules.h, called by CFSMission::CanHaveWaitingRoom): also the ones that the
// server lists by itself.
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

namespace
{
  MissionParams MakeGame()
  {
    MissionParams mp;
    mp.Reset();
    mp.nTotalMaxPlayersPerGame = 100;
    return mp;
  }
}

TEST_SUITE("Which games have a waiting room")
{
  TEST_CASE("a game that a player created")
  {
    CHECK(GameHasWaitingRoom(MakeGame(), false, false));
  }

  TEST_CASE("a game that the server lists by itself")
  {
    MissionParams mp = MakeGame();
    mp.bObjectModelCreated = true;
    CHECK(GameHasWaitingRoom(mp, false, false));
  }

  TEST_CASE("not training, squads, invitations, bots, or a game that starts by itself")
  {
    MissionParams mp = MakeGame();
    mp.nTotalMaxPlayersPerGame = 1;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));

    mp = MakeGame();
    mp.bSquadGame = true;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));

    mp = MakeGame();
    mp.bDrones = true;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));

    mp = MakeGame();
    mp.bAutoStart = true;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));

    mp = MakeGame();
    mp.bAutoRestart = true;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));

    CHECK_FALSE(GameHasWaitingRoom(MakeGame(), false, true));
  }

  TEST_CASE("not while the server is paused, and not in a game that is played once")
  {
    CHECK_FALSE(GameHasWaitingRoom(MakeGame(), true, false));

    MissionParams mp = MakeGame();
    mp.bAllowRestart = false;
    CHECK_FALSE(GameHasWaitingRoom(mp, false, false));
  }
}
