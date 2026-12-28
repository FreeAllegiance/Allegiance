// The frame for the main round bars (item 17).
#include "flightrings.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight rings")
{
  TEST_CASE("the rings start on")
  {
    CHECK(c_bFlightRings);
  }

  TEST_CASE("the frame at 1920 by 1080")
  {
    const FlightBox box = GetRingBox(1920, 1080);
    CHECK(box.x == 806);
    CHECK(box.y == 387);
    CHECK(box.width == 308);
    CHECK(box.height == 372);
  }

  TEST_CASE("the top rounds up at 960 by 540")
  {
    const FlightBox box = GetRingBox(960, 540);
    CHECK(box.x == 403);
    CHECK(box.y == 194);
    CHECK(box.width == 154);
    CHECK(box.height == 186);
  }

  TEST_CASE("the rings fill the starting width")
  {
    CHECK(GetRingDiameter(308, 372, 64) == 308);
  }

  TEST_CASE("extra width alone leaves the rings the same size")
  {
    CHECK(GetRingDiameter(400, 372, 64) == 308);
  }

  TEST_CASE("a shorter frame leaves room below the rings")
  {
    CHECK(GetRingDiameter(308, 300, 64) == 236);
    CHECK(GetRingDiameter(308, 60, 64) == 0);
  }

  TEST_CASE("the frame has no height when off")
  {
    CHECK(GetRingBox(1920, 1080, false).height == 0);
  }
}
