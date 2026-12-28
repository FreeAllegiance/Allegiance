#include "ringpick.h"
#include "doctest/doctest.h"

TEST_SUITE("Rings on the Teleport map")
{
  TEST_CASE("rings are on by default and the first click selects the base")
  {
    CHECK(c_bTeleportRings);
    CHECK(GetRingUse(true, true, 7, -1, false) == RingUse::Select);
  }

  TEST_CASE("another single click keeps the base selected")
  {
    CHECK(GetRingUse(true, true, 7, 7, false) == RingUse::Select);
  }

  TEST_CASE("a double click moves us to the selected base")
  {
    CHECK(GetRingUse(true, true, 7, 7, true) == RingUse::Go);
  }

  TEST_CASE("the second click only selects the base if another base or none was selected")
  {
    CHECK(GetRingUse(true, true, 7, 8, true) == RingUse::Select);
    CHECK(GetRingUse(true, true, 7, -1, true) == RingUse::Select);
  }

  TEST_CASE("a double click can move us to base zero")
  {
    CHECK(GetRingUse(true, true, 0, 0, true) == RingUse::Go);
  }

  TEST_CASE("without a base either click clears the selection")
  {
    CHECK(GetRingUse(true, true, -1, 7, false) == RingUse::Clear);
    CHECK(GetRingUse(true, true, -1, 7, true) == RingUse::Clear);
    CHECK(GetRingUse(true, true, -1, -1, true) == RingUse::Clear);
  }

  TEST_CASE("when Teleport isn't ready even a double click clears the selection")
  {
    CHECK(GetRingUse(true, false, 7, 7, true) == RingUse::Clear);
  }

  TEST_CASE("without the Teleport list or with rings off the map keeps its usual clicks")
  {
    CHECK(GetRingUse(false, true, 7, 7, true) == RingUse::Ordinary);
    CHECK(GetRingUse(true, true, 7, 7, true, false) == RingUse::Ordinary);
  }

  TEST_CASE("the button names the sector")
  {
    CHECK(RingButton("Wasp", "Teleport to Outpost") == "Move to Wasp");
  }

  TEST_CASE("with rings off or no sector name the button keeps its words")
  {
    CHECK(RingButton("Wasp", "Teleport to Outpost", false) == "Teleport to Outpost");
    CHECK(RingButton("", "Teleport to Outpost") == "Teleport to Outpost");
  }
}
