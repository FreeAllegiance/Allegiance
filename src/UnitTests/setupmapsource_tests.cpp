#include "setupmapsource.h"
#include "doctest/doctest.h"

static bool SameRow(const SetupMapRow& a, const SetupMapRow& b)
{
  return a.option == b.option && a.version == b.version && a.sectors == b.sectors &&
         a.alephs == b.alephs && a.name == b.name && a.available == b.available && a.modern == b.modern;
}

static bool SameMaps(const std::vector<SetupMapRow>& rows, const std::vector<SetupMapRow>& expected)
{
  if (rows.size() != expected.size())
    return false;
  for (size_t i = 0; i < rows.size(); ++i) {
    if (!SameRow(rows[i], expected[i]))
      return false;
  }
  return true;
}

static const std::vector<SetupMapRow> mixedMaps = {
  {7, 1, 12, 16, "Star", true, true}, {5, -1, 10, 12, "Fixed"},
  {7, 0, 6, 8, "Star", true, true}, {2, 0, 4, 5, "Ring"}
};

TEST_CASE("Setup maps: Classic and Modern keep input order and leave the input alone")
{
  std::vector<SetupMapRow> maps = mixedMaps;
  CHECK(SameMaps(MapsFrom(maps, MapSource::Classic), { mixedMaps[1], mixedMaps[3] }));
  CHECK(SameMaps(maps, mixedMaps));
  CHECK(SameMaps(MapsFrom(maps, MapSource::Modern), { mixedMaps[0], mixedMaps[2] }));
  CHECK(SameMaps(maps, mixedMaps));
}

TEST_CASE("Setup maps: each row appears exactly once across both sources")
{
  const auto classic = MapsFrom(mixedMaps, MapSource::Classic);
  const auto modern = MapsFrom(mixedMaps, MapSource::Modern);
  CHECK(classic.size() + modern.size() == mixedMaps.size());
  for (const SetupMapRow& row : mixedMaps) {
    int count = 0;
    for (const SetupMapRow& item : classic)
      if (SameRow(item, row))
        ++count;
    for (const SetupMapRow& item : modern)
      if (SameRow(item, row))
        ++count;
    CHECK(count == 1);
  }
}

TEST_CASE("Setup maps: disabled gives all rows for either source")
{
  CHECK(SameMaps(MapsFrom(mixedMaps, MapSource::Classic, false), mixedMaps));
  CHECK(SameMaps(MapsFrom(mixedMaps, MapSource::Modern, false), mixedMaps));
}

TEST_CASE("Setup maps: only a modern option selects Modern")
{
  CHECK(SourceOf(mixedMaps, 7) == MapSource::Modern);
  CHECK(SourceOf(mixedMaps, 5) == MapSource::Classic);
  CHECK(SourceOf(mixedMaps, 2) == MapSource::Classic);
  CHECK(SourceOf(mixedMaps, -1) == MapSource::Classic);
  CHECK(SourceOf(mixedMaps, 99) == MapSource::Classic);
  CHECK(SourceOf(mixedMaps, 7, false) == MapSource::Classic);
}

TEST_CASE("Setup maps: each source needs a row of its own")
{
  const std::vector<SetupMapRow> classic = { mixedMaps[1] };
  const std::vector<SetupMapRow> modern = { mixedMaps[0] };
  CHECK(HasSource(classic, MapSource::Classic));
  CHECK_FALSE(HasSource(classic, MapSource::Modern));
  CHECK_FALSE(HasSource(modern, MapSource::Classic));
  CHECK(HasSource(modern, MapSource::Modern));
  CHECK(HasSource(mixedMaps, MapSource::Classic));
  CHECK(HasSource(mixedMaps, MapSource::Modern));
  CHECK_FALSE(HasSource({}, MapSource::Classic));
  CHECK_FALSE(HasSource({}, MapSource::Modern));
}

TEST_CASE("Setup maps: disabled hides both source buttons")
{
  CHECK_FALSE(HasSource(mixedMaps, MapSource::Classic, false));
  CHECK_FALSE(HasSource(mixedMaps, MapSource::Modern, false));
}

TEST_CASE("Setup maps: an unavailable modern map stays listed and unavailable")
{
  const std::vector<SetupMapRow> maps = { {3, 0, 8, 10, "Star", false, true} };
  CHECK(HasSource(maps, MapSource::Modern));
  CHECK(SameMaps(MapsFrom(maps, MapSource::Modern), maps));
}

TEST_CASE("Setup maps: either version 0 or version 1 shows versions")
{
  const std::vector<SetupMapRow> maps = {
    {2, 0, 4, 5, "Ring"}, {3, 1, 12, 16, "Star", true, true}, {5, -1, 10, 12, "Fixed"}
  };
  CHECK(ShowsVersions(maps, 2));
  CHECK(ShowsVersions(maps, 3));
  CHECK_FALSE(ShowsVersions(maps, 5));
  CHECK_FALSE(ShowsVersions(maps, 99));
  CHECK_FALSE(ShowsVersions(maps, -1));
}
