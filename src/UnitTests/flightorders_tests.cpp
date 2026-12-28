// The first place and size of the orders in the cockpit.
#include "flightorders.h"
#include "doctest/doctest.h"

static void CheckFlightBox(FlightBox box, int x, int y, int width, int height)
{
  CHECK(box.x == x);
  CHECK(box.y == y);
  CHECK(box.width == width);
  CHECK(box.height == height);
}

TEST_SUITE("Flight orders")
{
  TEST_CASE("orders start on")
  {
    CHECK(c_bFlightOrders);
  }

  TEST_CASE("orders start at the top left")
  {
    CheckFlightBox(GetOrderBox(1920, 1080), 14, 14, 300, 84);
  }

  TEST_CASE("half the room halves the gaps and the size")
  {
    CheckFlightBox(GetOrderBox(960, 540), 7, 7, 150, 42);
  }

  TEST_CASE("extra width leaves the orders in place")
  {
    CheckFlightBox(GetOrderBox(2560, 1080), 14, 14, 300, 84);
  }

  TEST_CASE("a box at the bottom center stays centered in a wider room")
  {
    CheckFlightBox(FitFlightBox({750, 962, 420, 104}, 2560, 1080), 1070, 962, 420, 104);
  }

  TEST_CASE("a box at the bottom right keeps both scaled gaps")
  {
    CheckFlightBox(FitFlightBox({1616, 982, 290, 84}, 1280, 1080), 1078, 1015, 193, 56);
  }

  TEST_CASE("half pixels round up for gaps and sizes")
  {
    CheckFlightBox(FitFlightBox({13, 15, 301, 85}, 960, 540), 7, 8, 151, 43);
  }

  TEST_CASE("a centered box rounds its place up on either axis")
  {
    CheckFlightBox(FitFlightBox({810, 498, 300, 84}, 1921, 1081), 811, 499, 300, 84);
  }

  TEST_CASE("a room without width or height gives an empty box")
  {
    CheckFlightBox(GetOrderBox(0, 1080), 0, 0, 0, 0);
    CheckFlightBox(GetOrderBox(1920, 0), 0, 0, 0, 0);
    CheckFlightBox(FitFlightBox({14, 14, 300, 84}, 0, 1080), 0, 0, 0, 0);
    CheckFlightBox(FitFlightBox({14, 14, 300, 84}, 1920, 0), 0, 0, 0, 0);
  }

  TEST_CASE("turning orders off gives an empty box")
  {
    CheckFlightBox(GetOrderBox(1920, 1080, false), 0, 0, 0, 0);
  }
}
