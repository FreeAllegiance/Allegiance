// Gun range in the weapons list and when to show the arrow (item 11).
#include "weaponrange.h"
#include "doctest/doctest.h"

TEST_SUITE("Weapon range")
{
  TEST_CASE("standing still, both ranges are speed times lifespan")
  {
    ShotFacts shot = { 600.0f, 1.0f };
    CHECK(GetRangeStanding(shot) == 600.0f);
    CHECK(GetRangeNow(shot) == 600.0f);

    shot.lifespan = 2.0f;
    CHECK(GetRangeStanding(shot) == 1200.0f);
    CHECK(GetRangeNow(shot) == 1200.0f);
  }

  TEST_CASE("flying forward adds to the range now and leaves the standing range alone")
  {
    ShotFacts shot = { 600.0f, 1.0f, 100.0f };
    CHECK(GetRangeNow(shot) == 700.0f);
    CHECK(GetRangeStanding(shot) == 600.0f);

    shot.lifespan = 2.0f;
    CHECK(GetRangeNow(shot) == 1400.0f);
  }

  TEST_CASE("flying backward shortens the range now")
  {
    const ShotFacts shot = { 600.0f, 1.0f, -100.0f };
    CHECK(GetRangeNow(shot) == 500.0f);
  }

  TEST_CASE("a shot that ignores the ship goes as far at every speed")
  {
    ShotFacts shot = { 600.0f, 1.0f, 100.0f, true };
    CHECK(GetRangeNow(shot) == 600.0f);
    shot.shipForward = 0.0f;
    CHECK(GetRangeNow(shot) == 600.0f);
    shot.shipForward = -700.0f;
    CHECK(GetRangeNow(shot) == 600.0f);
  }

  TEST_CASE("with speed counting off the range now is the standing range")
  {
    const ShotFacts shot = { 600.0f, 1.0f, 100.0f };
    CHECK(GetRangeNow(shot, false) == 600.0f);
  }

  TEST_CASE("flying backward faster than the shot leaves zero range")
  {
    const ShotFacts shot = { 600.0f, 1.0f, -700.0f };
    CHECK(GetRangeNow(shot) == 0.0f);
  }

  TEST_CASE("the arrow shows from one metre more on")
  {
    CHECK(IsRangeLonger(601.0f, 600.0f));
    CHECK(IsRangeLonger(700.0f, 600.0f));
    CHECK_FALSE(IsRangeLonger(600.99f, 600.0f));
    CHECK_FALSE(IsRangeLonger(600.0f, 600.0f));
    CHECK_FALSE(IsRangeLonger(500.0f, 600.0f));
  }

  TEST_CASE("a lifespan of zero gives two zero ranges and no arrow")
  {
    const ShotFacts shot = { 600.0f, 0.0f, 100.0f };
    CHECK(GetRangeStanding(shot) == 0.0f);
    CHECK(GetRangeNow(shot) == 0.0f);
    CHECK_FALSE(IsRangeLonger(GetRangeNow(shot), GetRangeStanding(shot)));
  }
}
