// First places and least sizes in the cockpit.
#include "cockpitplaces.h"
#include "doctest/doctest.h"

static void CheckCockpitBox(FlightBox box, FlightBox wanted)
{
  CHECK(box.x == wanted.x);
  CHECK(box.y == wanted.y);
  CHECK(box.width == wanted.width);
  CHECK(box.height == wanted.height);
}

TEST_SUITE("Cockpit places")
{
  TEST_CASE("the factor stays at one through 1080 high")
  {
    CHECK(GetLargeFactor(1024, 768) == 1);
    CHECK(GetLargeFactor(1366, 768) == 1);
    CHECK(GetLargeFactor(1920, 1080) == 1);
    CHECK(GetLargeFactor(2560, 1080) == 1);
  }

  TEST_CASE("the smaller scale sets the large factor")
  {
    CHECK(GetLargeFactor(2880, 2160) == 1.5f);
    CHECK(GetLargeFactor(3840, 2160) == 2);
  }

  TEST_CASE("a missing side gives one")
  {
    CHECK(GetLargeFactor(0, 2160) == 1);
    CHECK(GetLargeFactor(-1, 2160) == 1);
    CHECK(GetLargeFactor(3840, 0) == 1);
    CHECK(GetLargeFactor(3840, -1) == 1);
  }

  TEST_CASE("Investments at 1920 by 1080")
  {
    CheckCockpitBox(GetCockpitInvestBox(1920, 1080), {14, 108, 580, 396});
  }

  TEST_CASE("Investments and Team leave the middle clear at 1024 by 768")
  {
    const FlightBox invest = GetCockpitInvestBox(1024, 768);
    const FlightBox team = GetCockpitTeamBox(1024, 768);
    CHECK(invest.width == 471);
    CHECK(invest.x + invest.width < 512);
    CHECK(team.width == 471);
    CHECK(team.x > 512);
    CHECK(team.x + team.width == 1017);
    CHECK(team.y == 134);
  }

  TEST_CASE("the sides keep their least height at 1366 by 768")
  {
    CheckCockpitBox(GetCockpitInvestBox(1366, 768), {10, 77, 580, 368});
    CheckCockpitBox(GetCockpitTeamBox(1366, 768), {776, 179, 580, 368});
    CheckCockpitBox(GetCockpitShortTeamBox(1366, 768), {1012, 179, 344, 278});
  }

  TEST_CASE("Investments stop at the bottom of a low room")
  {
    const FlightBox box = GetCockpitInvestBox(1024, 300);
    CHECK(box.y == 30);
    CHECK(box.height == 270);
  }

  TEST_CASE("Investments at 3840 by 2160")
  {
    CheckCockpitBox(GetCockpitInvestBox(3840, 2160), {28, 216, 1160, 792});
  }

  TEST_CASE("both Team sizes at 1920 by 1080")
  {
    CheckCockpitBox(GetCockpitTeamBox(1920, 1080), {1326, 252, 580, 368});
    CheckCockpitBox(GetCockpitShortTeamBox(1920, 1080), {1562, 252, 344, 278});
  }

  TEST_CASE("both Team sizes keep the right gap at 3840 by 2160")
  {
    const FlightBox team = GetCockpitTeamBox(3840, 2160);
    CHECK(team.x + team.width == 3812);
    CHECK(team.y == 504);
    CHECK(team.width == 1160);
    CHECK(team.height == 736);
    CheckCockpitBox(GetCockpitShortTeamBox(3840, 2160), {3124, 504, 688, 556});
  }

  TEST_CASE("Status keeps its old place and size through 1080 high")
  {
    CheckCockpitBox(GetCockpitStatusBox(1366, 768), GetStatusBox(1366, 768));
    CheckCockpitBox(GetCockpitStatusBox(1920, 1080), GetStatusBox(1920, 1080));
  }

  TEST_CASE("Status doubles and stays centered at 3840 by 2160")
  {
    CheckCockpitBox(GetCockpitStatusBox(3840, 2160), {1455, 92, 930, 58});
  }

  TEST_CASE("off gives empty boxes")
  {
    CheckCockpitBox(GetCockpitInvestBox(3840, 2160, false), {});
    CheckCockpitBox(GetCockpitTeamBox(3840, 2160, false), {});
    CheckCockpitBox(GetCockpitShortTeamBox(3840, 2160, false), {});
    CheckCockpitBox(GetCockpitStatusBox(3840, 2160, false), {});
  }

  TEST_CASE("move down only when the gap and bar need room")
  {
    CHECK(GetCockpitTop(10, 0, 5, 29) == 10);
    CHECK(GetCockpitTop(10, -1, 5, 29) == 10);
    CHECK(GetCockpitTop(108, 46, 5, 29) == 108);
    CHECK(GetCockpitTop(108, 92, 5, 29) == 126);
  }
}
