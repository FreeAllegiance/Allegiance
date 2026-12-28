// The team screen and game setup in the new look. The rules are in src/Inc/setuprules.h, and src/WinTrek/setupscreen.cpp calls them.
#include "gamesetupkey.h"
#include "setupplace.h"
#include "setuprules.h"
#include "doctest/doctest.h"

static SetupTeam Team(int cPlayers, bool bReady = true, bool bCommander = true, int rank = 10)
{
  SetupTeam team;
  team.cPlayers = cPlayers;
  team.bReady = bReady;
  team.bCommander = bCommander;
  team.rank = rank;
  return team;
}

static SetupFacts Facts(std::vector<SetupTeam> teams)
{
  SetupFacts facts;
  facts.teams = teams;
  for (const SetupTeam& team : teams)
    facts.cPlayers += team.cPlayers;
  facts.maxPerTeam = 5;
  facts.maxImbalance = 1;
  return facts;
}

static std::vector<bool> Done(const SetupFacts& facts)
{
  std::vector<bool> done;
  for (const SetupCheck& check : GetSetupChecks(facts))
    done.push_back(check.bDone);
  return done;
}

static std::string Value(const SetupFacts& facts, int check)
{
  return GetSetupChecks(facts)[check].strValue;
}

TEST_CASE("Game setup: five checks, all done when nothing keeps the game from starting")
{
  const SetupFacts facts = Facts({ Team(3), Team(2) });
  const std::vector<SetupCheck> checks = GetSetupChecks(facts);
  REQUIRE(checks.size() == c_cSetupChecks);
  CHECK(checks[0].strLabel == "Players");
  CHECK(checks[4].strLabel == "Ready");
  CHECK(Done(facts) == std::vector<bool>{ true, true, true, true, true });
  CHECK(GetSetupChecksTitle(checks) == "Ready to start: 5 of 5");
}

TEST_CASE("Game setup: the checks say what is open")
{
  SetupFacts facts = Facts({ Team(3), Team(0, false, false) });
  facts.minPerTeam = 2;
  CHECK(Done(facts) == std::vector<bool>{ false, false, false, true, false });
  CHECK(Value(facts, 0) == "3, needs 4");
  CHECK(Value(facts, 1) == "Not balanced");
  CHECK(Value(facts, 2) == "1 of 2 teams");
  CHECK(Value(facts, 4) == "1 of 2 teams");

  // enough of them, but not on each team
  facts = Facts({ Team(4), Team(1) });
  facts.minPerTeam = 2;
  CHECK(Value(facts, 0) == "Too few on a team");
  facts = Facts({ Team(6), Team(5) });
  CHECK(Value(facts, 0) == "Too many on a team");
  CHECK(Value(Facts({ Team(1, false, false), Team(1, false, false) }), 2) == "Nobody yet");
  CHECK(Value(Facts({ Team(1), Team(1), Team(1) }), 2) == "All 3 teams");
}

TEST_CASE("Game setup: by rank, the ranks have to be near each other and not the numbers")
{
  SetupFacts facts = Facts({ Team(4, true, true, 20), Team(1, true, true, 12) });
  facts.maxImbalance = 0x7ffe;
  facts.bByRank = true;
  facts.rankThreshold = 8;
  CHECK(Done(facts)[1]);
  facts.rankThreshold = 7;
  CHECK_FALSE(Done(facts)[1]);

  CHECK(GetSetupRankThreshold(1, 0, 0) == 1);
  CHECK(GetSetupRankThreshold(10, 20, 4) == 11); // an average of 5: 25 / 15 is 1
}

TEST_CASE("Game setup: after a waiting room the server makes the teams")
{
  SetupFacts facts = Facts({ Team(1, false), Team(0, false, false) });
  facts.bWaitingRoom = true;
  facts.cPlayers = 5;
  CHECK(Done(facts) == std::vector<bool>{ true, true, true, true, true });
  CHECK(Value(facts, 1) == "Made at the start");
  CHECK(Value(facts, 2) == "1 of 2 teams");
  CHECK(Value(facts, 4) == "Asked at the start");

  facts.bReadyCheck = true;
  facts.cReady = 3;
  CHECK(Value(facts, 4) == "3 of 5");
  CHECK_FALSE(Done(facts)[4]);
  facts.cReady = 5;
  CHECK(Done(facts)[4]);

  facts.minPerTeam = 3;
  CHECK(Value(facts, 0) == "5, needs 6");
  CHECK_FALSE(Done(facts)[0]);
  facts.teams[0].bCommander = false;
  CHECK(Value(facts, 2) == "The highest ranks");
}

TEST_CASE("Game setup: alone or with one team, every check is done")
{
  SetupFacts facts = Facts({ Team(1, false), Team(0, false, false) });
  CHECK(Done(facts) == std::vector<bool>{ true, true, true, true, true });
  CHECK(Value(facts, 0) == "1");
  CHECK(Value(facts, 4) == "Not needed");

  facts = Facts({ Team(4, false) });
  facts.minPerTeam = 5;
  CHECK(Done(facts) == std::vector<bool>{ true, true, true, true, true });

  facts.bWaitingRoom = true;
  CHECK(Done(facts)[0]);
}

TEST_CASE("Game setup: random factions are fine")
{
  SetupFacts facts = Facts({ Team(1), Team(1) });
  CHECK(Value(facts, 3) == "All chosen");
  facts.teams[0].bRandomFaction = true;
  CHECK(Value(facts, 3) == "1 random");
  facts.teams[1].bRandomFaction = true;
  CHECK(Value(facts, 3) == "All random");
  CHECK(Done(facts)[3]);
}

TEST_CASE("Game setup: how a button looks")
{
  CHECK(GetSetupButton(false, true, true) == SetupButton::Hidden);
  CHECK(GetSetupButton(true, false) == SetupButton::Disabled);
  CHECK(GetSetupButton(true, true) == SetupButton::Enabled);
  CHECK(GetSetupButton(true, false, true) == SetupButton::DisabledOn);
  CHECK(GetSetupButton(true, true, true) == SetupButton::EnabledOn);
  CHECK(CanPress(SetupButton::EnabledOn));
  CHECK_FALSE(CanPress(SetupButton::DisabledOn));
  CHECK_FALSE(CanPress(SetupButton::Hidden));
}

TEST_CASE("Game setup: the cards of a row have room for the largest team in it")
{
  CHECK(GetSetupColumns(2) == 2);
  CHECK(GetSetupColumns(3) == 3);
  CHECK(GetSetupColumns(4) == 2);
  CHECK(GetSetupColumns(6) == 3);

  const std::vector<SetupPlace> places = PlaceSetupCards({ 2, 7, 0, 5, 1 }, 4);
  REQUIRE(places.size() == 5);
  CHECK(places[2].column == 2);
  CHECK(places[2].cLines == 7);
  CHECK(places[3].column == 0);
  CHECK(places[3].row == 1);
  CHECK(places[3].cLines == 5);
  CHECK(places[3].cLinesAbove == 7);
  CHECK(PlaceSetupCards({ 0, 0 }, 4)[1].cLines == 4);
  CHECK(PlaceSetupCards({}, 4).empty());
}

TEST_CASE("Game setup: the line over the teams")
{
  SetupNewsFacts facts;
  CHECK(GetSetupNews(facts).strText == "Pick a team below to play");
  CHECK(GetSetupNews(facts).strNo.empty());

  facts.bOnTeam = true;
  facts.strOurTeam = "Red";
  CHECK(GetSetupNews(facts).strText == "You are on Red");

  facts.strWaitsFor = "Blue";
  CHECK(GetSetupNews(facts).strNo == "Cancel");
  facts.strWaitsFor = "";

  facts.bCommander = true;
  CHECK(GetSetupNews(facts).strText == "You command Red");
  facts.strAsker = "Nova";
  facts.cAsking = 1;
  CHECK(GetSetupNews(facts).strText == "Nova wants to join Red");
  CHECK(GetSetupNews(facts).strYes == "Accept");
  CHECK(GetSetupNews(facts).strNo == "Reject");
  facts.cAsking = 3;
  CHECK(GetSetupNews(facts).strText == "Nova and 2 more want to join Red");
}

TEST_CASE("Game setup: the line over the teams in a waiting room")
{
  SetupNewsFacts facts;
  facts.bWaitingRoom = true;
  CHECK(GetSetupNews(facts).strNo.empty());
  facts.strPicked = "Red";
  CHECK(GetSetupNews(facts).strText == "You picked Red");
  CHECK(GetSetupNews(facts).strNo == "Any team");
  facts.strFriend = "Nova";
  CHECK(GetSetupNews(facts).strText == "You will play on the same team as Nova");
}

TEST_CASE("Game setup: times")
{
  CHECK(GetSetupTime(1) == "1 second");
  CHECK(GetSetupTime(42) == "42 seconds");
  CHECK(GetSetupTime(65) == "1:05");
  CHECK(GetSetupTime(130) == "2:10");
}

TEST_CASE("Game setup: a list that is too long for a menu goes on in the next one")
{
  CHECK_FALSE(GetSetupPage(18, 0, 18).bMore);
  CHECK(GetSetupPage(18, 0, 18).count == 18);
  CHECK(GetSetupPage(40, 1, 18).first == 18);
  CHECK(GetSetupPage(40, 2, 18).count == 4);
  CHECK(GetSetupPage(40, 2, 18).bMore);
  CHECK(GetSetupPage(40, 3, 18).first == 0); // after the last comes the first
  CHECK(GetSetupPage(0, 0, 18).count == 0);
  CHECK(GetSetupPageOf(20, 18) == 1);
  CHECK(GetSetupPageOf(-1, 18) == 0);
}

TEST_CASE("Game setup: the owner picks the smallest team, up to what the server allows on one")
{
  typedef std::vector<int> Sizes;
  CHECK(GetSmallestTeams(8, 1) == Sizes{ 1, 2, 3, 4, 5, 6, 8 });
  CHECK(GetSmallestTeams(3, 3) == Sizes{ 1, 2, 3 });
  CHECK(GetSmallestTeams(1, 1) == Sizes{ 1 });
  // what a server started with is there too, so the list always has the one that is set
  CHECK(GetSmallestTeams(12, 7) == Sizes{ 1, 2, 3, 4, 5, 6, 7, 8, 10, 12 });
  CHECK(GetSmallestTeams(7, 7) == Sizes{ 1, 2, 3, 4, 5, 6, 7 });
  // but never more than fit on a team
  CHECK(GetSmallestTeams(4, 9) == Sizes{ 1, 2, 3, 4 });
  // all of them fit in one menu, which has 18 lines
  CHECK(GetSmallestTeams(100, 7).size() == 18);
}

TEST_CASE("Game setup: a save keeps the smallest team only where the owner can change it")
{
  CHECK(GetSmallestTeam(10, 100, true) == 10);
  CHECK(GetSmallestTeam(10, 8, true) == 8);     // more teams, and less room on each
  CHECK(GetSmallestTeam(0, 100, true) == 1);
  // with the old screens a game left at "10 to 100" can be started by two players after the next save
  CHECK(GetSmallestTeam(10, 100, false) == 1);
  CHECK(GetSmallestTeam(1, 100, false) == 1);
}

TEST_CASE("Game setup: how far settings of their own are from the nearest game type")
{
  const std::vector<std::vector<float>> types = { { 1, 0, 100 }, { 0, 1, 0 } };
  CHECK(FindNearestType({ 1, 0, 50 }, types) == 0);
  CHECK(FindNearestType({ 0, 1, 50 }, types) == 1);
  CHECK(FindNearestType({ 5, 5, 5 }, types) == 0); // the first of those that are as near
  CHECK(FindNearestType({ 1 }, {}) == -1);
  CHECK(CountDifferences({ 1, 0, 50 }, types[0]) == 1);
  CHECK(GetDifferencesText(0, "Conquest") == "Conquest's own settings are unchanged"); // others may have changed
  CHECK(GetDifferencesText(1, "Conquest") == "1 setting differs from Conquest");
  CHECK(GetDifferencesText(3, "Conquest") == "3 settings differ from Conquest");
}

TEST_CASE("Game setup says when the player changed features")
{
  CHECK(GetDifferencesText(0, "Conquest", false) == "Conquest's own settings are unchanged");
  CHECK(GetDifferencesText(1, "Conquest", false) == "1 setting differs from Conquest");
  CHECK(GetDifferencesText(3, "Conquest", false) == "3 settings differ from Conquest");
  CHECK(GetDifferencesText(0, "Conquest", true) == "Conquest's own settings, with changed features");
  CHECK(GetDifferencesText(1, "Conquest", true) == "1 setting differs from Conquest, and changed features");
  CHECK(GetDifferencesText(3, "Conquest", true) == "3 settings differ from Conquest, and changed features");
}

TEST_CASE("Game setup in the hangar: the sector has a place of its own beside the panel")
{
    const float sizes[][2] = { { 1024, 768 }, { 1280, 1024 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 }, { 3440, 1440 } };
    for (const auto& size : sizes) {
        const float width = size[0], height = size[1];
        CAPTURE(width);
        const SpaceBesideSetup space = GetSpaceBesideSetup(width, height);
        const bool bNarrow = width < height * 1.5f;
        const float scale = std::min(width / (bNarrow ? 1024.0f : 1366.0f), height / 768.0f);
        CHECK(space.left > 0.0f);
        CHECK(space.top > 150.0f * scale);              // under the base's state
        CHECK(space.right - space.left > width * 0.3f);
        CHECK(space.bottom - space.top > height * 0.4f);
        CHECK(space.bottom < height - 240.0f * scale);  // over the chat and Launch
        // the panel is as wide as in the scripts
        CHECK(width - space.right == doctest::Approx((bNarrow ? 698.0f : 872.0f) * scale));
    }
}

TEST_CASE("Game setup in the hangar: which keys end typing the name")
{
    CHECK(EndsSetupTyping(0x0D, true));     // Enter
    CHECK(EndsSetupTyping(0x09, true));     // Tab
    CHECK(EndsSetupTyping(0x1B, true));     // Escape, and only the next one closes the panel
    CHECK_FALSE(EndsSetupTyping(0x0D, false));
    CHECK_FALSE(EndsSetupTyping('A', true));
    CHECK_FALSE(EndsSetupTyping(' ', true));
    CHECK_FALSE(EndsSetupTyping(0x08, true));
}
