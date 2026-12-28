#include "hudmine.h"
#include "doctest/doctest.h"

static void CheckMineValues(const MineValues& actual, const MineValues& expected)
{
  CHECK(actual.grounds == expected.grounds);
  CHECK(actual.bars == expected.bars);
  CHECK(actual.target == expected.target);
  CHECK(actual.center == expected.center);
  CHECK(actual.style == expected.style);
}

static void CheckBadMine(const std::string& text)
{
  CAPTURE(text);
  const MineValues saved = { { 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 }, 85, false, false, 3 };
  MineValues values = saved;
  CHECK_FALSE(ReadMine(text, values));
  CheckMineValues(values, saved);
}

TEST_SUITE("Save as mine in Your screen")
{
  TEST_CASE("the version comes before the eleven grounds and the other settings")
  {
    MineValues values;
    values.grounds.resize(11);
    CHECK(WriteMine(values) == "1 0 0 0 0 0 0 0 0 0 0 0 100 1 1 6");
  }

  TEST_CASE("reading what I saved brings back each setting")
  {
    const MineValues saved = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 100 }, 70, false, true, 0 };
    MineValues values;
    values.center = false;
    REQUIRE(ReadMine(WriteMine(saved), values));
    CheckMineValues(values, saved);
  }

  TEST_CASE("bars can be 130 and spaces after the style do no harm")
  {
    MineValues values;
    REQUIRE(ReadMine("1 0 1 2 3 4 5 6 7 8 9 100 130 1 0 6   ", values));
    CheckMineValues(values, { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 100 }, 130, true, false, 6 });
  }

  TEST_CASE("a bad version, missing or extra field or broken number leaves every setting alone")
  {
    CheckBadMine("2 0 1 2 3 4 5 6 7 8 9 10 100 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 100 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 1 1 6 0");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 1 1 6x");
  }

  TEST_CASE("settings outside their ranges cannot be read or saved")
  {
    CheckBadMine("1 -1 1 2 3 4 5 6 7 8 9 10 100 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 101 100 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 69 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 131 1 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 2 1 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 1 2 6");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 1 1 7");
    CheckBadMine("1 0 1 2 3 4 5 6 7 8 9 10 100 1 1 -1");

    MineValues values;
    values.grounds.resize(10);
    CHECK(WriteMine(values).empty());
    values.grounds.resize(12);
    CHECK(WriteMine(values).empty());
    values.grounds.resize(11);
    values.grounds.back() = -1;
    CHECK(WriteMine(values).empty());
    values.grounds.back() = 101;
    CHECK(WriteMine(values).empty());
    values.grounds.back() = 0;
    values.bars = 69;
    CHECK(WriteMine(values).empty());
    values.bars = 131;
    CHECK(WriteMine(values).empty());
    values.bars = 100;
    values.style = -1;
    CHECK(WriteMine(values).empty());
    values.style = 7;
    CHECK(WriteMine(values).empty());
  }

  TEST_CASE("each screen saves the size of the team list under its own name")
  {
    CHECK(MineSizeKey(0, "team list") == "HudMineFlight_team_list");
    CHECK(MineSizeKey(1, "team list") == "HudMineCommand_team_list");
    CHECK(MineSizeKey(2, "team list") == "HudMineHangar_team_list");
    CHECK(MineSizeKey(-1, "team list").empty());
    CHECK(MineSizeKey(3, "team list").empty());
    CHECK(MineSizeKey(0, "").empty());
  }

  TEST_CASE("a saved size can be any percent from 60 through 250")
  {
    CHECK(ValidMineSize(60));
    CHECK(ValidMineSize(103));
    CHECK(ValidMineSize(250));
    CHECK_FALSE(ValidMineSize(-1));
    CHECK_FALSE(ValidMineSize(0));
    CHECK_FALSE(ValidMineSize(59));
    CHECK_FALSE(ValidMineSize(251));
  }
}
