// The target and messages at the bottom center (17).
#include "flighttarget.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight target and messages")
{
  TEST_CASE("the target and messages start on")
  {
    CHECK(c_bFlightTarget);
  }

  TEST_CASE("the target starts at the bottom center")
  {
    const FlightBox target = GetTargetBox(1920, 1080);
    CHECK(target.x == 750);
    CHECK(target.y == 962);
    CHECK(target.width == 420);
    CHECK(target.height == 104);
  }

  TEST_CASE("the messages start above the target")
  {
    const FlightBox tips = GetTipsBox(1920, 1080);
    CHECK(tips.x == 700);
    CHECK(tips.y == 880);
    CHECK(tips.width == 520);
    CHECK(tips.height == 76);
  }

  TEST_CASE("both boxes fit a cockpit half the size")
  {
    const FlightBox target = GetTargetBox(960, 540);
    const FlightBox tips = GetTipsBox(960, 540);
    CHECK(target.x == 375);
    CHECK(target.y == 481);
    CHECK(target.width == 210);
    CHECK(target.height == 52);
    CHECK(tips.x == 350);
    CHECK(tips.y == 440);
    CHECK(tips.width == 260);
    CHECK(tips.height == 38);
  }

  TEST_CASE("messages keep the gap as the target moves up")
  {
    CHECK(GetTipsBottom(1080, 962, 6, true) == 124);
    CHECK(GetTipsBottom(1080, 942, 6, true) == 144);
    CHECK(GetTipsBottom(1080, 1100, 6, true) == 0);
  }

  TEST_CASE("messages need no gap without a target below")
  {
    CHECK(GetTipsBottom(1080, 962, 6, false) == 0);
  }

  TEST_CASE("off gives two empty boxes")
  {
    const FlightBox boxes[] = { GetTargetBox(1920, 1080, false), GetTipsBox(1920, 1080, false) };
    for (const FlightBox box : boxes) {
      CHECK(box.x == 0);
      CHECK(box.y == 0);
      CHECK(box.width == 0);
      CHECK(box.height == 0);
    }
  }

  TEST_CASE("only a converted part with five numbers takes its height from size")
  {
    CHECK(GetKeptHeight(1.25f, 1, true, true) == 1.25f);
    CHECK(GetKeptHeight(1.25f, 1, false, true) == 1);
    CHECK(GetKeptHeight(1.25f, 1, true, false) == 1);
    CHECK(GetKeptHeight(1.25f, 1, false, false) == 1);
    CHECK(GetKeptHeight(1.25f, 0.75f, false, true) == 0.75f);
  }
}
