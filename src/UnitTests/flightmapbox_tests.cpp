// The sector map and the room between its strips (17).
#include "flightmapbox.h"
#include "doctest/doctest.h"

TEST_SUITE("Sector map box")
{
  TEST_CASE("the sector map box starts on")
  {
    CHECK(c_bFlightMapBox);
  }

  TEST_CASE("the map starts at the lower left at 1920 by 1080")
  {
    const FlightBox box = GetSectorBox(1920, 1080);
    CHECK(box.x == 14);
    CHECK(box.y == 830);
    CHECK(box.width == 300);
    CHECK(box.height == 236);
  }

  TEST_CASE("the map and its gaps halve at 960 by 540")
  {
    const FlightBox box = GetSectorBox(960, 540);
    CHECK(box.x == 7);
    CHECK(box.y == 415);
    CHECK(box.width == 150);
    CHECK(box.height == 118);
  }

  TEST_CASE("a wider cockpit keeps the map in place at 2560 by 1080")
  {
    const FlightBox box = GetSectorBox(2560, 1080);
    CHECK(box.x == 14);
    CHECK(box.y == 830);
  }

  TEST_CASE("both strips take room from the map")
  {
    CHECK(GetMapRoom(236, 40, 56, 80) == 140);
  }

  TEST_CASE("the map keeps its minimum and gains room when the lower strip goes")
  {
    CHECK(GetMapRoom(140, 40, 56, 80) == 80);
    CHECK(GetMapRoom(140, 40, 0, 80) == 100);
  }

  TEST_CASE("the map box is empty when off")
  {
    const FlightBox box = GetSectorBox(1920, 1080, false);
    CHECK(box.x == 0);
    CHECK(box.y == 0);
    CHECK(box.width == 0);
    CHECK(box.height == 0);
  }
}
