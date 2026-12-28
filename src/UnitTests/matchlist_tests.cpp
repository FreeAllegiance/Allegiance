// Your matches (src/Inc/matchlist.h): the order, which matches expire, the pages and the warning.
#include "doctest/doctest.h"
#include "matchlist.h"
#include <climits>

namespace
{

std::vector<MatchItem> OldestFirst(int count)
{
    std::vector<MatchItem> items;
    for (int i = 0; i < count; ++i)
        items.push_back({ std::to_string(1000 + i) });
    return items;
}

}

TEST_SUITE_BEGIN("Your matches");

TEST_CASE("Newest keys come first and equal keys keep their order")
{
    CHECK(NewestMatches({ { "003" }, { "001" }, { "002" } }) == std::vector<int>{ 0, 2, 1 });
    CHECK(NewestMatches({ { "002" }, { "003" }, { "002" } }) == std::vector<int>{ 1, 0, 2 });
}

TEST_CASE("The oldest match expires when there are 101")
{
    CHECK(ExpiredMatches({}, true).empty());
    CHECK(ExpiredMatches(OldestFirst(100), true).empty());
    CHECK(ExpiredMatches(OldestFirst(101), true) == std::vector<int>{ 0 });
}

TEST_CASE("Stars count among the latest 100 and older stars stay")
{
    auto items = OldestFirst(104);
    items[0].star = items[2].star = items[103].star = true;
    CHECK(ExpiredMatches(items, true) == std::vector<int>{ 3, 1 });
}

TEST_CASE("When every match has a star, only the one that loses its star expires")
{
    auto items = OldestFirst(102);
    for (auto& item : items)
        item.star = true;
    CHECK(ExpiredMatches(items, true).empty());
    items[0].star = false;
    CHECK(ExpiredMatches(items, true) == std::vector<int>{ 0 });
}

TEST_CASE("Nothing expires after an incomplete scan or with the list turned off")
{
    const auto items = OldestFirst(120);
    CHECK(ExpiredMatches(items, false).empty());
    CHECK(ExpiredMatches(items, true, false).empty());
}

TEST_CASE("Pages of seven stop at the first and last page")
{
    CHECK(MatchPageStart(8, 0) == 0);
    CHECK(MatchPageStart(8, 1) == 7);
    CHECK(MatchPageStart(14, 3) == 7);
    CHECK(MatchPageStart(0, 1) == 0);
    CHECK(MatchPageStart(8, -1) == 0);
    CHECK(MatchPageStart(100, INT_MAX) == 98);
}

TEST_CASE("The warning says how many files were skipped")
{
    CHECK(SkippedMatches(0).empty());
    CHECK(SkippedMatches(1) == "Skipped 1 file");
    CHECK(SkippedMatches(4) == "Skipped 4 files");
}

TEST_SUITE_END();
