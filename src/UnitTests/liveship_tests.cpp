#include "flightlists.h"
#include "doctest/doctest.h"

TEST_SUITE("Live ship")
{
  TEST_CASE("the live ship window takes 274 pixels at 1920 by 1080")
  {
    CHECK(GetLiveShipTaken(1486, 806, 1906, 1066, 1920, 1080) == 274);
  }

  TEST_CASE("the fitted window takes the room below its top")
  {
    const int rooms[][2] = {{2560, 1440}, {1366, 768}, {1024, 768}, {3440, 1440}};
    for (const auto& room : rooms)
    {
      const int roomX = room[0];
      const int roomY = room[1];
      CAPTURE(roomX);
      CAPTURE(roomY);
      const FlightBox box = FitFlightBox({1486, 806, 420, 260}, roomX, roomY);
      CHECK(GetLiveShipTaken(float(box.x), float(box.y),
                             float(box.x + box.width), float(box.y + box.height),
                             roomX, roomY) == roomY - box.y);
    }
  }

  TEST_CASE("moving the window a few pixels still leaves room for it")
  {
    CHECK(GetLiveShipTaken(1482, 806, 1902, 1066, 1920, 1080) == 274);
    CHECK(GetLiveShipTaken(1490, 806, 1910, 1066, 1920, 1080) == 274);
    CHECK(GetLiveShipTaken(1486, 802, 1906, 1062, 1920, 1080) == 278);
    CHECK(GetLiveShipTaken(1486, 810, 1906, 1070, 1920, 1080) == 270);
  }

  TEST_CASE("resizing at the same lower right corner moves the top")
  {
    CHECK(GetLiveShipTaken(1478, 798, 1906, 1066, 1920, 1080) == 282);
    CHECK(GetLiveShipTaken(1494, 814, 1906, 1066, 1920, 1080) == 266);
  }

  TEST_CASE("an empty window inside weapons takes no room")
  {
    CHECK(GetLiveShipTaken(1700, 850, 1700, 950, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1700, 850, 1699, 950, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1700, 850, 1800, 850, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1700, 850, 1800, 849, 1920, 1080) == 0);
  }

  TEST_CASE("a window left of or above weapons takes no room even at the edge")
  {
    const FlightBox weapons = GetWeaponsBox(1920, 1080);
    CHECK(GetLiveShipTaken(1200, 806, float(weapons.x) - 1, 1066, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1200, 806, float(weapons.x), 1066, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1486, 556, 1906, float(weapons.y) - 1, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1486, 556, 1906, float(weapons.y), 1920, 1080) == 0);
  }

  TEST_CASE("a top at or above 40 percent takes no room even over weapons")
  {
    CHECK(GetLiveShipTaken(1486, 432, 1906, 1066, 1920, 1080) == 0);
    CHECK(GetLiveShipTaken(1486, 431, 1906, 1066, 1920, 1080) == 0);
  }

  TEST_CASE("the window takes no room when flight lists are off")
  {
    CHECK(GetLiveShipTaken(1486, 806, 1906, 1066, 1920, 1080, false) == 0);
  }
}
