#include "hudtable.h"
#include "doctest/doctest.h"

TEST_SUITE("HUD parts in the Escape menu")
{
  TEST_CASE("without frames the eleven grounds appear in order")
  {
    const std::string names[] = {
      "Map", "Weapons", "Cargo", "Target", "News and votes", "Messages",
      "Chat", "Round bars", "Sector window", "Live hangar", "Everything else"
    };
    const auto rows = GetHudTable({}, false);
    REQUIRE(rows.size() == 11);
    for (int i = 0; i < 11; ++i) {
      CHECK(rows[i].name == names[i]);
      CHECK(rows[i].ground == i);
      CHECK(rows[i].part == -1);
    }
  }

  TEST_CASE("in flight cargo, weapons and chat share rows with their grounds")
  {
    const auto rows = GetHudTable({ "cargo", "weapons", "chat" }, false);
    REQUIRE(rows.size() == 11);
    CHECK(rows[2].part == 0);
    CHECK(rows[1].part == 1);
    CHECK(rows[6].part == 2);
  }

  TEST_CASE("target, news and tips go with Target, News and votes, and Messages")
  {
    const auto rows = GetHudTable({ "target", "news", "tips" }, false);
    REQUIRE(rows.size() == 11);
    for (int i = 0; i < 3; ++i) {
      CHECK(rows[i + 3].ground == i + 3);
      CHECK(rows[i + 3].part == i);
    }
  }

  TEST_CASE("in the hangar only Live hangar gets the chat frame")
  {
    const auto rows = GetHudTable({ "chat" }, true);
    REQUIRE(rows.size() == 11);
    for (int i = 0; i < 11; ++i)
      CHECK(rows[i].part == (i == 9 ? 0 : -1));
  }

  TEST_CASE("frames without grounds follow the eleven grounds in input order")
  {
    const auto rows = GetHudTable({ "map", "notes", "other" }, false);
    REQUIRE(rows.size() == 13);
    CHECK(rows[0].part == 0);
    CHECK(rows[11].ground == -1);
    CHECK(rows[11].part == 1);
    CHECK(rows[12].ground == -1);
    CHECK(rows[12].part == 2);
  }

  TEST_CASE("only Target and Round bars have cockpit codes")
  {
    const auto rows = GetHudTable({}, false);
    REQUIRE(rows.size() == 11);
    CHECK(rows[3].cockpit == 0);
    CHECK(rows[7].cockpit == 1);
    for (int i = 0; i < 11; ++i)
      if (i != 3 && i != 7)
        CHECK(rows[i].cockpit == -1);
  }

  TEST_CASE("the slider gives 60 to 250 percent and rounds to the nearest five, ties up")
  {
    CHECK(HudTablePercent(-1.0f) == 60);
    CHECK(HudTablePercent(0.0f) == 60);
    CHECK(HudTablePercent(0.24f) == 105);
    CHECK(HudTablePercent(0.25f) == 110);
    CHECK(HudTablePercent(0.26f) == 110);
    CHECK(HudTablePercent(0.5f) == 155);
    CHECK(HudTablePercent(0.75f) == 205);
    CHECK(HudTablePercent(1.0f) == 250);
    CHECK(HudTablePercent(2.0f) == 250);
  }

  TEST_CASE("percentages outside the range give the nearest end of the slider")
  {
    CHECK(HudTableFraction(59) == doctest::Approx(0.0f));
    CHECK(HudTableFraction(60) == doctest::Approx(0.0f));
    CHECK(HudTableFraction(155) == doctest::Approx(0.5f));
    CHECK(HudTableFraction(250) == doctest::Approx(1.0f));
    CHECK(HudTableFraction(251) == doctest::Approx(1.0f));
  }

  TEST_CASE("when the table is off there are no rows")
  {
    CHECK(GetHudTable({ "map", "notes" }, false, false).empty());
  }
}
