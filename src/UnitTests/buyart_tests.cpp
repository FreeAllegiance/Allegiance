// Backgrounds for the pictures in Investments. The type and equipment numbers come from igc.h.
#include "buyart.h"
#include "doctest/doctest.h"

static void CheckArt(BuyArt art, int kind)
{
  CAPTURE(kind);
  CHECK(art.kind == kind);
  CHECK(art.inset == 4);
  CHECK(art.step == 1);
}

TEST_SUITE("Investments pictures")
{
  TEST_CASE("weapons and magazines have their own backgrounds by default")
  {
    CheckArt(GetBuyArt(30, 1, false), 1);
    CheckArt(GetBuyArt(30, 2, false), 2);
  }

  TEST_CASE("shields, cloaks and afterburners")
  {
    CheckArt(GetBuyArt(30, 4, false), 3);
    CheckArt(GetBuyArt(30, 5, false), 4);
    CheckArt(GetBuyArt(30, 7, false), 5);
  }

  TEST_CASE("dispensers and chaff launchers share a background, packs and unknown parts use the fallback")
  {
    CheckArt(GetBuyArt(30, 3, false), 6);
    CheckArt(GetBuyArt(30, 0, false), 6);
    CheckArt(GetBuyArt(30, 6, false), 10);
    CheckArt(GetBuyArt(30, -1, false), 10);
  }

  TEST_CASE("hulls and drones use the background for their size")
  {
    CheckArt(GetBuyArt(29, -1, false), 7);
    CheckArt(GetBuyArt(29, -1, true), 8);
    CheckArt(GetBuyArt(33, -1, false), 7);
    CheckArt(GetBuyArt(33, -1, true), 8);
  }

  TEST_CASE("stations and developments ignore the weapon and size")
  {
    CheckArt(GetBuyArt(31, 1, true), 9);
    CheckArt(GetBuyArt(32, 1, true), 10);
  }

  TEST_CASE("an unknown type uses the fallback with the same inset and step")
  {
    CheckArt(GetBuyArt(99, 1, false, true), 10);
  }

  TEST_CASE("turning backgrounds off clears the kind, inset and step")
  {
    for (int type = 29; type <= 33; ++type)
    {
      CAPTURE(type);
      const BuyArt art = GetBuyArt(type, 1, true, false);
      CHECK(art.kind == 0);
      CHECK(art.inset == 0);
      CHECK(art.step == 0);
    }
  }
}
