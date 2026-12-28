// Finding saved matches and keeping the selected row (src/Inc/matchfind.h).
#include "doctest/doctest.h"
#include "matchfind.h"

TEST_SUITE_BEGIN("Find saved matches");

TEST_CASE("All shows every result, Won and Lost each show just their own")
{
    SavedMatch match;
    for (MatchResult result : { MatchResult::Won, MatchResult::Lost, MatchResult::Draw, MatchResult::Other })
    {
        match.result = result;
        CHECK(MatchFits(match, false, MatchFilter::All, ""));
        CHECK(MatchFits(match, false, MatchFilter::Won, "") == (result == MatchResult::Won));
        CHECK(MatchFits(match, false, MatchFilter::Lost, "") == (result == MatchResult::Lost));
        CHECK(MatchFits(match, false, MatchFilter::Starred, "missing", false));
    }
}

TEST_CASE("Starred shows a starred draw and hides an unstarred win")
{
    SavedMatch match;
    match.result = MatchResult::Draw;
    CHECK(MatchFits(match, true, MatchFilter::Starred, ""));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::Starred, ""));
    match.result = MatchResult::Won;
    CHECK_FALSE(MatchFits(match, false, MatchFilter::Starred, ""));
}

TEST_CASE("Find part of a map or pilot name, ignoring case, but skip teams and points")
{
    SavedMatch match;
    match.map = "Single Ring, large";
    match.teams.resize(1);
    match.teams[0].name = "Falcons";
    MatchPilot pilot;
    pilot.name = "Kestrel";
    match.pilots.resize(51, pilot);
    match.pilots[50].name = "Marlow";
    match.pilots[50].points = 412;
    CHECK(MatchFits(match, false, MatchFilter::All, "RiNg"));
    CHECK(MatchFits(match, false, MatchFilter::All, "LOW"));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::All, "Falcons"));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::All, "412"));
}

TEST_CASE("The tab and the search must both match")
{
    SavedMatch match;
    match.map = "Single Ring, large";
    match.result = MatchResult::Won;
    CHECK(MatchFits(match, false, MatchFilter::Won, "Ring"));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::Lost, "Ring"));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::Won, "Snowflake"));
}

TEST_CASE("Dots and stars are literal characters")
{
    SavedMatch match;
    match.map = "axxb";
    CHECK_FALSE(MatchFits(match, false, MatchFilter::All, "."));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::All, "a*b"));
    match.map = "a*b.map";
    CHECK(MatchFits(match, false, MatchFilter::All, "."));
    CHECK(MatchFits(match, false, MatchFilter::All, "a*b"));
}

TEST_CASE("A search longer than 64 bytes cannot match even the same map name")
{
    SavedMatch match;
    match.map = std::string(65, 'x');
    CHECK(MatchFits(match, false, MatchFilter::All, std::string(64, 'x')));
    CHECK_FALSE(MatchFits(match, false, MatchFilter::All, match.map));
    CHECK(MatchFits(match, false, MatchFilter::All, match.map, false));
}

TEST_CASE("Every printable ASCII character appends to the search")
{
    for (int ch = 32; ch <= 126; ++ch)
    {
        std::string query = "A";
        REQUIRE(EditMatchQuery(query, ch));
        CHECK(query == std::string("A") + (char)ch);
    }
}

TEST_CASE("Typing stops at 64 bytes and Backspace removes one byte")
{
    CHECK(c_matchQuery == 64);
    std::string query(63, 'a');
    CHECK(EditMatchQuery(query, 'b'));
    CHECK(query == std::string(63, 'a') + "b");
    CHECK_FALSE(EditMatchQuery(query, 'c'));
    CHECK(query == std::string(63, 'a') + "b");
    CHECK(EditMatchQuery(query, 8));
    CHECK(query == std::string(63, 'a'));
}

TEST_CASE("Ignored keys and Backspace on an empty search make no change")
{
    std::string query;
    CHECK_FALSE(EditMatchQuery(query, 8));
    CHECK(query.empty());
    query = "Ring";
    for (int ch : { 0, 9, 13, 27, 127, 255 })
    {
        CHECK_FALSE(EditMatchQuery(query, ch));
        CHECK(query == "Ring");
    }
}

TEST_CASE("Keep the selected match if present, otherwise pick the first if there is one")
{
    const std::vector<std::string> keys = { "A", "B", "C" };
    CHECK(PickMatch(keys, "B") == 1);
    CHECK(PickMatch(keys, "D") == 0);
    CHECK(PickMatch({}, "B") == -1);
}

TEST_SUITE_END();
