// Team choice: who plays on which team when a waiting room's match starts (MakeTeamPlan, src/FedSrv/teamplan.cpp).
// Picking a team, joining a friend's team, a commander refusing someone, and the rebalancing after that.
// tools/team-choice-test.ps1 checks the same rules in a real game.
#include "doctest/doctest.h"

#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>
#include "../FedSrv/teamplan.h"

namespace
{

TeamPlanRules Rules(int nTeams = 2, int nMaxPlayers = 10, int maxDifference = 1, int maxRankGap = -1)
{
  TeamPlanRules rules;
  rules.nTeams = nTeams;
  for (int i = 0; i < 8; i++)
    rules.rgbOpen[i] = i < nTeams;
  rules.nMaxPlayers = nMaxPlayers;
  rules.maxDifference = maxDifference;
  rules.maxRankGap = maxRankGap;
  return rules;
}

TeamPlanPlayer Any(int rank)
{
  TeamPlanPlayer player;
  player.rank = rank;
  return player;
}

TeamPlanPlayer Picks(int rank, int side)
{
  TeamPlanPlayer player;
  player.rank = rank;
  player.kind = c_tpkPick;
  player.side = side;
  return player;
}

TeamPlanPlayer Commands(int rank, int side)
{
  TeamPlanPlayer player;
  player.rank = rank;
  player.kind = c_tpkFixed;
  player.side = side;
  return player;
}

TeamPlanPlayer FriendOf(int rank, int friendIndex)
{
  TeamPlanPlayer player;
  player.rank = rank;
  player.friendIndex = friendIndex;
  return player;
}

int CountOn(const std::vector<TeamPlanPlayer>& players, int side)
{
  return (int)std::count_if(players.begin(), players.end(), [=](const TeamPlanPlayer& p) { return p.side == side; });
}

}

TEST_SUITE("Team choice")
{
  TEST_CASE("without choices, each player goes to the team with the lowest ranks")
  {
    std::vector<TeamPlanPlayer> players = { Any(4), Any(3), Any(2), Any(1) };
    MakeTeamPlan(players, Rules());
    CHECK(players[0].side == 0);
    CHECK(players[1].side == 1);
    CHECK(players[2].side == 1);   // 3 is still lower than 4
    CHECK(players[3].side == 0);   // 4 + 1 against 3 + 2
  }

  TEST_CASE("a player who picked a team plays on it")
  {
    std::vector<TeamPlanPlayer> players = { Any(3), Any(2), Picks(1, 1) };
    MakeTeamPlan(players, Rules());
    CHECK(players[2].side == 1);
    CHECK(players[2].kind == c_tpkPick);
    CHECK(players[0].side == 0);
    CHECK(players[1].side == 1);
  }

  TEST_CASE("a refused player never goes to the team that refused them")
  {
    std::vector<TeamPlanPlayer> players = { Any(3), Any(2) };
    players[0].refused = 1u << 0;
    MakeTeamPlan(players, Rules());
    CHECK(players[0].side == 1);
    CHECK(players[1].side == 0);
  }

  TEST_CASE("a pick of a team that refused the player is dropped, and they go anywhere else")
  {
    std::vector<TeamPlanPlayer> players = { Picks(3, 0), Any(2) };
    players[0].refused = 1u << 0;
    MakeTeamPlan(players, Rules());
    CHECK(players[0].kind == c_tpkAny);
    CHECK(players[0].side == 1);
  }

  TEST_CASE("a pick of a closed team is dropped")
  {
    TeamPlanRules rules = Rules(3);
    rules.rgbOpen[2] = false;
    std::vector<TeamPlanPlayer> players = { Picks(2, 2), Any(1), Any(1) };
    MakeTeamPlan(players, rules);
    CHECK(players[0].kind == c_tpkAny);
    for (const TeamPlanPlayer& player : players)
      CHECK(player.side != 2);
  }

  TEST_CASE("a player whose team is full stays off every team")
  {
    std::vector<TeamPlanPlayer> players = { Any(3), Any(2), Any(1) };
    MakeTeamPlan(players, Rules(2, 1));
    CHECK(players[0].side >= 0);
    CHECK(players[1].side >= 0);
    CHECK(players[0].side != players[1].side);
    CHECK(players[2].side == -1);
  }

  TEST_CASE("a player joins a friend's team, and both count as having chosen")
  {
    std::vector<TeamPlanPlayer> players = { Any(4), FriendOf(3, 0), Any(2), Any(1) };
    MakeTeamPlan(players, Rules());
    CHECK(players[1].side == players[0].side);
    CHECK(players[0].kind == c_tpkFriend);
    CHECK(players[1].kind == c_tpkFriend);
    CHECK(players[2].kind == c_tpkAny);
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);
  }

  TEST_CASE("a friend follows a player to the team that player picked")
  {
    std::vector<TeamPlanPlayer> players = { Picks(3, 1), Any(2), FriendOf(1, 0) };
    MakeTeamPlan(players, Rules());
    CHECK(players[0].side == 1);
    CHECK(players[2].side == 1);
  }

  TEST_CASE("friends of friends end up together")
  {
    std::vector<TeamPlanPlayer> players = { Any(4), Any(3), FriendOf(2, 0), FriendOf(1, 2) };
    MakeTeamPlan(players, Rules(2, 10, -1));
    CHECK(players[2].side == players[0].side);
    CHECK(players[3].side == players[0].side);
  }

  TEST_CASE("too many picks of one team: the lowest ranked who picked it moves")
  {
    std::vector<TeamPlanPlayer> players = { Picks(4, 0), Picks(3, 0), Picks(2, 0), Any(1) };
    MakeTeamPlan(players, Rules());
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);
    CHECK(players[0].side == 0);
    CHECK(players[1].side == 0);
    CHECK(players[2].side == 1);
    CHECK(players[3].side == 1);
  }

  TEST_CASE("a player who goes anywhere moves before one who picked a team")
  {
    // all on team 0 at first: a commander, two who picked it, and a friend of the commander
    std::vector<TeamPlanPlayer> players = { Commands(4, 0), Picks(3, 0), FriendOf(2, 0), Picks(1, 0) };
    MakeTeamPlan(players, Rules());
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);
    CHECK(players[0].side == 0);
    CHECK(players[2].side == 1);   // the friend moves first, as a friend bothers less than a pick
  }

  TEST_CASE("a commander never moves, even when everyone picked their team")
  {
    std::vector<TeamPlanPlayer> players = { Commands(1, 0), Picks(1, 0), Picks(1, 0), Picks(1, 0) };
    MakeTeamPlan(players, Rules());
    CHECK(players[0].side == 0);
    CHECK(players[0].kind == c_tpkFixed);
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);
  }

  TEST_CASE("without a limit on the difference, picks stay as they are")
  {
    std::vector<TeamPlanPlayer> players = { Picks(3, 0), Picks(2, 0), Picks(1, 0), Any(1) };
    MakeTeamPlan(players, Rules(2, 10, -1));
    CHECK(players[0].side == 0);
    CHECK(players[1].side == 0);
    CHECK(players[2].side == 0);
    CHECK(players[3].side == 1);
  }

  TEST_CASE("the rank gap between teams is closed by moving players who chose")
  {
    std::vector<TeamPlanPlayer> players = { Picks(10, 0), Picks(9, 0), Any(2), Any(1) };
    MakeTeamPlan(players, Rules(2, 10, 1, 5));
    int rgSum[2] = {};
    for (const TeamPlanPlayer& player : players)
    {
      REQUIRE(player.side >= 0);
      rgSum[player.side] += player.rank;
    }
    CHECK(std::abs(rgSum[0] - rgSum[1]) <= 5);   // 19 against 3 at first
    CHECK(players[0].side != players[1].side);
  }

  TEST_CASE("each open team gets its smallest size, also when nobody picked one")
  {
    TeamPlanRules rules = Rules(2, 10, -1, 100);
    std::vector<TeamPlanPlayer> players = { Any(20), Any(1), Any(1), Any(1) };
    MakeTeamPlan(players, rules);
    CHECK(CountOn(players, players[0].side) == 1);  // by rank only
    rules.nMinPlayers = 2;
    players = { Any(20), Any(1), Any(1), Any(1) };
    MakeTeamPlan(players, rules);
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);
  }

  TEST_CASE("picks give way to the smallest size, but a team that refused somebody doesn't get them")
  {
    TeamPlanRules rules = Rules(2, 10, -1);
    rules.nMinPlayers = 2;
    std::vector<TeamPlanPlayer> players = { Picks(4, 0), Picks(3, 0), Picks(2, 0), Picks(1, 1) };
    MakeTeamPlan(players, rules);
    CHECK(CountOn(players, 0) == 2);
    CHECK(CountOn(players, 1) == 2);

    players = { Picks(4, 0), Picks(3, 0), Picks(2, 0), Picks(1, 1) };
    for (int i = 0; i < 3; i++)
      players[i].refused = 1u << 1;
    MakeTeamPlan(players, rules);
    CHECK(CountOn(players, 1) == 1);    // so this match doesn't start
  }

  TEST_CASE("without enough players for every team, the smallest size changes nothing")
  {
    TeamPlanRules rules = Rules(2, 10, -1);
    rules.nMinPlayers = 3;
    std::vector<TeamPlanPlayer> players = { Picks(3, 0), Picks(2, 0), Picks(1, 0), Any(1) };
    MakeTeamPlan(players, rules);
    CHECK(CountOn(players, 0) == 3);
    CHECK(CountOn(players, 1) == 1);
  }
}
