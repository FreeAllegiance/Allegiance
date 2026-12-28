#include "maparrows.h"
#include "doctest/doctest.h"

TEST_SUITE("Map arrows")
{
  TEST_CASE("on F3 without a middle mouse turn, arrows and other keys pass")
  {
    CHECK(CanUseMapInput(false, true, true));
    CHECK(CanUseMapInput(false, true, false));
  }

  TEST_CASE("on F3 the arrows work while the middle mouse button turns the map")
  {
    CHECK(c_bMapArrowsTogether);
    CHECK(CanUseMapInput(true, true, true));
  }

  TEST_CASE("on F3 a middle mouse turn still blocks other keys")
  {
    CHECK_FALSE(CanUseMapInput(true, true, false));
    CHECK_FALSE(CanUseMapInput(true, true, false, true));
  }

  TEST_CASE("outside F3 a middle mouse turn blocks arrows and other keys")
  {
    CHECK_FALSE(CanUseMapInput(true, false, true));
    CHECK_FALSE(CanUseMapInput(true, false, false));
  }

  TEST_CASE("with the switch off, a middle mouse turn blocks all keys")
  {
    CHECK_FALSE(CanUseMapInput(true, true, true, false));
    CHECK_FALSE(CanUseMapInput(true, true, false, false));
    CHECK_FALSE(CanUseMapInput(true, false, true, false));
    CHECK_FALSE(CanUseMapInput(true, false, false, false));
  }

  TEST_CASE("with the switch off and no middle mouse turn, all keys pass")
  {
    CHECK(CanUseMapInput(false, true, true, false));
    CHECK(CanUseMapInput(false, true, false, false));
    CHECK(CanUseMapInput(false, false, true, false));
    CHECK(CanUseMapInput(false, false, false, false));
  }

  TEST_CASE("outside F3 without a middle mouse turn, arrows and other keys pass")
  {
    CHECK(CanUseMapInput(false, false, true));
    CHECK(CanUseMapInput(false, false, false));
  }
}
