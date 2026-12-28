// The five checks before a match starts (src/Inc/startrules.h, called by src/FedSrv/readycheck.cpp and fsmission.cpp). Each rule is broken
// once here. readycheck_tests.cpp has the sizes and the balance of teams that are there already, teamplan_tests.cpp the teams that a waiting
// room makes.
#include "startrules.h"
#include "doctest/doctest.h"

static CommandCandidate Player(int rank, bool bLeads = false, bool bVolunteered = false, bool bDeclined = false)
{
  CommandCandidate candidate;
  candidate.rank = rank;
  candidate.bLeads = bLeads;
  candidate.bVolunteered = bVolunteered;
  candidate.bDeclined = bDeclined;
  return candidate;
}

TEST_SUITE("Start of a match")
{
  TEST_CASE("no commander: the highest rank commands, and not who was first")
  {
    CHECK(PickMatchCommander({ Player(3, true), Player(12), Player(7) }) == 1);
    CHECK(PickMatchCommander({}) == -1);
    CHECK(PickMatchCommander({ Player(1) }) == 0);
  }

  TEST_CASE("whoever volunteered commands, whatever the ranks")
  {
    CHECK(PickMatchCommander({ Player(3, false, true), Player(12, true) }) == 0);
  }

  TEST_CASE("somebody who declined commands only if everyone did, and then by rank")
  {
    CHECK(PickMatchCommander({ Player(3), Player(12, true, false, true) }) == 0);
    CHECK(PickMatchCommander({ Player(3, true, false, true), Player(12, false, false, true) }) == 1);
  }

  TEST_CASE("of the same rank, who leads now stays, and else who came first")
  {
    CHECK(PickMatchCommander({ Player(5), Player(5, true), Player(5) }) == 1);
    CHECK(PickMatchCommander({ Player(5), Player(5) }) == 0);
  }

  TEST_CASE("no faction chosen: the team keeps the one it started with")
  {
    CHECK(GetFactionAtStart(-1, false, 25) == 25);
    CHECK(GetFactionAtStart(999, false, 25) == 25);   // one that doesn't exist
    CHECK(GetFactionAtStart(35, true, 25) == 35);
  }

  TEST_CASE("too few players: the match doesn't start, and the text has the owner's own numbers")
  {
    CHECK(GetTooFewText(2, 2, 3, 3) == "2 teams of at least 2 need 4 players, and 3 are here");
    CHECK(GetTooFewText(2, 2, 2, 4) == "2 teams of at least 2 need 4 players, and only 2 of 4 are ready");
    CHECK(GetTooFewText(3, 1, 2, 2) == "3 teams of at least 1 need 3 players, and 2 are here");
    CHECK(GetTooFewText(2, 2, 4, 6) == "");
    CHECK(GetTooFewText(2, 1, 2, 2) == "");
  }

  TEST_CASE("called off: everyone reads that too few are left, or else how many weren't ready")
  {
    CHECK(GetCalledOffText(1, 1, 2) == "Too few players are left. The match waits for more.");    // one of two left during the countdown
    CHECK(GetCalledOffText(1, 2, 3) == "Too few players are left. The match waits for more.");    // both ready wouldn't be enough either
    CHECK(GetCalledOffText(1, 2, 2) == "Only 1 of 2 players were ready. The match waits for more.");
    CHECK(GetCalledOffText(0, 3, 1) == "Only 0 of 3 players were ready. The match waits for more.");    // after the owner's Start
  }

  TEST_CASE("alone, or with one team, a match can always start")
  {
    CHECK(StartsAtAnySize(2, 1));
    CHECK(StartsAtAnySize(6, 1));
    CHECK(StartsAtAnySize(1, 7));
    CHECK_FALSE(StartsAtAnySize(2, 2));
    CHECK_FALSE(StartsAtAnySize(1, 0)); // nobody isn't alone
    CHECK(GetTooFewText(2, 5, 1, 1) == "");
    CHECK(GetTooFewText(2, 5, 1, 3) == "");   // the only one who was ready
    CHECK(GetTooFewText(1, 5, 2, 2) == "");
  }

  TEST_CASE("the last seconds before the match are 3, 2, 1, and the 1 stays for a moment if the start is late")
  {
    CHECK(GetMatchCount(c_secondsToMatch) == 3);
    CHECK(GetMatchCount(3.2f) == 3);    // the clocks differ a little
    CHECK(GetMatchCount(2.01f) == 3);
    CHECK(GetMatchCount(2.0f) == 2);    // somebody who joins in between sees what is left
    CHECK(GetMatchCount(1.0f) == 1);
    CHECK(GetMatchCount(0.0f) == 1);
    CHECK(GetMatchCount(-0.9f) == 1);
    CHECK(GetMatchCount(-1.0f) == 0);   // it never stays on the screen
  }

  TEST_CASE("everyone is told why, but pressing Start again and again doesn't fill the chat")
  {
    CHECK(TellsEveryone(-1.0f));    // nobody was told yet
    CHECK_FALSE(TellsEveryone(0.5f));
    CHECK(TellsEveryone(5.0f));
  }
}
