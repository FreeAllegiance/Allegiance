// Choosing a door beside Launch in the hangar (item 12).
#include "doorbuttons.h"
#include "doctest/doctest.h"

TEST_SUITE("Hangar door buttons")
{
  TEST_CASE("a base with two or more doors has a numbered button for each")
  {
    CHECK(GetDoorCount(-1, true) == 0);
    CHECK(GetDoorCount(0, true) == 0);
    CHECK(GetDoorCount(1, true) == 0);
    for (int slots = 2; slots <= 6; ++slots)
    {
      CAPTURE(slots);
      CHECK(GetDoorCount(slots, true) == slots);
    }
  }

  TEST_CASE("either switch can turn off the buttons")
  {
    CHECK(GetDoorCount(3, false, true) == 0);
    CHECK(GetDoorCount(3, true, false) == 0);
  }

  TEST_CASE("Next in turn lights when the chosen door is missing or nobody chose one")
  {
    CHECK(GetLitDoor(3, c_nextDoor) == 0);
    CHECK(GetLitDoor(3, -2) == 0);
    CHECK(GetLitDoor(3, 3) == 0);
    CHECK(GetLitDoor(0, 0) == 0);     // no row
  }

  TEST_CASE("the chosen slot lights its numbered button")
  {
    CHECK(GetLitDoor(6, 0) == 1);
    CHECK(GetLitDoor(6, 1) == 2);
    CHECK(GetLitDoor(6, 5) == 6);
  }

  TEST_CASE("button zero picks Next in turn and button one picks the first slot")
  {
    CHECK(GetDoorSlot(0) == c_nextDoor);
    for (int button = 1; button <= 6; ++button)
    {
      CAPTURE(button);
      CHECK(GetDoorSlot(button) == button - 1);
    }
    CHECK(GetDoorSlot(-1) == -1);
  }

  TEST_CASE("an idle player can pick only the buttons in the row")
  {
    for (int button = 0; button <= 3; ++button)
    {
      CAPTURE(button);
      CHECK(CanPickDoor(3, button, 17, 17, false));
    }
    CHECK_FALSE(CanPickDoor(3, -1, 17, 17, false));
    CHECK_FALSE(CanPickDoor(3, 4, 17, 17, false));
    CHECK_FALSE(CanPickDoor(0, 0, 17, 17, false));
    CHECK_FALSE(CanPickDoor(1, 0, 17, 17, false));
  }

  TEST_CASE("a player cannot pick while busy, after moving or without a base")
  {
    CHECK_FALSE(CanPickDoor(3, 2, 17, 17, true));
    CHECK_FALSE(CanPickDoor(3, 2, 17, 18, false));
    CHECK_FALSE(CanPickDoor(3, 2, -1, -1, false));
  }
}
