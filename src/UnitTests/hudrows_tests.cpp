#include "hudrows.h"
#include "hudkeep.h"
#include "doctest/doctest.h"
#include <set>

TEST_SUITE("Your screen rows and the gear card")
{
  TEST_CASE("only messages changes its name to tips")
  {
    CHECK(PartKey("messages") == "tips");
    for (const char* row : { "target", "news", "map", "weapons", "cargo", "chat",
                             "bars", "window", "hangar", "others", "tips", "rings",
                             "Messages", "unknown", "" }) {
      CAPTURE(row);
      CHECK(PartKey(row) == row);
    }
  }

  TEST_CASE("each ground row for a part has a place in the cockpit")
  {
    for (const char* row : { "target", "messages", "news", "map", "weapons", "cargo", "chat" }) {
      CAPTURE(row);
      CHECK(HasPlace(PartKey(row), 0));
    }
  }

  TEST_CASE("cockpit and F3 switches need a place and the modern look")
  {
    for (int screen : { 0, 1 }) {
      CAPTURE(screen);
      for (const std::string part : { "map", "weapons", "cargo", "target", "news", "tips",
                                     "chat", "orders", "eye", "status", "investments",
                                     "teams", "scores", "rings", "unknown", "" }) {
        if (screen == 0 && (part == "target" || part == "rings"))
          continue;
        CAPTURE(part);
        CHECK(SwitchWorks(part, screen, true) == HasPlace(part, screen));
        CHECK_FALSE(SwitchWorks(part, screen, false));
      }
    }
  }

  TEST_CASE("target and rings always work in the cockpit")
  {
    for (bool modern : { false, true }) {
      CAPTURE(modern);
      CHECK(SwitchWorks("target", 0, modern));
      CHECK(SwitchWorks("rings", 0, modern));
    }
  }

  TEST_CASE("in base chat works and map does not in either look")
  {
    for (bool modern : { false, true }) {
      CAPTURE(modern);
      CHECK(SwitchWorks("chat", 2, modern));
      CHECK_FALSE(SwitchWorks("map", 2, modern));
    }
  }

  TEST_CASE("old and new map places have separate keys on each screen and share no size key")
  {
    std::set<std::string> keys;
    for (int screen : { 0, 1, 2 }) {
      keys.insert(MineSizeKey(screen, "map"));
      for (KeptLook look : { KeptLook::Mine, KeptLook::Before }) {
        for (bool high : { false, true })
          keys.insert(KeptSizeKey(look, screen, "map", high));
      }
    }
    for (int screen : { 0, 1, 2 }) {
      for (bool isNew : { false, true }) {
        CAPTURE(screen);
        CAPTURE(isNew);
        const std::string key = KeptPlaceKey(screen, "map", isNew);
        CAPTURE(key);
        CHECK_FALSE(key.empty());
        CHECK(keys.insert(key).second);
      }
    }
  }

  TEST_CASE("a wrong screen or missing part has no place key")
  {
    for (bool isNew : { false, true }) {
      CHECK(KeptPlaceKey(-1, "map", isNew).empty());
      CHECK(KeptPlaceKey(3, "map", isNew).empty());
      for (int screen : { 0, 1, 2 })
        CHECK(KeptPlaceKey(screen, "", isNew).empty());
    }
  }
}
