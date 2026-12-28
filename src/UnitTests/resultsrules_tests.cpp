// The results screen after a match (src/Inc/resultsrules.h): the order of the rows, the times, and the line that is typed there.
#include "doctest/doctest.h"
#include "resultsrules.h"

namespace
{

const int c_name = (int)ResultsPlayerColumn::Name, c_points = (int)ResultsPlayerColumn::Points, c_rank = (int)ResultsPlayerColumn::Rank;

ResultsRow Player(const std::string& strName, double rank, double points, double faction = 0)
{
    ResultsRow row;
    row.strName = strName;
    row.numbers.resize((int)ResultsPlayerColumn::Time + 1);
    row.numbers[c_rank] = rank;
    row.numbers[c_points] = points;
    row.second = faction;
    return row;
}

const std::vector<ResultsRow> c_rows = { Player("kestrel", 3, 40, 2), Player("Dunmore", 1, 412), Player("Halcyon", 3, 40, 1), Player("Orrery", 2, -5) };

std::vector<int> Sort(int column, bool bHighestFirst, int columnWithSecond = -1)
{
    return SortResults(c_rows, ResultsSort(column, bHighestFirst), c_name, columnWithSecond);
}

}

TEST_SUITE_BEGIN("Results screen");

TEST_CASE("The rows sort by numbers and by names, and equal ones keep their order")
{
    CHECK(Sort(c_points, true) == std::vector<int>{ 1, 0, 2, 3 });
    CHECK(Sort(c_points, false) == std::vector<int>{ 3, 0, 2, 1 });
    CHECK(Sort(c_name, false) == std::vector<int>{ 1, 2, 0, 3 }); // large and small letters are the same
    CHECK(Sort(c_name, true) == std::vector<int>{ 3, 0, 2, 1 });
    CHECK(SortResults({}, ResultsSort(c_points, true), c_name).empty());
}

TEST_CASE("The same rank sorts by faction")
{
    CHECK(Sort(c_rank, false, c_rank) == std::vector<int>{ 1, 3, 2, 0 });
    CHECK(Sort(c_rank, true, c_rank) == std::vector<int>{ 0, 2, 3, 1 });
    CHECK(Sort(c_rank, false) == std::vector<int>{ 1, 3, 0, 2 });
}

TEST_CASE("A click on a heading puts the lowest on top, and the next one the highest")
{
    ResultsSort sort(c_points, true);
    sort.Click(c_rank);
    CHECK(sort.column == c_rank);
    CHECK_FALSE(sort.bHighestFirst);
    sort.Click(c_rank);
    CHECK(sort.bHighestFirst);
    sort.Click(c_rank);
    CHECK_FALSE(sort.bHighestFirst);
    sort.Click(0); // the place turns the current order around
    CHECK(sort.column == c_rank);
    CHECK(sort.bHighestFirst);
}

TEST_CASE("Times and titles")
{
    CHECK(GetResultsPlayTime(42 * 60 + 59) == "0:42");
    CHECK(GetResultsPlayTime(3600 + 5 * 60) == "1:05");
    CHECK(GetResultsPlayTime(-3) == "0:00");
    CHECK(GetResultsCountdown(105) == "1:45");
    CHECK(GetResultsCountdown(9) == "0:09");
    CHECK(GetResultsCountdown(-1) == "0:00");
    CHECK(GetResultsTitle(true, false) == "You are victorious!");
    CHECK(GetResultsTitle(false, true) == "You have been defeated.");
    CHECK(GetResultsTitle(false, false) == "The game is over.");
}

TEST_CASE("The typed line")
{
    TypedLine line;
    line.OnChar(8);
    for (char ch : std::string("gg\tx"))
        CHECK_FALSE(line.OnChar(ch));
    line.OnChar(8);
    CHECK(line.str == "gg"); // the tab isn't a letter
    CHECK(line.OnChar(13));
    CHECK(line.Take() == "gg");
    CHECK(line.str.empty());
}

TEST_SUITE_END();
