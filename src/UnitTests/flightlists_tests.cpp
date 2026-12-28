#include "flightlists.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight lists")
{
  TEST_CASE("flight lists start on")
  {
    CHECK(c_bFlightLists);
  }

  TEST_CASE("weapons fit at the lower right at 1920 by 1080")
  {
    const FlightBox weapons = GetWeaponsBox(1920, 1080);
    CHECK(weapons.x == 1616);
    CHECK(weapons.y == 816);
    CHECK(weapons.width == 290);
    CHECK(weapons.height == 158);
  }

  TEST_CASE("cargo sits 8 pixels below weapons at 1920 by 1080")
  {
    const FlightBox weapons = GetWeaponsBox(1920, 1080);
    const FlightBox cargo = GetCargoBox(1920, 1080);
    CHECK(cargo.x == 1616);
    CHECK(cargo.y == 982);
    CHECK(cargo.width == 290);
    CHECK(cargo.height == 84);
    CHECK(cargo.y - (weapons.y + weapons.height) == 8);
  }

  TEST_CASE("both lists fit at 960 by 540")
  {
    const FlightBox weapons = GetWeaponsBox(960, 540);
    const FlightBox cargo = GetCargoBox(960, 540);
    CHECK(weapons.x == 808);
    CHECK(weapons.y == 408);
    CHECK(cargo.x == 808);
    CHECK(cargo.y == 491);
  }

  TEST_CASE("weapons grow to fit seven rows")
  {
    CHECK(GetListHeight(5, 38, 24, 158) == 158);
    CHECK(GetListHeight(7, 38, 24, 158) == 206);
  }

  TEST_CASE("cargo keeps the wanted height when the rows fit")
  {
    CHECK(GetListHeight(2, 36, 24, 84) == 84);
    CHECK(GetListHeight(1, 36, 24, 120) == 120);
  }

  TEST_CASE("zero or negative rows leave room for the heading")
  {
    CHECK(GetListHeight(0, 36, 24, 0) == 36);
    CHECK(GetListHeight(-1, 36, 24, 0) == 36);
  }

  TEST_CASE("both boxes are empty when flight lists are off")
  {
    const FlightBox weapons = GetWeaponsBox(1920, 1080, false);
    const FlightBox cargo = GetCargoBox(1920, 1080, false);
    CHECK(weapons.x == 0);
    CHECK(weapons.y == 0);
    CHECK(weapons.width == 0);
    CHECK(weapons.height == 0);
    CHECK(cargo.x == 0);
    CHECK(cargo.y == 0);
    CHECK(cargo.width == 0);
    CHECK(cargo.height == 0);
  }
}
