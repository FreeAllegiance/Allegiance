#include "flightchatbox.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight chat box")
{
  TEST_CASE("the chat box starts on")
  {
    CHECK(c_bFlightChatBox);
  }

  TEST_CASE("chat fits the 1920 by 1080 cockpit")
  {
    const FlightBox box = GetChatBox(1920, 1080);
    CHECK(box.x == 680);
    CHECK(box.y == 79);
    CHECK(box.width == 560);
    CHECK(box.height == 72);
  }

  TEST_CASE("chat fits the 960 by 540 cockpit")
  {
    const FlightBox box = GetChatBox(960, 540);
    CHECK(box.x == 340);
    CHECK(box.y == 40);
    CHECK(box.width == 280);
    CHECK(box.height == 36);
  }

  TEST_CASE("chat stays centered at 2560 by 1080")
  {
    const FlightBox box = GetChatBox(2560, 1080);
    CHECK(box.x == 1000);
    CHECK(box.y == 79);
  }

  TEST_CASE("chat starts with three lines or seven with the box off")
  {
    CHECK(GetFirstChatLines() == 3);
    CHECK(GetFirstChatLines(false) == 7);
    const FlightBox box = GetChatBox(1920, 1080, false);
    CHECK(box.x == 0);
    CHECK(box.y == 0);
    CHECK(box.width == 0);
    CHECK(box.height == 0);
  }

  TEST_CASE("chat moves down only when the status bar needs more room")
  {
    CHECK(GetChatStart(79, 60, 4, 0) == 79);
    CHECK(GetChatStart(79, 75, 4, 0) == 79);
    CHECK(GetChatStart(79, 104, 4, 0) == 108);
  }

  TEST_CASE("chat leaves room for handles below the status bar")
  {
    CHECK(GetChatStart(79, 75, 4, 22) == 101);
    CHECK(GetChatStart(79, 60, 4, 22) == 101);
  }

  TEST_CASE("without a status bar chat ignores the handles")
  {
    CHECK(GetChatStart(79, 0, 4, 22) == 79);
  }
}
