#include "viewbuttons.h"
#include "doctest/doctest.h"

#include <string>

static void CheckButtonName(int slot, const char* expected)
{
  CAPTURE(slot);
  const char* name = ViewButtonName(slot);
  CHECK(name != nullptr);
  if (name)
    CHECK(std::string(name) == expected);
}

TEST_SUITE("View buttons")
{
  TEST_CASE("the buttons pick the saved views in screen order")
  {
    CHECK(ViewAtButton(0) == 0);
    CHECK(ViewAtButton(1) == 3);
    CHECK(ViewAtButton(2) == 2);
    CHECK(ViewAtButton(3) == 1);
  }

  TEST_CASE("the four names read from left to right")
  {
    CheckButtonName(0, "Map");
    CheckButtonName(1, "Half");
    CheckButtonName(2, "Ship");
    CheckButtonName(3, "Map only");
  }

  TEST_CASE("outside the row there is no view or name, and buttons pick nothing when off")
  {
    for (int slot : { -1, 4 })
    {
      CHECK(ViewAtButton(slot) == -1);
      CheckButtonName(slot, "");
    }
    for (int slot = 0; slot < 4; ++slot)
      CHECK(ViewAtButton(slot, false) == -1);
  }

  TEST_CASE("the row stays in the middle at the top")
  {
    const FlightBox large = ViewButtonRow(1920, 1080);
    CHECK(large.x == 732);
    CHECK(large.y == 7);
    CHECK(large.width == 456);
    CHECK(large.height == 34);

    const FlightBox small = ViewButtonRow(1280, 720);
    CHECK(small.x == 488);
    CHECK(small.y == 5);
    CHECK(small.width == 304);
    CHECK(small.height == 23);
  }

  TEST_CASE("the row takes no space at zero width or with the buttons off")
  {
    const FlightBox empty = ViewButtonRow(0, 1080);
    CHECK(empty.width == 0);
    CHECK(empty.height == 0);
    const FlightBox off = ViewButtonRow(1920, 1080, false);
    CHECK(off.width == 0);
    CHECK(off.height == 0);
  }

  TEST_CASE("the modern screen offers enabled views even at home")
  {
    for (bool ownDebug : { false, true })
      for (bool enabled : { false, true })
        for (bool away : { false, true })
        {
          CAPTURE(ownDebug); CAPTURE(enabled); CAPTURE(away);
          CHECK(OfferViews(true, ownDebug, enabled, away) == (ownDebug || enabled));
          CHECK_FALSE(OfferViews(false, ownDebug, enabled, away));
        }
  }

  TEST_CASE("with the buttons off the old rule still holds")
  {
    for (bool modern : { false, true })
      for (bool ownDebug : { false, true })
        for (bool enabled : { false, true })
          for (bool away : { false, true })
          {
            CAPTURE(modern); CAPTURE(ownDebug); CAPTURE(enabled); CAPTURE(away);
            const bool expected = modern && (ownDebug || (enabled && away));
            CHECK(OfferViews(modern, ownDebug, enabled, away, false) == expected);
          }
  }
}
