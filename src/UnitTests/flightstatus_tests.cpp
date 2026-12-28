// The Software status bar at the top of the cockpit.
#include "flightstatus.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight status")
{
  TEST_CASE("the status bar starts on")
  {
    CHECK(c_bFlightStatus);
  }

  TEST_CASE("the bar is centered at 1920 by 1080")
  {
    const FlightBox box = GetStatusBox(1920, 1080);
    CHECK(box.x == 728);
    CHECK(box.y == 46);
    CHECK(box.width == 465);
    CHECK(box.height == 29);
  }

  TEST_CASE("only the top gap shrinks at 1366 by 768")
  {
    const FlightBox box = GetStatusBox(1366, 768);
    CHECK(box.x == 451);
    CHECK(box.y == 33);
    CHECK(box.width == 465);
    CHECK(box.height == 29);
  }

  TEST_CASE("the bar stays centered at 2560 by 1080")
  {
    const FlightBox box = GetStatusBox(2560, 1080);
    CHECK(box.x == 1048);
    CHECK(box.y == 46);
    CHECK(box.width == 465);
    CHECK(box.height == 29);
  }

  TEST_CASE("only modern flight with the Software center gets the replacement")
  {
    CHECK(UseFlightStatus(true, true, true, true));
    CHECK(UseFlightStatus(true, true, true, true, true));
    CHECK_FALSE(UseFlightStatus(false, true, true, true));
    CHECK_FALSE(UseFlightStatus(true, false, true, true));
    CHECK_FALSE(UseFlightStatus(true, true, false, true));
    CHECK_FALSE(UseFlightStatus(true, true, true, false));
  }

  TEST_CASE("a standing bar reserves its full height")
  {
    CHECK(GetStatusEnd(46, 29, true) == 75);
    CHECK(GetStatusEnd(46, 58, true) == 104);
  }

  TEST_CASE("a bar that is not standing reserves no space")
  {
    CHECK(GetStatusEnd(46, 29, false) == 0);
  }

  TEST_CASE("switching off leaves no box and no replacement")
  {
    const FlightBox box = GetStatusBox(1920, 1080, false);
    CHECK(box.x == 0);
    CHECK(box.y == 0);
    CHECK(box.width == 0);
    CHECK(box.height == 0);
    CHECK_FALSE(UseFlightStatus(true, true, true, true, false));
  }

  TEST_CASE("an empty room leaves no box")
  {
    const FlightBox boxes[] = { GetStatusBox(0, 1080), GetStatusBox(1920, 0) };
    for (const FlightBox& box : boxes) {
      CHECK(box.x == 0);
      CHECK(box.y == 0);
      CHECK(box.width == 0);
      CHECK(box.height == 0);
    }
  }
}
