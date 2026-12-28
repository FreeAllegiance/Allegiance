// When to save a finished match and how to name it (src/Inc/matchsave.h).
#include "doctest/doctest.h"
#include "matchsave.h"
#include <climits>

namespace
{

const std::string c_utc = "20261228201059007";

void CheckLeaf(const std::string& utc, int serial, bool starred, const std::string& leaf)
{
    CHECK(MatchLeaf(utc, serial, starred) == leaf);
    std::string time;
    int number = -1;
    bool star = !starred;
    CHECK(SplitMatchLeaf(leaf, time, number, star));
    CHECK(time == utc);
    CHECK(number == serial);
    CHECK(star == starred);
}

bool CanSplit(const std::string& leaf)
{
    std::string utc;
    int serial = 0;
    bool starred = false;
    return SplitMatchLeaf(leaf, utc, serial, starred);
}

}

TEST_SUITE_BEGIN("Saving finished matches");

TEST_CASE("The first count starts the wait even with no pilots")
{
    CHECK(c_bSaveMatches);
    CHECK(c_matchQuietMs == 1500);
    MatchWait wait;
    CHECK_FALSE(SaveDue(wait, 0, 2000, false));
    CHECK(wait.pilots == 0);
    CHECK(wait.quiet == 0);
    CHECK_FALSE(SaveDue(wait, 0, 1499, false));
    CHECK(SaveDue(wait, 0, 1, false));
    CHECK(wait.done);
    for (int i = 0; i < 10; ++i)
        CHECK_FALSE(SaveDue(wait, i / 5, 1500, i == 9));
}

TEST_CASE("A second group of pilots starts the wait over")
{
    MatchWait wait;
    CHECK_FALSE(SaveDue(wait, 50, 0, false));
    CHECK_FALSE(SaveDue(wait, 50, 1400, false));
    CHECK(wait.quiet == 1400);
    CHECK_FALSE(SaveDue(wait, 100, 1400, false));
    CHECK(wait.pilots == 100);
    CHECK(wait.quiet == 0);
    CHECK(SaveDue(wait, 100, 1500, false));
}

TEST_CASE("Only time with the same count adds up, even at the limits")
{
    MatchWait wait;
    CHECK_FALSE(SaveDue(wait, 50, 0, false));
    CHECK_FALSE(SaveDue(wait, 51, 1500, false));
    CHECK(wait.pilots == 51);
    CHECK(wait.quiet == 0);
    CHECK_FALSE(SaveDue(wait, 51, 600, false));
    CHECK_FALSE(SaveDue(wait, 51, -200, false));
    CHECK(wait.quiet == 600);
    CHECK_FALSE(SaveDue(wait, 51, 800, false));
    CHECK(wait.quiet == 1400);
    CHECK(SaveDue(wait, 51, INT_MAX, false));
    CHECK(wait.quiet >= 0);
}

TEST_CASE("Leaving at once saves only once")
{
    for (int count : { 0, 7 })
    {
        MatchWait wait;
        CHECK(SaveDue(wait, count, 0, true));
        CHECK(wait.done);
        for (int i = 0; i < 10; ++i)
            CHECK_FALSE(SaveDue(wait, count + i / 5, 1500, true));
    }
}

TEST_CASE("Disabling saves leaves the wait alone and each match has its own wait")
{
    MatchWait wait;
    CHECK_FALSE(SaveDue(wait, 3, 1500, true, false));
    CHECK(wait.pilots == -1);
    CHECK(wait.quiet == 0);
    CHECK_FALSE(wait.done);
    CHECK(SaveDue(wait, 3, 1500, true));
    MatchWait next;
    CHECK(SaveDue(next, 3, 1500, true));
    CHECK_FALSE(SaveDue(wait, 3, 1500, true));
}

TEST_CASE("Plain and starred names give back the time, serial and star")
{
    CheckLeaf(c_utc, 4, false, "20261228201059007-004.hrm");
    CheckLeaf(c_utc, 999, true, "20261228201059007-999.star.hrm");
}

TEST_CASE("Serial numbers, dates and times must be in range")
{
    CHECK(MatchLeaf(c_utc, -1, false).empty());
    CHECK(MatchLeaf(c_utc, 1000, false).empty());
    CHECK_FALSE(CanSplit(c_utc + "--01.hrm"));
    CHECK_FALSE(CanSplit(c_utc + "-1000.hrm"));
    for (const char* utc : { "2026122820105900", "202612282010590070", "20261328201059007",
                             "20260229201059007", "20261228241059007", "20261228201060007" })
    {
        CAPTURE(utc);
        CHECK(MatchLeaf(utc, 4, false).empty());
        CHECK_FALSE(CanSplit(std::string(utc) + "-004.hrm"));
    }
    CheckLeaf("20280229201059007", 4, false, "20280229201059007-004.hrm");
}

TEST_CASE("Paths, extra suffixes, letters in numbers and uppercase extensions are rejected")
{
    CHECK_FALSE(CanSplit("a/" + c_utc + "-004.hrm"));
    CHECK_FALSE(CanSplit("a\\" + c_utc + "-004.hrm"));
    CHECK_FALSE(CanSplit("C:" + c_utc + "-004.hrm"));
    for (char ch : { '/', '\\', ':', 'x' })
    {
        std::string utc = c_utc;
        utc.back() = ch;
        CHECK(MatchLeaf(utc, 4, false).empty());
        CHECK_FALSE(CanSplit(utc + "-004.hrm"));
    }
    for (const char* suffix : { "-004.hrm.extra", "-004.hrm.tmp", "-004.tmp", "-0x4.hrm", "-004.HRM" })
    {
        CAPTURE(suffix);
        CHECK_FALSE(CanSplit(c_utc + suffix));
    }
}

TEST_SUITE_END();
