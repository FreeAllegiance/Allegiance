// When the live ship comes in front of the HUD and which presses it takes
#include "livefront.h"
#include "doctest/doctest.h"

TEST_SUITE("Live ship in front")
{
  const ViewArea picture = { 1489, 836, 1903, 1063 };

  TEST_CASE("looking at a sector raises the small live window when it is ready")
  {
    CHECK(RaiseLiveShip(true, 0, true, picture));
  }

  TEST_CASE("only view 0 raises the ship")
  {
    CHECK(RaiseLiveShip(true, 0, true, picture, true));
    for (int view = 1; view <= 4; ++view)
    {
      CAPTURE(view);
      CHECK_FALSE(RaiseLiveShip(true, view, true, picture));
    }
  }

  TEST_CASE("raising the ship needs a look, a ready picture and the switch on")
  {
    CHECK(RaiseLiveShip(true, 0, true, picture));
    CHECK_FALSE(RaiseLiveShip(false, 0, true, picture));
    CHECK_FALSE(RaiseLiveShip(true, 0, false, picture));
    CHECK_FALSE(RaiseLiveShip(true, 0, true, ViewArea{}));
    CHECK_FALSE(RaiseLiveShip(true, 0, true, picture, false));
  }

  TEST_CASE("the picture takes the first and last pixels but leaves the right and bottom edges out")
  {
    CHECK(LiveShipPress(picture, 1489, 836, true, true));
    CHECK(LiveShipPress(picture, 1902, 1062, true, true));
    CHECK_FALSE(LiveShipPress(picture, 1903, 900, true, true));
    CHECK_FALSE(LiveShipPress(picture, 1600, 1063, true, true));
  }

  TEST_CASE("presses on the title and just left of the picture pass through")
  {
    CHECK(LiveShipPress(picture, 1600, 836, true, true));
    CHECK_FALSE(LiveShipPress(picture, 1600, 816, true, true));
    CHECK(LiveShipPress(picture, 1489, 900, true, true));
    CHECK_FALSE(LiveShipPress(picture, 1488, 900, true, true));
  }

  TEST_CASE("a press inside needs the pointer, the ship in front and the switch on")
  {
    CHECK(LiveShipPress(picture, 1600, 900, true, true, true));
    CHECK_FALSE(LiveShipPress(picture, 1600, 900, true, false));
    CHECK_FALSE(LiveShipPress(picture, 1600, 900, false, true));
    CHECK_FALSE(LiveShipPress(picture, 1600, 900, true, true, false));
  }
}
