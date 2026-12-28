// What the period key posts and which names each radar mode shows.
#include "namelevels.h"
#include "doctest/doctest.h"

#include <string>

namespace
{
  NameFacts Ship(int separation, bool onScreen)
  {
    NameFacts facts;
    facts.ship = true;
    facts.onScreen = onScreen;
    facts.close = separation < 1000;
    return facts;
  }
}

TEST_SUITE("Name levels")
{
  TEST_CASE("the period key posts the full name of each radar mode")
  {
    CHECK(std::string(NameLevelText(0)) == "Radar mode: All");
    CHECK(std::string(NameLevelText(1)) == "Radar mode: Normal");
    CHECK(std::string(NameLevelText(2)) == "Radar mode: Target");
    CHECK(std::string(NameLevelText(3)) == "Radar mode: None");
  }

  TEST_CASE("Off and an unknown level post nothing and hide even important names")
  {
    NameFacts ship = Ship(0, true);
    ship.important = true;
    ship.original = true;
    for (int level : { -1, 4 })
    {
      CAPTURE(level);
      CHECK(std::string(NameLevelText(level)).empty());
      CHECK_FALSE(ShowLevelName(level, ship));
    }
  }

  TEST_CASE("all four modes name a target or threat even when the type switch dropped its name")
  {
    NameFacts ship = Ship(1000, false);
    ship.important = true;
    NameFacts station;
    station.important = true;
    for (int level = 0; level <= 3; level++)
    {
      CAPTURE(level);
      CHECK(ShowLevelName(level, ship));
      CHECK(ShowLevelName(level, station));
    }
  }

  TEST_CASE("All names a ship even off screen at 1000 metres")
  {
    CHECK(ShowLevelName(0, Ship(1000, false)));
  }

  TEST_CASE("Normal names a ship on screen or closer than 1000 metres")
  {
    CHECK(ShowLevelName(1, Ship(1000, true)));
    CHECK(ShowLevelName(1, Ship(999, false)));
    CHECK_FALSE(ShowLevelName(1, Ship(1000, false)));
  }

  TEST_CASE("Target names a nearby enemy ship but hides our ships and allies")
  {
    CHECK(ShowLevelName(2, Ship(999, false)));
    CHECK(ShowLevelName(2, Ship(999, true)));
    CHECK_FALSE(ShowLevelName(2, Ship(1000, false)));
    CHECK_FALSE(ShowLevelName(2, Ship(1000, true)));

    NameFacts ship = Ship(1, true);
    ship.friendly = true;    // our side or an ally
    CHECK_FALSE(ShowLevelName(2, ship));
  }

  TEST_CASE("None hides an ordinary ship even on screen at zero metres")
  {
    NameFacts ship = Ship(0, true);
    CHECK_FALSE(ShowLevelName(3, ship));
    ship.original = true;
    CHECK_FALSE(ShowLevelName(3, ship));
  }

  TEST_CASE("all four modes keep the original names for types other than ships")
  {
    NameFacts station;
    NameFacts specialRock;
    specialRock.original = true;
    for (int level = 0; level <= 3; level++)
    {
      CAPTURE(level);
      CHECK_FALSE(ShowLevelName(level, station));
      CHECK(ShowLevelName(level, specialRock));
    }
  }

  TEST_CASE("with name levels disabled the old Default post and ship names stay")
  {
    CHECK(std::string(NameLevelText(1, false)) == "Radar mode: Default");
    NameFacts ship = Ship(0, true);
    CHECK_FALSE(ShowLevelName(0, ship, false));
    ship.original = true;
    CHECK(ShowLevelName(0, ship, false));
  }

  TEST_CASE("Normal always shows the name and bars of our bases and allied bases")
  {
    CHECK(ShowLevelBase(1, true, false));
    CHECK(ShowLevelBase(1, true, true));
  }

  TEST_CASE("other levels, other bases and disabled name levels keep the original choice")
  {
    for (int level = -1; level <= 4; level++)
    {
      CAPTURE(level);
      for (bool original : { false, true })
      {
        CAPTURE(original);
        if (level != 1)
          CHECK(ShowLevelBase(level, true, original) == original);
        CHECK(ShowLevelBase(level, false, original) == original);
        CHECK(ShowLevelBase(level, true, original, false) == original);
        CHECK(ShowLevelBase(level, false, original, false) == original);
      }
    }
  }
}
