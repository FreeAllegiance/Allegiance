#include "setupmapcounts.h"
#include "doctest/doctest.h"

static void CheckNoMapCounts(const SetupMapCounts& counts)
{
  CHECK(counts.sectors == 0);
  CHECK(counts.alephs == 0);
  CHECK(counts.jumps == -1);
  CHECK(SetupMapText(counts).empty());
}

TEST_CASE("A map with no sectors shows no counts")
{
  CheckNoMapCounts(CountSetupMap(0, {}, {}, {}));
  CheckNoMapCounts(CountSetupMap(-1, {}, {}, {}));
}

TEST_CASE("Bases in the same sector are zero jumps apart")
{
  const auto counts = CountSetupMap(1, {}, {0}, {0});
  CHECK(counts.sectors == 1);
  CHECK(counts.alephs == 0);
  CHECK(counts.jumps == 0);
  CHECK(SetupMapText(counts) == "1 sector / 0 alephs / 0 jumps");
}

TEST_CASE("One aleph works in either direction")
{
  const auto counts = CountSetupMap(2, {{1, 0}}, {0}, {1});
  CHECK(counts.sectors == 2);
  CHECK(counts.alephs == 1);
  CHECK(counts.jumps == 1);
  CHECK(SetupMapText(counts) == "2 sectors / 1 aleph / 1 jump");
}

TEST_CASE("Parallel alephs count separately")
{
  const auto counts = CountSetupMap(3, {{0, 1}, {0, 1}, {1, 2}}, {0}, {2});
  CHECK(counts.alephs == 3);
  CHECK(counts.jumps == 2);
}

TEST_CASE("The closest starting base sets the jump count")
{
  const auto counts = CountSetupMap(6, {{0, 1}, {1, 2}, {2, 3}, {4, 3}}, {0, 4}, {3});
  CHECK(counts.sectors == 6);
  CHECK(counts.jumps == 1);
}

TEST_CASE("Disconnected bases leave jumps out of the text")
{
  const auto counts = CountSetupMap(3, {{0, 1}}, {0}, {2});
  CHECK(counts.jumps == -1);
  CHECK(SetupMapText(counts) == "3 sectors / 1 aleph");
}

TEST_CASE("Invalid aleph ends and base sectors are ignored")
{
  const std::vector<std::pair<int, int>> links = {{0, 1}, {1, 2}, {-1, 2}, {0, 3}};
  const auto counts = CountSetupMap(3, links, {-1, 3, 0}, {3, -1, 2});
  CHECK(counts.alephs == 2);
  CHECK(counts.jumps == 2);
  CHECK(CountSetupMap(3, links, {}, {2}).jumps == -1);
  CHECK(CountSetupMap(3, links, {0}, {}).jumps == -1);
}

TEST_CASE("Turning off map counts hides a valid map's numbers")
{
  CheckNoMapCounts(CountSetupMap(2, {{0, 1}}, {0}, {1}, false));
}
