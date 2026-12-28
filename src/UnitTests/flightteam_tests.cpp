// Team on the right and Score on the left in flight.
#include "flightteam.h"
#include "doctest/doctest.h"

TEST_SUITE("Team and Score in flight")
{
  TEST_CASE("the switch starts on")
  {
    CHECK(c_bFlightTeam);
  }

  TEST_CASE("full Team at 1920 by 1080")
  {
    const FlightBox box = GetTeamBox(1920, 1080);
    CHECK(box.x == 1326);
    CHECK(box.y == 252);
    CHECK(box.width == 580);
    CHECK(box.height == 368);
  }

  TEST_CASE("short Team at 1920 by 1080")
  {
    const FlightBox box = GetShortTeamBox(1920, 1080);
    CHECK(box.x == 1562);
    CHECK(box.y == 252);
    CHECK(box.width == 344);
    CHECK(box.height == 278);
  }

  TEST_CASE("Score before text at 1920 by 1080")
  {
    const FlightBox box = GetScoreBox(1920, 1080);
    CHECK(box.x == 14);
    CHECK(box.y == 514);
    CHECK(box.width == 300);
    CHECK(box.height == 112);
  }

  TEST_CASE("full Team keeps the right gap and top at 960 by 540")
  {
    const FlightBox box = GetTeamBox(960, 540);
    CHECK(box.x + box.width == 953);
    CHECK(box.y == 126);
  }

  TEST_CASE("Score at 960 by 540")
  {
    const FlightBox box = GetScoreBox(960, 540);
    CHECK(box.x == 7);
    CHECK(box.y == 257);
    CHECK(box.width == 150);
    CHECK(box.height == 56);
  }

  TEST_CASE("off gives all three boxes zero width")
  {
    CHECK(GetTeamBox(1920, 1080, false).width == 0);
    CHECK(GetShortTeamBox(1920, 1080, false).width == 0);
    CHECK(GetScoreBox(1920, 1080, false).width == 0);
  }
}
