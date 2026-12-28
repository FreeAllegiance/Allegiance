#include "setupmapsort.h"
#include "doctest/doctest.h"

static bool SameMaps(const std::vector<SetupMapRow>& rows, const std::vector<SetupMapRow>& expected)
{
  if (rows.size() != expected.size())
    return false;
  for (size_t i = 0; i < rows.size(); ++i) {
    const SetupMapRow& a = rows[i];
    const SetupMapRow& b = expected[i];
    if (a.option != b.option || a.version != b.version || a.sectors != b.sectors ||
        a.alephs != b.alephs || a.name != b.name || a.available != b.available)
      return false;
  }
  return true;
}

TEST_CASE("Setup maps: All puts the two versions on opposite sides of eight sectors")
{
  const std::vector<SetupMapRow> maps = { {2, 0, 8, 10, "Ring"}, {2, 1, 9, 12, "Ring"} };
  CHECK(SameMaps(BrowseSetupMaps(maps, 0, 0, false), { maps[0] }));
  CHECK(SameMaps(BrowseSetupMaps(maps, 1, 0, false), { maps[1] }));
}

TEST_CASE("Setup maps: Small and Large hide the other group and filter 3 shows both")
{
  const std::vector<SetupMapRow> maps = { {2, 0, 8, 10, "Ring"}, {2, 1, 9, 12, "Ring"} };
  CHECK(SameMaps(BrowseSetupMaps(maps, 0, 1, false), SetupMapsIn(maps, 0)));
  CHECK(BrowseSetupMaps(maps, 1, 1, false).empty());
  CHECK(BrowseSetupMaps(maps, 0, 2, false).empty());
  CHECK(SameMaps(BrowseSetupMaps(maps, 1, 2, false), SetupMapsIn(maps, 1)));
  for (int group = 0; group < 2; ++group)
    CHECK(SameMaps(BrowseSetupMaps(maps, group, 3, false), SetupMapsIn(maps, group)));
}

TEST_CASE("Setup maps: sorting by sectors or alephs leaves the input alone")
{
  const std::vector<SetupMapRow> original = { {1, 0, 6, 5, "Line"}, {2, 0, 4, 8, "Ring"} };
  std::vector<SetupMapRow> maps = original;
  CHECK(SameMaps(BrowseSetupMaps(maps, 0, 0, false), { original[1], original[0] }));
  CHECK(SameMaps(maps, original));
  CHECK(SameMaps(BrowseSetupMaps(maps, 0, 0, true), original));
  CHECK(SameMaps(maps, original));
}

TEST_CASE("Setup maps: equal aleph counts sort by sectors, option and version")
{
  const std::vector<SetupMapRow> maps = {
    {2, 0, 4, 8, "Ring"}, {1, 1, 4, 8, "Line"}, {1, 0, 4, 8, "Line"}, {3, 0, 3, 8, "Star"}
  };
  CHECK(SameMaps(BrowseSetupMaps(maps, 0, 0, true), { maps[3], maps[2], maps[1], maps[0] }));
}

TEST_CASE("Setup maps: a version keeps its original index after sorting")
{
  const std::vector<SetupMapRow> maps = {
    {2, 1, 9, 12, "Ring"}, {1, 0, 10, 11, "Line"}, {2, 0, 8, 10, "Ring"}
  };
  CHECK(SameMaps(BrowseSetupMaps(maps, 1, 0, true), { maps[1], maps[0] }));
  CHECK(FindSetupVersion(maps, 2, 1) == 0);
  CHECK(FindSetupVersion(maps, 2, 0) == 2);
}

TEST_CASE("Setup maps: invalid or missing versions and fixed files give no index")
{
  const std::vector<SetupMapRow> maps = { {2, 0, 8, 10, "Ring"}, {3, -1, 7, 9, "Fixed"} };
  CHECK(FindSetupVersion(maps, -1, 0) == -1);
  CHECK(FindSetupVersion(maps, 99, 0) == -1);
  CHECK(FindSetupVersion(maps, 2, -1) == -1);
  CHECK(FindSetupVersion(maps, 2, 2) == -1);
  CHECK(FindSetupVersion(maps, 2, 1) == -1);
  CHECK(FindSetupVersion(maps, 3, 0) == -1);
  CHECK(FindSetupVersion(maps, 3, 1) == -1);
}

TEST_CASE("Setup maps: disabled keeps both groups in sector order and turns off lookup")
{
  const std::vector<SetupMapRow> maps = {
    {1, 0, 6, 5, "Line"}, {1, 1, 10, 11, "Line"}, {2, 0, 4, 8, "Ring"}, {2, 1, 9, 12, "Ring"}
  };
  for (int group = 0; group < 2; ++group)
    CHECK(SameMaps(BrowseSetupMaps(maps, group, 2, true, false), SetupMapsIn(maps, group)));
  CHECK(FindSetupVersion(maps, 2, 1, false) == -1);
}
