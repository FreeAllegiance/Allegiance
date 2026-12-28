// Investments in the cockpit (item 17).
#include "flightinvest.h"
#include "doctest/doctest.h"

TEST_SUITE("Investments in flight")
{
  TEST_CASE("Investments starts on")
  {
    CHECK(c_bFlightInvest);
  }

  TEST_CASE("the requested box starts below orders at 1920 by 1080")
  {
    const FlightBox box = GetInvestBox(1920, 1080);
    CHECK(box.x == 14);
    CHECK(box.y == 108);
    CHECK(box.width == 300);
    CHECK(box.height == 396);
  }

  TEST_CASE("the requested box scales down at 960 by 540")
  {
    const FlightBox box = GetInvestBox(960, 540);
    CHECK(box.x == 7);
    CHECK(box.y == 54);
    CHECK(box.width == 150);
    CHECK(box.height == 198);
  }

  TEST_CASE("the controls need at least 580 pixels of width")
  {
    CHECK(GetSideWidth(300, 580, 1906) == 580);
  }

  TEST_CASE("the requested height already fits the controls")
  {
    CHECK(GetSideHeight(396, 368, 972) == 396);
  }

  TEST_CASE("the room limits both the request and the minimum")
  {
    CHECK(GetSideWidth(720, 580, 640) == 640);
    CHECK(GetSideHeight(320, 368, 340) == 340);
  }

  TEST_CASE("no room leaves no width or height")
  {
    CHECK(GetSideWidth(580, 580, 0) == 0);
    CHECK(GetSideHeight(396, 368, 0) == 0);
    CHECK(GetSideWidth(580, 580, -1) == 0);
    CHECK(GetSideHeight(396, 368, -1) == 0);
  }

  TEST_CASE("the panel grows wide enough for the controls at 1920 by 1080")
  {
    const FlightBox box = GetInvestPanelBox(1920, 1080);
    CHECK(box.x == 14);
    CHECK(box.y == 108);
    CHECK(box.width == 580);
    CHECK(box.height == 396);
  }

  TEST_CASE("the panel fits the room left from its origin")
  {
    const FlightBox box = GetInvestPanelBox(480, 270);
    CHECK(box.x == 4);
    CHECK(box.y == 27);
    CHECK(box.width == 476);
    CHECK(box.height == 243);
  }

  TEST_CASE("turning Investments off clears both boxes")
  {
    const FlightBox request = GetInvestBox(1920, 1080, false);
    CHECK(request.x == 0);
    CHECK(request.y == 0);
    CHECK(request.width == 0);
    CHECK(request.height == 0);

    const FlightBox panel = GetInvestPanelBox(1920, 1080, false);
    CHECK(panel.x == 0);
    CHECK(panel.y == 0);
    CHECK(panel.width == 0);
    CHECK(panel.height == 0);
  }
}
