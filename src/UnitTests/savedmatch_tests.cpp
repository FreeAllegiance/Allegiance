// The map and time on the results screen and the rows saved with them (src/Inc/savedmatch.h).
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

const std::string c_score =
    "HRMATCH\t1\n"
    "Brawl\t0\t3\t1\t2\t3\t\n"
    "Red Team\t1\t2\t3\t4\t1\n"
    "Blue\t5\t6\t7\t8\t0\n"
    "O'Brien\t0\t-5\t1\t2\t3\t1\t0\t0\n"
    "Blue Jay\t1\t40\t4\t5\t6\t0\t1\t0\n"
    "Orrery\t-1\t0\t7\t8\t9\t0\t0\t1\n"
    "END\n";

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

void RoundTrip(const SavedMatch& match)
{
    const std::string text = WriteMatch(match);
    CHECK_FALSE(text.empty());
    SavedMatch read;
    REQUIRE(ReadMatch(text, read));
    CheckScore(read, match);
}

void Reject(const std::string& text)
{
    SavedMatch old = Score();
    old.map = "Grid";
    old.seconds = 2480;
    old.teams[0].kills = 50;
    old.pilots[0].points = 99;
    SavedMatch match = old;
    CHECK_FALSE(ReadMatch(text, match));
    CheckScore(match, old);
}

std::string Change(const std::string& from, const std::string& to)
{
    std::string text = c_score;
    return text.replace(text.find(from), from.size(), to);
}

// Keep the counts and rows in step even when there are too many.
std::string Rows(int teams, int pilots)
{
    std::string text = "HRMATCH\t1\nGrid\t-1\t0\t0\t" + std::to_string(teams) + "\t" + std::to_string(pilots) + "\t\n";
    for (int i = 0; i < teams; ++i)
        text += "Red\t0\t0\t0\t0\t0\n";
    for (int i = 0; i < pilots; ++i)
        text += "Jay\t-1\t0\t0\t0\t0\t0\t0\t0\n";
    return text + "END\n";
}

}

TEST_SUITE_BEGIN("Saved match");

TEST_CASE("Map names and sizes")
{
    CHECK(MatchMap(0, 1, false, "") == "Single Ring, large");
    CHECK(MatchMap(2, 0, false, "") == "Pinwheel, small");
    CHECK(MatchMap(12, 2, false, "") == "Grid");
    CHECK(MatchMap(99, 0, false, "") == "Unknown map");
    CHECK(MatchMap(0, 1, true, "Wasp") == "Wasp");
    CHECK(MatchMap(0, 1, true, "") == "Custom map");
}

TEST_CASE("The caption shows the elapsed time when known")
{
    SavedMatch match = Score();
    match.seconds = 2480;
    CHECK(MatchCaption(match) == "Brawl, 41:20");
    CHECK(MatchCaption(match, false).empty());
    match.seconds = -1;
    CHECK(MatchCaption(match) == "Brawl");
}

TEST_CASE("The saved score keeps every field in order")
{
    CHECK(WriteMatch(Score()) == c_score);
    RoundTrip(Score());
}

TEST_CASE("Six teams and 512 pilots at the limits")
{
    SavedMatch match;
    match.map.assign(96, 'M');
    match.seconds = 604800;
    match.result = MatchResult::Won;
    const std::string name(64, 'N');
    match.teams.assign(6, MatchTeam{ name, 1000000, 1000000, 1000000, 1000000 });
    match.pilots.assign(512, MatchPilot{ name, 5, 100000000, 1000000, 1000000, 1000000 });
    match.pilots.back().points = -100000000;
    RoundTrip(match);
}

TEST_CASE("One team and no pilots")
{
    SavedMatch match;
    match.map = "Grid";
    match.teams.push_back({ "Red" });
    CHECK(WriteMatch(match) == Rows(1, 0));
    RoundTrip(match);
}

TEST_CASE("The number of rows and the pilot's team must be in range")
{
    for (int teams : { 0, 7 })
    {
        SavedMatch match;
        match.map = "Grid";
        match.teams.assign(teams, MatchTeam{ "Red" });
        CHECK(WriteMatch(match).empty());
        Reject(Rows(teams, 0));
    }
    SavedMatch match = Score();
    match.pilots.assign(513, MatchPilot{ "Jay" });
    CHECK(WriteMatch(match).empty());
    Reject(Rows(1, 513));

    match = Score();
    match.pilots[0].team = 2;
    CHECK(WriteMatch(match).empty());
    Reject(Change("O'Brien\t0", "O'Brien\t2"));
    match.pilots[0].team = -2;
    CHECK(WriteMatch(match).empty());
    Reject(Change("O'Brien\t0", "O'Brien\t-2"));
}

TEST_CASE("Map and names have byte limits and no control characters")
{
    for (const std::string& bad : std::vector<std::string>{ "", std::string(65, 'N'), "A\tB", std::string("A\0B", 3), "A\037B", "A\177B" })
    {
        SavedMatch match = Score();
        match.teams[0].name = bad;
        CHECK(WriteMatch(match).empty());
        Reject(Change("Red Team", bad));
        match = Score();
        match.pilots[0].name = bad;
        CHECK(WriteMatch(match).empty());
        Reject(Change("O'Brien", bad));
        match = Score();
        match.map = bad.size() == 65 ? std::string(97, 'M') : bad;
        CHECK(WriteMatch(match).empty());
        Reject(Change("Brawl", match.map));
    }
}

TEST_CASE("Times, results, flags and scores have limits")
{
    for (int seconds : { -2, 604801 })
    {
        SavedMatch match = Score();
        match.seconds = seconds;
        CHECK(WriteMatch(match).empty());
        Reject(Change("Brawl\t0", "Brawl\t" + std::to_string(seconds)));
    }
    SavedMatch match = Score();
    match.result = (MatchResult)4;
    CHECK(WriteMatch(match).empty());
    Reject(Change("Brawl\t0\t3", "Brawl\t0\t4"));
    Reject(Change("Brawl\t0\t3\t1", "Brawl\t0\t3\t2"));
    for (int kills : { -1, 1000001 })
    {
        match = Score();
        match.teams[0].kills = kills;
        CHECK(WriteMatch(match).empty());
        Reject(Change("Team\t1\t2\t3", "Team\t1\t2\t" + std::to_string(kills)));
        match = Score();
        match.pilots[0].kills = kills;
        CHECK(WriteMatch(match).empty());
        Reject(Change("-5\t1", "-5\t" + std::to_string(kills)));
    }
    for (int points : { -100000001, 100000001 })
    {
        match = Score();
        match.pilots[0].points = points;
        CHECK(WriteMatch(match).empty());
        Reject(Change("-5", std::to_string(points)));
    }
}

TEST_CASE("Numbers must be plain decimal integers")
{
    for (const char* bad : { "123456789012345678901234567890", "1x", "+1", " 1", "1 ", "01", "-01", "-0", "" })
        Reject(Change("-5", bad));
}

TEST_CASE("The version, fields, rows and end must be exact")
{
    Reject(Change("HRMATCH\t1", "HRMATCH\t2"));
    Reject(Change("Blue\t5\t6\t7\t8\t0\n", ""));
    Reject(Change("Blue\t5\t6", "Blue\t5"));
    Reject(Change("Blue\t5", "Blue\t5\t0"));
    Reject(Change("3\t\n", "3\n"));
    Reject(Change("END", "DONE"));
    Reject(c_score.substr(0, c_score.size() - 1));
    Reject(c_score + "x");
    CHECK(c_matchBytes == 262144);
    Reject(c_score + std::string(262145 - c_score.size(), 'x'));
}

TEST_CASE("A recording is ignored on read and left empty on write")
{
    Reject(Change("3\t\n", "3\t" + std::string(129, 'x') + "\n"));
    Reject(Change("3\t\n", "3\tx\177y\n"));
    for (const std::string& recording : std::vector<std::string>{ "../x.lua", "", std::string(128, 'x') })
    {
        SavedMatch match;
        REQUIRE(ReadMatch(Change("3\t\n", "3\t" + recording + "\n"), match));
        CheckScore(match, Score());
        CHECK(WriteMatch(match) == c_score);
    }
}

TEST_SUITE_END();
