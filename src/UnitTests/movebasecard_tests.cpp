#include "movebasecard.h"
#include "doctest/doctest.h"

TEST_SUITE("The move window")
{
  TEST_CASE("by default another base with no note shows its shield and armor")
  {
    CHECK(c_bMoveWindow);
    CHECK(MoveBaseLine(false, "", 1.0f, 0.8f) == "Shield 100%, armor 80%");
  }

  TEST_CASE("whole percentages round half up")
  {
    CHECK(MoveBaseLine(false, "", 0.6f, 1.0f) == "Shield 60%, armor 100%");
    CHECK(MoveBaseLine(false, "", 0.125f, 0.0f) == "Shield 13%, armor 0%");
  }

  TEST_CASE("percentages stay between 0 and 100")
  {
    CHECK(MoveBaseLine(false, "", -1.0f, 2.0f) == "Shield 0%, armor 100%");
    CHECK(MoveBaseLine(false, "", 2.0f, -1.0f) == "Shield 100%, armor 0%");
  }

  TEST_CASE("our base says we're here even with a note")
  {
    CHECK(MoveBaseLine(true, "", 1.0f, 0.0f) == "You're here");
    CHECK(MoveBaseLine(true, "(can't keep your ship)", 1.0f, 0.0f) == "You're here");
    CHECK(MoveBaseLine(true, "(no ship for you)", 1.0f, 0.0f) == "You're here");
  }

  TEST_CASE("another base with a ship note shows only the note")
  {
    CHECK(MoveBaseLine(false, "(can't keep your ship)", 1.0f, 0.8f) == "(can't keep your ship)");
    CHECK(MoveBaseLine(false, "(no ship for you)", 0.6f, 1.0f) == "(no ship for you)");
  }

  TEST_CASE("where we are names the base and sector")
  {
    CHECK(MoveLocation("Garrison", "Xuping") == "You're in Garrison, Xuping");
  }

  TEST_CASE("no location if either name is missing")
  {
    CHECK(MoveLocation("", "Xuping").empty());
    CHECK(MoveLocation("Garrison", "").empty());
    CHECK(MoveLocation("", "").empty());
  }

  TEST_CASE("with the window off both lines are empty even at our base")
  {
    CHECK(MoveBaseLine(true, "", 1.0f, 0.0f, false).empty());
    CHECK(MoveBaseLine(false, "(no ship for you)", 0.6f, 1.0f, false).empty());
    CHECK(MoveBaseLine(false, "", 1.0f, 0.8f, false).empty());
    CHECK(MoveLocation("Garrison", "Xuping", false).empty());
  }
}
