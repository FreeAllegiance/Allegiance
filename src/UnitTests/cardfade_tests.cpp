#include "cardfade.h"
#include "doctest/doctest.h"

TEST_SUITE("Card fade")
{
  TEST_CASE("the corners and the 40 pixels on the left and right count")
  {
    CHECK(NearHudPart(100, 100, 100, 100, 200, 100, 1));
    CHECK(NearHudPart(300, 200, 100, 100, 200, 100, 1));
    CHECK(NearHudPart(60, 150, 100, 100, 200, 100, 1));
    CHECK(NearHudPart(340, 150, 100, 100, 200, 100, 1));
    CHECK_FALSE(NearHudPart(59, 150, 100, 100, 200, 100, 1));
    CHECK_FALSE(NearHudPart(341, 150, 100, 100, 200, 100, 1));
  }

  TEST_CASE("the 40 pixels above and below count")
  {
    CHECK(NearHudPart(120, 60, 100, 100, 200, 100, 1));
    CHECK(NearHudPart(120, 240, 100, 100, 200, 100, 1));
    CHECK_FALSE(NearHudPart(120, 59, 100, 100, 200, 100, 1));
    CHECK_FALSE(NearHudPart(120, 241, 100, 100, 200, 100, 1));
  }

  TEST_CASE("at scale 2 the padding reaches 80 pixels on every side")
  {
    CHECK(NearHudPart(20, 20, 100, 100, 200, 100, 2));
    CHECK(NearHudPart(380, 280, 100, 100, 200, 100, 2));
    CHECK_FALSE(NearHudPart(19, 150, 100, 100, 200, 100, 2));
    CHECK_FALSE(NearHudPart(381, 150, 100, 100, 200, 100, 2));
    CHECK_FALSE(NearHudPart(120, 19, 100, 100, 200, 100, 2));
    CHECK_FALSE(NearHudPart(120, 281, 100, 100, 200, 100, 2));
  }

  TEST_CASE("a part with no width or height never counts")
  {
    CHECK_FALSE(NearHudPart(100, 150, 100, 100, 0, 100, 2));
    CHECK_FALSE(NearHudPart(120, 100, 100, 100, 200, 0, 2));
  }

  TEST_CASE("without a pointer the handles stay hidden even when held")
  {
    CHECK(HudHandleAlpha(false, false, false, true, 0) == 0);
    CHECK(HudHandleAlpha(false, false, true, true, 500) == 0);
    CHECK(HudHandleAlpha(false, true, true, false, 0) == 0);
  }

  TEST_CASE("the handles stay visible while the pointer is near or holds them")
  {
    CHECK(HudHandleAlpha(true, true, false, true, 500) == 1);
    CHECK(HudHandleAlpha(true, false, true, true, 500) == 1);
  }

  TEST_CASE("the handles stay visible with fading off or disabled")
  {
    CHECK(HudHandleAlpha(true, false, false, false, 1000) == 1);
    CHECK(HudHandleAlpha(true, false, false, true, 1000, false) == 1);
  }

  TEST_CASE("the handles fade over 200 ms after the pointer leaves")
  {
    CHECK(c_bCardFade);
    CHECK(HudHandleAlpha(true, false, false, true, -1) == 1);
    CHECK(HudHandleAlpha(true, false, false, true, 0) == 1);
    CHECK(HudHandleAlpha(true, false, false, true, 100) == doctest::Approx(0.5f));
    CHECK(HudHandleAlpha(true, false, false, true, 200) == 0);
    CHECK(HudHandleAlpha(true, false, false, true, 201) == 0);
  }
}
