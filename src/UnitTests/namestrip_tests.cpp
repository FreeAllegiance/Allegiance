// When F3 shows the Names strip and what its buttons do.
#include "namestrip.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("Name strip")
{
  TEST_CASE("the command view shows the strip only for the four name levels")
  {
    CHECK_FALSE(ShowsNameStrip(-1, true));
    for (int level = 0; level <= 3; level++)
    {
      CAPTURE(level);
      CHECK(ShowsNameStrip(level, true));
    }
    CHECK_FALSE(ShowsNameStrip(4, true));
  }

  TEST_CASE("the strip stays hidden outside the command view or when disabled")
  {
    for (int level = -1; level <= 4; level++)
    {
      CAPTURE(level);
      CHECK_FALSE(ShowsNameStrip(level, false));
      CHECK_FALSE(ShowsNameStrip(level, true, false));
      CHECK_FALSE(ShowsNameStrip(level, false, false));
    }
  }

  TEST_CASE("the four buttons name the levels and unknown buttons have no label")
  {
    CHECK(std::string(NameStripLabel(-1)).empty());
    CHECK(std::string(NameStripLabel(0)) == "All");
    CHECK(std::string(NameStripLabel(1)) == "Normal");
    CHECK(std::string(NameStripLabel(2)) == "Target");
    CHECK(std::string(NameStripLabel(3)) == "None");
    CHECK(std::string(NameStripLabel(4)).empty());
  }

  TEST_CASE("only the current level is lit and Off lights no button")
  {
    for (int level = -1; level <= 3; level++)
    {
      CAPTURE(level);
      for (int button = 0; button <= 3; button++)
      {
        CAPTURE(button);
        CHECK(IsNameStripLit(button, level) == (button == level));
      }
    }
  }

  TEST_CASE("pressing a button selects its level even if already lit")
  {
    for (int level = 0; level <= 3; level++)
    {
      CAPTURE(level);
      for (int button = 0; button <= 3; button++)
      {
        CAPTURE(button);
        CHECK(PressNameStrip(button, level) == button);
      }
    }
  }

  TEST_CASE("unknown buttons keep the level and no press changes Off")
  {
    for (int level = 0; level <= 3; level++)
    {
      CAPTURE(level);
      CHECK(PressNameStrip(-1, level) == level);
      CHECK(PressNameStrip(4, level) == level);
    }
    for (int button = -1; button <= 4; button++)
    {
      CAPTURE(button);
      CHECK(PressNameStrip(button, -1) == -1);
    }
  }
}
