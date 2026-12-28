#include "hudonoff.h"
#include "doctest/doctest.h"

TEST_SUITE("HUD parts on and off")
{
  const std::string c_parts[] = {
    "map", "weapons", "cargo", "target", "news", "tips", "chat", "orders",
    "eye", "status", "investments", "teams", "scores"
  };

  TEST_CASE("every part has a place in the cockpit")
  {
    CHECK(c_bHudOnOff);
    for (const std::string& part : c_parts) {
      CAPTURE(part);
      CHECK(HasPlace(part, 0));
    }
  }

  TEST_CASE("F3 has every part except the eye and status")
  {
    for (const std::string& part : c_parts) {
      CAPTURE(part);
      CHECK(HasPlace(part, 1) == (part != "eye" && part != "status"));
    }
  }

  TEST_CASE("only chat has a place in base")
  {
    for (const std::string& part : c_parts) {
      CAPTURE(part);
      CHECK(HasPlace(part, 2) == (part == "chat"));
    }
  }

  TEST_CASE("unknown parts and screens have no place")
  {
    for (int screen = 0; screen < 3; ++screen) {
      CHECK_FALSE(HasPlace("", screen));
      CHECK_FALSE(HasPlace("radar", screen));
    }
    CHECK_FALSE(HasPlace("chat", -1));
    CHECK_FALSE(HasPlace("chat", 3));
  }

  TEST_CASE("with the switch disabled no part has a place")
  {
    for (const std::string& part : c_parts) {
      for (int screen = 0; screen < 3; ++screen)
        CHECK_FALSE(HasPlace(part, screen, false));
    }
  }

  TEST_CASE("the off key keeps the whole setting name and adds _off")
  {
    CHECK(OffKey("map") == "map_off");
    CHECK(OffKey("HUD chat") == "HUD chat_off");
    CHECK(OffKey("") == "");
  }

  TEST_CASE("a part shows only when open and not switched off")
  {
    CHECK(PartShows(true, false));
    CHECK_FALSE(PartShows(true, true));
    CHECK_FALSE(PartShows(false, false));
    CHECK_FALSE(PartShows(false, true));
  }

  TEST_CASE("with the switch disabled only open matters")
  {
    CHECK(PartShows(true, false, false));
    CHECK(PartShows(true, true, false));
    CHECK_FALSE(PartShows(false, false, false));
    CHECK_FALSE(PartShows(false, true, false));
  }

  TEST_CASE("the count leaves out parts switched off")
  {
    CHECK(CountShown({}) == 0);
    CHECK(CountShown({ true, true }) == 0);
    CHECK(CountShown({ false, false, false }) == 3);
    CHECK(CountShown({ true, false, true, false, false }) == 3);
  }

  TEST_CASE("the card needs a place until one is set")
  {
    CardKeep kept;
    CHECK_FALSE(kept.set);
    kept.roomX = 1920;
    kept.roomY = 1080;
    CHECK(NewCardPlace(kept, 1920, 1080));
    kept.set = true;
    CHECK_FALSE(NewCardPlace(kept, 1920, 1080));
  }

  TEST_CASE("a kept card needs a new place if either window size changes")
  {
    const CardKeep kept = { 40, 80, 1920, 1080, true };
    CHECK_FALSE(NewCardPlace(kept, 1920, 1080));
    CHECK(NewCardPlace(kept, 1600, 1080));
    CHECK(NewCardPlace(kept, 1920, 1200));
    CHECK(NewCardPlace(kept, 2560, 1440));
  }
}
