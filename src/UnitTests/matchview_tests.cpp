// The saved results screen (src/Inc/matchview.h).
#include "doctest/doctest.h"
#include "matchview.h"

TEST_SUITE_BEGIN("Saved results");

TEST_CASE("The four match outcomes")
{
    CHECK(MatchOutcome(MatchResult::Other) == "Finished");
    CHECK(MatchOutcome(MatchResult::Won) == "Won");
    CHECK(MatchOutcome(MatchResult::Lost) == "Lost");
    CHECK(MatchOutcome(MatchResult::Draw) == "Draw");
}

TEST_CASE("Pilots with more points come first even when I am last")
{
    SavedMatch match;
    match.pilots.resize(4);
    match.pilots[0].points = 5;
    match.pilots[1].points = 12;
    match.pilots[2].points = 12;
    match.pilots[3].points = -1;
    CHECK(MatchPilotOrder(match) == std::vector<int>{ 1, 2, 0, 3 });
    match.pilots[3].mine = true;
    CHECK(MatchPilotOrder(match) == std::vector<int>{ 1, 2, 0, 3 });
}

TEST_CASE("Teams with more kills come first and my team stays last in a tie")
{
    SavedMatch match;
    match.teams.resize(3);
    match.teams[0].kills = 2;
    match.teams[1].kills = 6;
    match.teams[2].kills = 2;
    CHECK(MatchTeamOrder(match) == std::vector<int>{ 1, 0, 2 });
    match.teams[2].mine = true;
    CHECK(MatchTeamOrder(match) == std::vector<int>{ 1, 0, 2 });
}

TEST_CASE("No pilots and no teams give empty lists")
{
    SavedMatch match;
    CHECK(MatchPilotOrder(match).empty());
    CHECK(MatchTeamOrder(match).empty());
}

TEST_CASE("A single pilot has index zero")
{
    SavedMatch match;
    match.pilots.resize(1);
    CHECK(MatchPilotOrder(match) == std::vector<int>{ 0 });
}

TEST_CASE("512 pilots with equal points keep their order and the saved match stays unchanged")
{
    SavedMatch match;
    match.map = "Single Ring";
    match.teams.resize(1);
    match.teams[0].name = "Blue";
    std::vector<int> expected;
    for (int i = 0; i < 512; ++i)
    {
        MatchPilot pilot;
        pilot.name = "Pilot " + std::to_string(i);
        pilot.team = 0;
        pilot.points = 12;
        match.pilots.push_back(pilot);
        expected.push_back(i);
    }
    const std::string before = WriteMatch(match);
    REQUIRE_FALSE(before.empty());
    CHECK(MatchPilotOrder(match) == expected);
    CHECK(WriteMatch(match) == before);
}

TEST_CASE("Open match appears only after a successful save and when enabled")
{
    CHECK(MatchOpenLabel(true) == "Open match");
    CHECK(MatchOpenLabel(true, false).empty());
    CHECK(MatchOpenLabel(false).empty());
    CHECK(MatchOpenLabel(false, false).empty());
}

TEST_SUITE_END();
