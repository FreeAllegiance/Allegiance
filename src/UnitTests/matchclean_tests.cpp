// Cleaning names and scores before saving a match (src/Inc/savedmatch.h).
#include "doctest/doctest.h"
#include "savedmatch.h"

namespace
{

SavedMatch Score()
{
    SavedMatch match;
    match.map = "Brawl";
    match.seconds = 0;
    match.result = MatchResult::Draw;
    match.ejects = true;
    match.teams = { { "Red Team", 1, 2, 3, 4, true }, { "Blue", 5, 6, 7, 8, false } };
    match.pilots = {
        { "O'Brien", 0, -5, 1, 2, 3, true, false, false },
        { "Blue Jay", 1, 40, 4, 5, 6, false, true, false },
        { "Orrery", -1, 0, 7, 8, 9, false, false, true }
    };
    return match;
}

void CheckScore(const SavedMatch& match, const SavedMatch& expected)
{
    CHECK(match.map == expected.map);
    CHECK(match.seconds == expected.seconds);
    CHECK(match.result == expected.result);
    CHECK(match.ejects == expected.ejects);
    REQUIRE(match.teams.size() == expected.teams.size());
    for (size_t i = 0; i < match.teams.size(); ++i)
    {
        const MatchTeam& a = match.teams[i];
        const MatchTeam& b = expected.teams[i];
        CHECK(a.name == b.name);
        CHECK(a.taken == b.taken);
        CHECK(a.destroyed == b.destroyed);
        CHECK(a.kills == b.kills);
        CHECK(a.deaths == b.deaths);
        CHECK(a.mine == b.mine);
    }
    REQUIRE(match.pilots.size() == expected.pilots.size());
    for (size_t i = 0; i < match.pilots.size(); ++i)
    {
        const MatchPilot& a = match.pilots[i];
        const MatchPilot& b = expected.pilots[i];
        CHECK(a.name == b.name);
        CHECK(a.team == b.team);
        CHECK(a.points == b.points);
        CHECK(a.kills == b.kills);
        CHECK(a.assists == b.assists);
        CHECK(a.losses == b.losses);
        CHECK(a.mine == b.mine);
        CHECK(a.leader == b.leader);
        CHECK(a.pink == b.pink);
    }
}

void CheckClean(const SavedMatch& match, const SavedMatch& expected)
{
    const SavedMatch clean = CleanMatch(match);
    CheckScore(clean, expected);
    const std::string text = WriteMatch(clean);
    REQUIRE_FALSE(text.empty());
    CHECK(text.size() <= c_matchBytes);
    SavedMatch read;
    REQUIRE(ReadMatch(text, read));
    CheckScore(read, clean);
}

void CheckRefused(const SavedMatch& match)
{
    const SavedMatch clean = CleanMatch(match);
    CheckScore(clean, match);
    CHECK(WriteMatch(clean).empty());
}

}

TEST_SUITE_BEGIN("Clean saved match");

TEST_CASE("Each control character becomes one space and only the ends are trimmed")
{
    CHECK(c_bCleanMatch);
    std::string name = "  A";
    for (int i = 0; i < 32; ++i)
        name += (char)i;
    name += "\177B\r\nC\t ";
    SavedMatch match = Score();
    match.map = match.teams[0].name = match.pilots[0].name = name;
    SavedMatch expected = Score();
    const std::string clean = "A" + std::string(33, ' ') + "B  C";
    expected.map = expected.teams[0].name = expected.pilots[0].name = clean;
    CheckClean(match, expected);
}

TEST_CASE("Trim before cutting the map at 96 and names at 64")
{
    SavedMatch expected = Score();
    expected.map.assign(96, 'M');
    expected.teams[0].name.assign(64, 'T');
    expected.pilots[0].name.assign(64, 'P');
    CheckClean(expected, expected);

    SavedMatch match = expected;
    match.map += "x";
    match.teams[0].name += "x";
    match.pilots[0].name += "x";
    CheckClean(match, expected);

    match.map = "  " + match.map;
    match.teams[0].name = "\t " + match.teams[0].name;
    match.pilots[0].name = "  " + match.pilots[0].name;
    CheckClean(match, expected);
}

TEST_CASE("Remove spaces left at the cut")
{
    SavedMatch expected = Score();
    expected.map.assign(94, 'M');
    expected.teams[1].name.assign(63, 'T');
    expected.pilots[1].name.assign(62, 'P');
    SavedMatch match = expected;
    match.map += "  x";
    match.teams[1].name += " x";
    match.pilots[1].name += " \tx";
    CheckClean(match, expected);
}

TEST_CASE("Empty names get stand-ins in team order")
{
    SavedMatch match = Score();
    match.map = " \r\n ";
    match.teams.assign(6, MatchTeam{});
    match.pilots[0].name = "\t\t";
    match.pilots[1].name.clear();
    SavedMatch expected = match;
    expected.map = "Unknown map";
    for (int i = 0; i < 6; ++i)
        expected.teams[i].name = "Team " + std::to_string(i + 1);
    expected.pilots[0].name = expected.pilots[1].name = "Unknown pilot";
    CheckClean(match, expected);

    match.map.clear();
    match.teams[3].name = " \t ";
    CheckClean(match, expected);
}

TEST_CASE("Scores stop at both limits and flags stay with their rows")
{
    SavedMatch match = Score();
    match.seconds = 2480;
    match.result = MatchResult::Lost;
    match.teams[0] = { "", -1, 1000001, -1, 1000001, true };
    match.teams[1] = { "Blue", 1000001, -1, 1000001, -1, false };
    match.pilots[0] = { "A\tB", 0, -100000001, -1, 1000001, -1, true, false, false };
    match.pilots[1] = { "Jay", 1, 100000001, 1000001, -1, 1000001, false, true, false };
    SavedMatch expected = match;
    expected.teams[0] = { "Team 1", 0, 1000000, 0, 1000000, true };
    expected.teams[1] = { "Blue", 1000000, 0, 1000000, 0, false };
    expected.pilots[0] = { "A B", 0, -100000000, 0, 1000000, 0, true, false, false };
    expected.pilots[1] = { "Jay", 1, 100000000, 1000000, 0, 1000000, false, true, false };
    CheckClean(match, expected);
    CheckClean(expected, expected);
}

TEST_CASE("Only pilots outside the team range lose their team")
{
    SavedMatch match = Score();
    match.pilots.push_back({ "Low", -2 });
    match.pilots.push_back({ "High", 2 });
    SavedMatch expected = match;
    expected.pilots[3].team = expected.pilots[4].team = -1;
    CheckClean(match, expected);
}

TEST_CASE("Bad row counts, times and results still prevent a save")
{
    for (int teams : { 0, 7 })
    {
        SavedMatch match = Score();
        match.teams.assign(teams, MatchTeam{ "Red" });
        match.pilots.clear();
        CheckRefused(match);
    }
    SavedMatch match = Score();
    match.pilots.assign(513, MatchPilot{ "Jay" });
    CheckRefused(match);

    for (int seconds : { -2, 604801 })
    {
        match = Score();
        match.seconds = seconds;
        CheckRefused(match);
    }
    match = Score();
    match.result = (MatchResult)4;
    CheckRefused(match);
}

TEST_CASE("Cleaning switched off leaves even a bad score alone")
{
    SavedMatch match = Score();
    match.map = " Grid\n";
    match.teams[0] = { "", -1, 1000001, -2, -3, true };
    match.pilots[1] = { std::string(65, 'P'), 2, 100000001, -1, -2, -3, false, true, false };
    const SavedMatch expected = match;
    CheckScore(CleanMatch(match, false), expected);
}

TEST_CASE("A good score keeps high bytes and spaces inside names")
{
    SavedMatch match = Score();
    match.map = "\200Grid\377";
    match.teams[0].name = "Red  \201Team";
    match.pilots[1].name = "\376Jay";
    REQUIRE_FALSE(WriteMatch(match).empty());
    CheckClean(match, match);

    SavedMatch padded = match;
    padded.map = " " + match.map;
    padded.teams[0].name += " ";
    padded.pilots[1].name = " " + match.pilots[1].name + " ";
    REQUIRE_FALSE(WriteMatch(padded).empty());
    CheckClean(padded, match);
}

TEST_CASE("Clean scores write and read back at both row limits")
{
    SavedMatch match;
    match.teams.push_back({ "" });
    SavedMatch expected = match;
    expected.map = "Unknown map";
    expected.teams[0].name = "Team 1";
    CheckClean(match, expected);

    match.seconds = 604800;
    match.result = MatchResult::Won;
    match.map.assign(97, 'M');
    match.teams.assign(6, MatchTeam{ std::string(65, 'T') });
    match.pilots.assign(512, MatchPilot{ std::string(65, 'P'), 5 });
    match.pilots.back().team = 6;
    expected = match;
    expected.map.assign(96, 'M');
    for (MatchTeam& team : expected.teams)
        team.name.assign(64, 'T');
    for (MatchPilot& pilot : expected.pilots)
        pilot.name.assign(64, 'P');
    expected.pilots.back().team = -1;
    CheckClean(match, expected);
}

TEST_SUITE_END();
