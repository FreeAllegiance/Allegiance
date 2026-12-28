#include "baselook.h"
#include "doctest/doctest.h"

TEST_SUITE("One click on the map from base")
{
  TEST_CASE("looking starts on and the first click looks at another sector, with or without a base there")
  {
    CHECK(c_bBaseLooks);
    CHECK(GetBaseMapUse(true, false, false) == BaseMapUse::Look);
  }

  TEST_CASE("the first click on our own sector shows home")
  {
    CHECK(GetBaseMapUse(true, false, true) == BaseMapUse::Home);
  }

  TEST_CASE("while locked in base we ignore clicks both away and at home")
  {
    CHECK(GetBaseMapUse(true, true, false) == BaseMapUse::Ignore);
    CHECK(GetBaseMapUse(true, true, true) == BaseMapUse::Ignore);
  }

  TEST_CASE("in space or with looking off the old rules apply")
  {
    for (bool locked : {false, true})
      for (bool home : {false, true})
      {
        CAPTURE(locked);
        CAPTURE(home);
        CHECK(GetBaseMapUse(false, locked, home) == BaseMapUse::Old);
        CHECK(GetBaseMapUse(false, locked, home, false) == BaseMapUse::Old);
        CHECK(GetBaseMapUse(true, locked, home, false) == BaseMapUse::Old);
      }
  }
}

TEST_SUITE("The hint on the map in base")
{
  TEST_CASE("before looking at a sector and back at home it says how to look and how to move")
  {
    CHECK(BaseLookHint(false, "", "Xuping") == "Click a sector to look. F8 to move.");
    CHECK(BaseLookHint(false, "Xuping", "Xuping") == "Click a sector to look. F8 to move.");
  }

  TEST_CASE("looking away it names both the sector we see and where we are still docked")
  {
    CHECK(BaseLookHint(false, "Wasp", "Xuping") == "Looking at Wasp. Still in Xuping.");
  }

  TEST_CASE("while locked or with looking off the hint is empty")
  {
    for (const char* looking : {"", "Xuping", "Wasp"})
    {
      CAPTURE(looking);
      CHECK(BaseLookHint(true, looking, "Xuping").empty());
      CHECK(BaseLookHint(false, looking, "Xuping", false).empty());
      CHECK(BaseLookHint(true, looking, "Xuping", false).empty());
    }
  }
}
