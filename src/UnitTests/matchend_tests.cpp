// The title and the columns on the results screen after a match.
#include "doctest/doctest.h"
#include "resultsrules.h"

TEST_SUITE_BEGIN("Results screen");

TEST_CASE("A win takes first place even if the loss flag is set")
{
    CHECK(MatchHeadline(true, false, false) == "Your team won.");
    CHECK(MatchHeadline(true, true, false) == "Your team won.");
}

TEST_CASE("A loss names your team")
{
    CHECK(MatchHeadline(false, true, false) == "Your team lost.");
}

TEST_CASE("With neither a win nor a loss only a draw says Draw")
{
    CHECK(MatchHeadline(false, false, true) == "Draw.");
    CHECK(MatchHeadline(false, false, false) == "The game is over.");
}

TEST_CASE("With match results off the old titles stand even for a draw")
{
    CHECK(MatchHeadline(true, false, false, false) == GetResultsTitle(true, false));
    CHECK(MatchHeadline(false, true, false, false) == GetResultsTitle(false, true));
    CHECK(MatchHeadline(false, false, false, false) == GetResultsTitle(false, false));
    CHECK(MatchHeadline(false, false, true, false) == GetResultsTitle(false, false));
}

TEST_CASE("Team columns in order")
{
    CHECK(MatchColumn(true, 0) == 1);
    CHECK(MatchColumn(true, 1) == 3);
    CHECK(MatchColumn(true, 2) == 2);
    CHECK(MatchColumn(true, 3) == 6);
    CHECK(MatchColumn(true, 4) == 7);
}

TEST_CASE("Pilot columns in order")
{
    CHECK(MatchColumn(false, 0) == 1);
    CHECK(MatchColumn(false, 1) == 5);
    CHECK(MatchColumn(false, 2) == 7);
    CHECK(MatchColumn(false, 3) == 6);
    CHECK(MatchColumn(false, 4) == 8);
}

TEST_CASE("Neither table has a column before the first slot or after the last")
{
    CHECK(MatchColumn(true, -1) == -1);
    CHECK(MatchColumn(true, 5) == -1);
    CHECK(MatchColumn(false, -1) == -1);
    CHECK(MatchColumn(false, 5) == -1);
}

TEST_SUITE_END();
