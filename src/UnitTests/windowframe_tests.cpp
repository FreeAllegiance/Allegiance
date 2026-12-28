// The places and sizes of windows (S1). The client and its scripts draw the frame.
#include "hudplaces.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("Window frame")
{
  TEST_CASE("the gear beside the pin is off")
  {
    CHECK_FALSE(c_bHudGear);
  }

  TEST_CASE("the parts of today keep the same places and the same text")
  {
    struct Part {
      const char* name;
      const char* text;
      float x, y, size;
      bool pinned;
    };
    const Part parts[] = {
      { "chat",        "1 0 100000 1250 0",     0, 1, 1.25f, false },
      { "map",         "1 100000 0 2500 1",     1, 0, 2.5f, true },
      { "weapons",     "1 50000 25000 600 0",   0.5f, 0.25f, 0.6f, false },
      { "cargo",       "1 75000 50000 1000 1",  0.75f, 0.5f, 1, true },
      { "target",      "1 12345 67890 1125 1",  0.12345f, 0.67890f, 1.125f, true },
      { "news",        "1 0 0 1000 0",          0, 0, 1, false },
      { "tips",        "1 100000 100000 750 1", 1, 1, 0.75f, true },
      { "hangar chat", "1 25000 75000 1500 0",  0.25f, 0.75f, 1.5f, false }
    };
    for (const Part& part : parts) {
      CAPTURE(part.name);
      const HudPlace place = ReadHudPlaceText(part.text);
      CHECK(place.bMoved);
      CHECK(place.x == part.x);
      CHECK(place.y == part.y);
      CHECK(place.size == part.size);
      CHECK(place.bPinned == part.pinned);
      CHECK(place.high == 1);
      CHECK(GetHudPlaceText(place) == part.text);
    }
  }

  TEST_CASE("a window starts at its own height and a change of height alone counts")
  {
    HudPlace place;
    CHECK(place.high == 1);
    CHECK(GetHudPlaceText(place) == "");
    CHECK(ReadHudPlaceText("").high == 1);
    place.bPinned = false;
    CHECK(GetHudPlaceText(place) == "0 0 0 1000 0");
    place.bMoved = true;
    HudPlace taller = place;
    taller.high = 1.25f;
    CHECK_FALSE(taller == place);
    CHECK(taller == taller);
  }

  TEST_CASE("the corner can make a window wider and shorter in the same drag")
  {
    HudPlace place;
    place.bMoved = true;
    place.x = GetHudShare(200, 1000, 200);
    place.y = GetHudShare(300, 700, 100);
    place.size = GetHudWidth(1, 200, 100, 800);
    place.high = GetHudHeight(1, 100, -25, 400);
    CHECK(place.size == 1.5f);
    CHECK(place.high == 0.75f);
    CHECK(GetHudPlaceText(place) == "1 25000 50000 1500 1 750");
    CHECK(GetHudHeight(0.75f, 75, 25, 400) == doctest::Approx(1));
    CHECK(GetHudHeight(1.5f, 150, 0, 400) == 1.5f);
  }

  TEST_CASE("height stops at its limits and at the bottom of the room")
  {
    CHECK(GetHudHeight(1, 100, -40, 500) == doctest::Approx(c_hudSizeMin));
    CHECK(GetHudHeight(1, 100, -41, 500) == doctest::Approx(c_hudSizeMin));
    CHECK(GetHudHeight(1, 100, 150, 500) == doctest::Approx(c_hudSizeMax));
    CHECK(GetHudHeight(1, 100, 151, 500) == doctest::Approx(c_hudSizeMax));
    CHECK(GetHudHeight(1.5f, 150, 30, 180) == doctest::Approx(1.8));
    CHECK(GetHudHeight(1.5f, 150, 31, 180) == doctest::Approx(1.8));
    CHECK(GetHudHeight(1.5f, 150, 0, 120) == doctest::Approx(1.2));
    CHECK(GetHudHeight(1.5f, 0, 30, 200) == 1.5f);
    CHECK(GetHudHeight(1.5f, -1, 30, 200) == 1.5f);
  }

  TEST_CASE("only a different height adds a sixth number, in thousandths")
  {
    HudPlace place = ReadHudPlaceText("1 50000 0 1250 0 1000");
    CHECK(place.high == 1);
    CHECK(GetHudPlaceText(place) == "1 50000 0 1250 0");
    place.high = 1.2346f;
    CHECK(GetHudPlaceText(place) == "1 50000 0 1250 0 1235");
    const HudPlace read = ReadHudPlaceText("1 50000 0 1250 0 1235");
    CHECK(read.high == doctest::Approx(1.235));
    CHECK(read.size == 1.25f);
    CHECK_FALSE(read.bPinned);
    CHECK(GetHudPlaceText(read) == "1 50000 0 1250 0 1235");
  }

  TEST_CASE("a height changed by hand stays within the limits")
  {
    for (const char* text : { "1 0 0 1000 1 599", "1 0 0 1000 1 600", "1 0 0 1000 1 -1" })
      CHECK(ReadHudPlaceText(text).high == c_hudSizeMin);
    for (const char* text : { "1 0 0 1000 1 2500", "1 0 0 1000 1 2501" })
      CHECK(ReadHudPlaceText(text).high == c_hudSizeMax);
    CHECK(GetHudPlaceText(ReadHudPlaceText("1 -1 100001 599 0 2501")) == "1 0 100000 600 0 2500");
    for (const char* text : { "", "1 0 0 1250", "1 x 0 1250 1", "1 0 0 1250 1 x", "1 0 0 1250 1 750x" })
      CHECK(ReadHudPlaceText(text) == HudPlace());
  }

  TEST_CASE("a new window can lie on top and keep its place in the order")
  {
    const std::vector<std::string> parts = { "chat", "map", "notes" };
    CHECK(GetHudOrderText(ReadHudOrder("map chat", parts)) == "notes map chat");
    const std::string text = GetHudOrderText(ReadHudOrder("notes map chat notes", parts));
    CHECK(text == "map chat notes");
    CHECK(GetHudOrderText(ReadHudOrder(text, parts)) == text);
  }
}
