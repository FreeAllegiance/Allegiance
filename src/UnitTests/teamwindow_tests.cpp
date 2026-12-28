#include "teamwindow.h"
#include "doctest/doctest.h"

TEST_SUITE("Teams window")
{
  TEST_CASE("the large window starts on and an open full list goes large only when requested")
  {
    CHECK(c_bLargeTeams);
    CHECK(ShowTeamWindow(true, false, true));
    CHECK_FALSE(ShowTeamWindow(false, false, true));
  }

  TEST_CASE("a request stays small for a short list, a closed list or the switch off")
  {
    CHECK_FALSE(ShowTeamWindow(true, true, true));
    CHECK_FALSE(ShowTeamWindow(true, false, false));
    CHECK_FALSE(ShowTeamWindow(true, false, true, false));
  }

  TEST_CASE("match time shows minutes and seconds")
  {
    CHECK(TeamClock(872) == "Match time 14:32");
  }

  TEST_CASE("match time starts at zero and keeps counting minutes past an hour")
  {
    CHECK(TeamClock(-1) == "Match time 0:00");
    CHECK(TeamClock(0) == "Match time 0:00");
    CHECK(TeamClock(3605) == "Match time 60:05");
  }

  TEST_CASE("a pilot shows kills even at zero")
  {
    CHECK(TeamKills(true, 3) == "3");
    CHECK(TeamKills(true, 0) == "0");
  }

  TEST_CASE("a drone leaves kills blank")
  {
    CHECK(TeamKills(false, 3) == "");
  }
}
