// The warning for a pilot who looks at another sector while their ship is seen or hit
#include "shipwarning.h"
#include "doctest/doctest.h"

static const double c_never = -1.0e6;

TEST_SUITE("Ship warning")
{
  TEST_CASE("nothing happens, so there is no warning")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, false, c_never);
    CHECK(watch.Get() == ShipWarning::None);
    CHECK_FALSE(watch.StartsSound());
  }

  TEST_CASE("seen: a yellow edge without a sound, and it stays for a moment")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, true, c_never);
    CHECK(watch.Get() == ShipWarning::Seen);
    CHECK_FALSE(watch.StartsSound());
    watch.Update(101, true, true, false, c_never);
    CHECK(watch.Get() == ShipWarning::Seen);
    watch.Update(101.6, true, true, false, c_never);
    CHECK(watch.Get() == ShipWarning::None);
  }

  TEST_CASE("the first hit warns in the same frame, with one sound for the whole fight")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, true, c_never);
    watch.Update(100.1, true, true, true, 100.1);
    CHECK(watch.Get() == ShipWarning::Hit);
    CHECK(watch.StartsSound());
    int cSounds = 0;
    for (double now = 100.2; now < 110; now += 0.1)     // a hit in every frame
    {
      watch.Update(now, true, true, true, now);
      CHECK(watch.Get() == ShipWarning::Hit);
      cSounds += watch.StartsSound();
    }
    CHECK(cSounds == 0);
  }

  TEST_CASE("after some seconds without a hit it goes back, and the next hit sounds again")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, true, 100);
    watch.Update(105.9, true, true, true, 100);
    CHECK(watch.Get() == ShipWarning::Hit);
    watch.Update(106.1, true, true, true, 100);
    CHECK(watch.Get() == ShipWarning::Seen);
    watch.Update(110, true, true, true, 110);
    CHECK(watch.StartsSound());
  }

  TEST_CASE("a hit from an enemy that nobody saw counts too")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, false, 99.9);
    CHECK(watch.Get() == ShipWarning::Hit);
  }

  TEST_CASE("a look that begins under fire warns at once")
  {
    ShipWarningWatch watch;
    watch.Update(100, false, true, true, 99);
    CHECK(watch.Get() == ShipWarning::None);
    watch.Update(100.1, true, true, true, 99);
    CHECK(watch.Get() == ShipWarning::Hit);
    CHECK(watch.StartsSound());
  }

  TEST_CASE("without a ship in space there is no warning, and it doesn't come back later")
  {
    ShipWarningWatch watch;
    watch.Update(100, true, true, true, c_never);
    watch.Update(100.1, true, false, true, 100.1);
    CHECK(watch.Get() == ShipWarning::None);
    watch.Update(100.2, true, true, false, c_never);
    CHECK(watch.Get() == ShipWarning::None);
  }

  TEST_CASE("the words")
  {
    CHECK(GetWarningLine(ShipWarning::Hit, "Kassano") == "You're under fire in Kassano");
    CHECK(GetWarningLine(ShipWarning::Hit, "") == "You're under fire");
    CHECK(GetWarningLine(ShipWarning::Seen, "Kassano") == "Someone sees you");
    CHECK(GetWarningLine(ShipWarning::None, "Kassano").empty());
    CHECK(GetWarningTitle(ShipWarning::None) == "Your ship, live");
    CHECK(GetWarningTitle(ShipWarning::Hit) == "Your ship is being hit");
  }
}
