// The panels over the newer screens in base: the teams panel (its rules are in src/Inc/teamsrules.h, and src/WinTrek/teamspanel.cpp calls
// them), what Escape closes, and what the loot line says (both in src/Inc/hangarrules.h).
#include "hangarrules.h"
#include "teamsrules.h"
#include "doctest/doctest.h"

static TeamsRow Player(int id, const char* szName, int rank = 1, int cKills = 0, int money = 0)
{
  TeamsRow row;
  row.id = id;
  row.strName = szName;
  row.rank = rank;
  row.cKills = cKills;
  row.money = money;
  return row;
}

static TeamsRow Drone(int id, const char* szName)
{
  TeamsRow row = Player(id, szName, -1, 0, -1);
  row.bHuman = false;
  return row;
}

static std::vector<int> Sorted(std::vector<TeamsRow> rows, TeamsSort sort, bool bReversed = false)
{
  SortTeamsRows(rows, sort, bReversed);
  std::vector<int> ids;
  for (const TeamsRow& row : rows)
    ids.push_back(row.id);
  return ids;
}

TEST_SUITE("Teams panel")
{
  TEST_CASE("by name: whoever asks to join, then the commander, the other players and the drones")
  {
    std::vector<TeamsRow> rows = { Drone(1, ".Miner1"), Player(2, "raven"), Player(3, "Wisp"), Player(4, "Kestrel"), Player(5, "Zed") };
    rows[2].bCommander = true;
    rows[4].bAsking = true;
    CHECK(Sorted(rows, TeamsSort::Name) == std::vector<int>({ 5, 3, 4, 2, 1 }));
    CHECK(Sorted(rows, TeamsSort::Name, true) == std::vector<int>({ 5, 3, 2, 4, 1 }));
  }

  TEST_CASE("the best rank, the most kills and the most money come first, and drones stay last")
  {
    const std::vector<TeamsRow> rows = { Drone(1, ".Miner1"), Player(2, "Raven", 3, 9, 100), Player(3, "Wisp", 12, 2, 50), Player(4, "Mako", 7, 5, 9000) };
    CHECK(Sorted(rows, TeamsSort::Rank) == std::vector<int>({ 3, 4, 2, 1 }));
    CHECK(Sorted(rows, TeamsSort::Kills) == std::vector<int>({ 2, 4, 3, 1 }));
    CHECK(Sorted(rows, TeamsSort::Money) == std::vector<int>({ 4, 2, 3, 1 }));
    CHECK(Sorted(rows, TeamsSort::Money, true) == std::vector<int>({ 3, 2, 4, 1 }));
  }

  TEST_CASE("the same number of kills: fewer deaths come first, and then the name decides")
  {
    std::vector<TeamsRow> rows = { Player(1, "Wisp", 1, 4), Player(2, "Raven", 1, 4), Player(3, "Mako", 1, 4) };
    rows[2].cDeaths = 3;
    CHECK(Sorted(rows, TeamsSort::Kills) == std::vector<int>({ 2, 1, 3 }));
  }

  TEST_CASE("the ship, the place and the wing sort by their words, whatever the letters' case")
  {
    std::vector<TeamsRow> rows = { Player(1, "A"), Player(2, "B"), Player(3, "C") };
    rows[0].strShip = "scout"; rows[1].strShip = "Bomber"; rows[2].strShip = "Fighter";
    rows[0].strPlace = "Vega"; rows[1].strPlace = "altair"; rows[2].strPlace = "Deneb";
    rows[0].strWing = "attack"; rows[1].strWing = "search"; rows[2].strWing = "command";
    CHECK(Sorted(rows, TeamsSort::Ship) == std::vector<int>({ 2, 3, 1 }));
    CHECK(Sorted(rows, TeamsSort::Place) == std::vector<int>({ 2, 3, 1 }));
    CHECK(Sorted(rows, TeamsSort::Wing) == std::vector<int>({ 1, 3, 2 }));
  }

  TEST_CASE("a change of money or place keeps the row, and another person or a new commander doesn't")
  {
    const TeamsRow row = Player(1, "Raven");
    TeamsRow other = row;
    other.money = 5000;
    other.strPlace = "Altair";
    CHECK(row.IsSamePerson(other));
    CHECK_FALSE(row == other);
    other.bCommander = true;
    CHECK_FALSE(row.IsSamePerson(other));
    CHECK_FALSE(row.IsSamePerson(Player(2, "Raven")));
  }

  TEST_CASE("the second line")
  {
    CHECK(GetTeamsState(false, false, "", PayGoes::Nowhere, "") == "");
    CHECK(GetTeamsState(false, false, "Attack Outpost", PayGoes::Nowhere, "") == "Attack Outpost");
    CHECK(GetTeamsState(true, false, "", PayGoes::FromUsToThem, "") == "Commander \xB7 Gets your pay");
    CHECK(GetTeamsState(false, false, "", PayGoes::FromThemToUs, "") == "Gives you their pay");
    CHECK(GetTeamsState(false, false, "", PayGoes::ToSomebodyElse, "Mako") == "Gives their pay to Mako");
    CHECK(GetTeamsState(false, true, "Attack Outpost", PayGoes::Nowhere, "") == "Asks to join your team");
  }

  TEST_CASE("the number of players under a team's name")
  {
    CHECK(GetTeamsCount(0, 0, false) == "0 players");
    CHECK(GetTeamsCount(1, 0, false) == "1 player");
    CHECK(GetTeamsCount(3, 0, true) == "3 players \xB7 ally");
    CHECK(GetTeamsCount(3, 1, false) == "3 players \xB7 1 wants in");
    CHECK(GetTeamsCount(3, 2, false) == "3 players \xB7 2 want in");
  }

  TEST_CASE("the list of our team shows when the chosen one is gone")
  {
    CHECK(GetShownTeam(1, 0, { 0, 1, 2 }) == 1);
    CHECK(GetShownTeam(3, 0, { 0, 1, 2 }) == 0);
    CHECK(GetShownTeam(-1, 0, { 0, 1, -1 }) == -1); // nobody's team
  }
}

TEST_SUITE("Escape in base")
{
  TEST_CASE("the newer screens close a panel first, then a list, and then open the menu")
  {
    CHECK(GetBaseEscape(true, true, true) == BaseEscape::ClosePane);
    CHECK(GetBaseEscape(true, true, false) == BaseEscape::ClosePane);
    CHECK(GetBaseEscape(true, false, true) == BaseEscape::CloseList);
    CHECK(GetBaseEscape(true, false, false) == BaseEscape::OpenMenu);
  }

  TEST_CASE("the classic screens open the menu at once")
  {
    CHECK(GetBaseEscape(false, false, false) == BaseEscape::OpenMenu);
    CHECK(GetBaseEscape(false, true, false) == BaseEscape::OpenMenu);
    CHECK(GetBaseEscape(false, true, true) == BaseEscape::OpenMenu);
  }

  TEST_CASE("the command view closes the large map first, then the list of wings, and then opens the menu")
  {
    bool bMap = true, bWings = true;
    const auto fnPress = [&]() {
      const BaseEscape escape = GetFlightEscape(true, true, false, bMap, bWings);
      if (escape == BaseEscape::ClosePane)
        bMap = false;
      else if (escape == BaseEscape::CloseList)
        bWings = false;
      return escape;
    };
    CHECK(fnPress() == BaseEscape::ClosePane);
    CHECK(bWings);
    CHECK(fnPress() == BaseEscape::CloseList);
    CHECK(fnPress() == BaseEscape::OpenMenu);
  }

  TEST_CASE("the older styles, the other views and a game setup screen leave the list of wings out")
  {
    CHECK(GetFlightEscape(false, true, false, true, true) == BaseEscape::OpenMenu);
    CHECK(GetFlightEscape(true, false, false, true, true) == BaseEscape::OpenMenu);
    CHECK(GetFlightEscape(true, true, true, true, true) == BaseEscape::OpenMenu);
  }
}

TEST_SUITE("Who has the cash that was brought home")
{
  TEST_CASE("a commander has it because of that, whatever the setting says")
  {
    CHECK(std::string(GetLootOwnerText(true, true, true)) == "Yours, as commander");
    CHECK(std::string(GetLootOwnerText(true, true, false)) == "It's yours");
    CHECK(std::string(GetLootOwnerText(true, false, false)) == "Given to your commander");
  }

  TEST_CASE("without any there is no line")
  {
    CHECK(std::string(GetLootOwnerText(false, true, true)) == "");
    CHECK(std::string(GetLootOwnerText(false, false, false)) == "");
  }
}
