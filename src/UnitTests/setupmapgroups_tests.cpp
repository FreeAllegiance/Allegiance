#include "setupmapgroups.h"
#include "doctest/doctest.h"

TEST_CASE("Setup maps: small ends at eight sectors")
{
  CHECK(SetupMapGroup(-1) == -1);
  CHECK(SetupMapGroup(0) == -1);
  CHECK(SetupMapGroup(1) == 0);
  CHECK(SetupMapGroup(8) == 0);
  CHECK(SetupMapGroup(9) == 1);
  CHECK(SetupMapGroup(10) == 1);
}

TEST_CASE("Setup maps: the two sizes of one option can be in different lists")
{
  const std::vector<SetupMapRow> maps = { { 12, 0, 8, 10 }, { 12, 1, 12, 16 } };
  const auto small = SetupMapsIn(maps, 0);
  const auto large = SetupMapsIn(maps, 1);
  REQUIRE(small.size() == 1);
  REQUIRE(large.size() == 1);
  CHECK(small[0].option == 12);
  CHECK(small[0].version == 0);
  CHECK(small[0].sectors == 8);
  CHECK(large[0].option == 12);
  CHECK(large[0].version == 1);
  CHECK(large[0].sectors == 12);
}

TEST_CASE("Setup maps: keep both versions in order even when one is unavailable")
{
  const std::vector<SetupMapRow> maps = {
    { 3, 1, 8, 10, "Ring", false },
    { 3, 0, 8, 10, "Ring" }
  };
  const auto small = SetupMapsIn(maps, 0);
  REQUIRE(small.size() == 2);
  CHECK(small[0].option == 3);
  CHECK(small[0].version == 0);
  CHECK(small[0].available);
  CHECK(small[1].option == 3);
  CHECK(small[1].version == 1);
  CHECK_FALSE(small[1].available);
}

TEST_CASE("Setup maps: sort by sectors, then alephs, then option")
{
  const std::vector<SetupMapRow> maps = {
    { 1, 0, 4, 8 },
    { 2, 0, 4, 4 },
    { 0, 1, 4, 4 },
    { 4, 0, 6, 6 },
    { 5, 0, 1, 0 }
  };
  const auto small = SetupMapsIn(maps, 0);
  REQUIRE(small.size() == 5);
  CHECK(small[0].option == 5);
  CHECK(small[1].option == 0);
  CHECK(small[2].option == 2);
  CHECK(small[3].option == 1);
  CHECK(small[4].option == 4);
}

TEST_CASE("Setup maps: skip bad rows and return no maps for group two")
{
  const std::vector<SetupMapRow> maps = {
    { 0, 0, 0, 4 },
    { 1, 0, 4, -1 },
    { -1, 0, 4, 4 },
    { 2, -2, 4, 4 },
    { 3, 2, 4, 4 }
  };
  CHECK(SetupMapsIn(maps, 0).empty());
  CHECK(SetupMapsIn(maps, 1).empty());
  CHECK(SetupMapsIn({ { 4, 0, 8, 8 }, { 5, 1, 9, 9 } }, 2).empty());
}

TEST_CASE("Setup maps: only a fixed file matches either size")
{
  const SetupMapRow fixed = { 15, -1, 4, 4 };
  CHECK(IsSetupMap(fixed, 15, 0));
  CHECK(IsSetupMap(fixed, 15, 1));
  CHECK_FALSE(IsSetupMap(fixed, 16, 0));
  CHECK_FALSE(IsSetupMap(fixed, 16, 1));

  const SetupMapRow sized = { 12, 1, 12, 16 };
  CHECK(IsSetupMap(sized, 12, 1));
  CHECK_FALSE(IsSetupMap(sized, 12, 0));
  CHECK_FALSE(IsSetupMap(sized, 15, 1));
}

TEST_CASE("Setup maps: both lists are empty when switched off")
{
  const std::vector<SetupMapRow> maps = { { 12, 0, 8, 8 }, { 12, 1, 9, 9 } };
  CHECK(SetupMapsIn(maps, 0, false).empty());
  CHECK(SetupMapsIn(maps, 1, false).empty());
}
