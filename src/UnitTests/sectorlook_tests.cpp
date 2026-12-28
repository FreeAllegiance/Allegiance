// Looking at other sectors, the marks of ships that slipped out of sight, and how often a player may ask the team for something.
// The rules are in src/Inc/sectorlook.h. src/FedSrv/sectorlooks.cpp calls them on the server, and src/clintlib/sectorlook.cpp in the game.
#include "sectorlook.h"
#include "doctest/doctest.h"

namespace
{
  // Where a ship was, for these tests only a number
  typedef LostShips<int> Lost;

  // One time through all ships of the match: what the team sees of each, or c_iHidden
  const int c_iHidden = -1;
  void Pass(Lost& lost, const std::map<int, int>& ships, bool bStays = true)
  {
    lost.Begin();
    for (const auto& ship : ships)
    {
      if (ship.second == c_iHidden)
        lost.Hide(ship.first);
      else
        lost.See(ship.first, ship.second, bStays);
    }
    lost.End();
  }
}

TEST_SUITE("Other sectors: who may look")
{
  TEST_CASE("everyone on a team, at every sector there is, while the match runs")
  {
    SectorLookFacts facts;
    CHECK_FALSE(MayLookAtSector(facts));
    facts.bMatchRunning = facts.bOnTeam = facts.bSectorExists = true;
    CHECK(MayLookAtSector(facts));

    SectorLookFacts lobby = facts;
    lobby.bOnTeam = false;
    CHECK_FALSE(MayLookAtSector(lobby));
    SectorLookFacts nowhere = facts;
    nowhere.bSectorExists = false;
    CHECK_FALSE(MayLookAtSector(nowhere));
    SectorLookFacts over = facts;
    over.bMatchRunning = false;
    CHECK_FALSE(MayLookAtSector(over));
  }

  TEST_CASE("the maps and the keys have every sector from the first minute, also those that the team doesn't know")
  {
    SectorLookFacts facts;
    facts.bMatchRunning = facts.bOnTeam = facts.bSectorExists = true;
    CHECK(ShowsSectorOnMaps(true, facts, false));
    CHECK(ShowsSectorOnMaps(true, facts, true));
  }

  TEST_CASE("with \"Other sectors in F3\" off and in a lesson, only those that the team knows")
  {
    SectorLookFacts facts;
    facts.bMatchRunning = facts.bOnTeam = facts.bSectorExists = true;
    CHECK_FALSE(ShowsSectorOnMaps(false, facts, false));
    CHECK(ShowsSectorOnMaps(false, facts, true));
  }

  TEST_CASE("who may not look sees what the team knows, and no more")
  {
    SectorLookFacts lobby;
    lobby.bMatchRunning = lobby.bSectorExists = true;
    CHECK_FALSE(ShowsSectorOnMaps(true, lobby, false));
    CHECK(ShowsSectorOnMaps(true, lobby, true));
  }
}

TEST_SUITE("Other sectors: what a team sees")
{
  static TeamSightFacts Sight(bool bOwn, bool bAllied, bool bMatchShares, bool bSees)
  {
    TeamSightFacts facts;
    facts.bOwn = bOwn;
    facts.bAllied = bAllied;
    facts.bMatchShares = bMatchShares;
    facts.bSees = bSees;
    return facts;
  }

  TEST_CASE("with its own radar, whatever the match shares")
  {
    CHECK(SeesForTeam(Sight(true, true, false, true)));
    CHECK(SeesForTeam(Sight(true, true, true, true)));
    CHECK(SeesForTeam(Sight(true, false, false, true)));
    CHECK_FALSE(SeesForTeam(Sight(true, true, true, false)));
  }

  TEST_CASE("with an ally's radar, if the match shares it")
  {
    CHECK(SeesForTeam(Sight(false, true, true, true)));
    CHECK_FALSE(SeesForTeam(Sight(false, true, true, false)));
  }

  TEST_CASE("not with an ally's radar if the match doesn't share it")
  {
    CHECK_FALSE(SeesForTeam(Sight(false, true, false, true)));
    CHECK_FALSE(SharesSight(Sight(false, true, false, true)));
  }

  TEST_CASE("never with another team's radar")
  {
    CHECK_FALSE(SeesForTeam(Sight(false, false, true, true)));
    CHECK_FALSE(SeesForTeam(Sight(false, false, false, true)));
    CHECK_FALSE(SharesSight(Sight(false, false, true, true)));
  }
}

TEST_SUITE("Other sectors: how long a mark shows")
{
  TEST_CASE("30 seconds with radar there")
  {
    CHECK(ShowsShipMark(true, 0.0f));
    CHECK(ShowsShipMark(true, 29.9f));
    CHECK_FALSE(ShowsShipMark(true, 30.0f));
    CHECK_FALSE(ShowsShipMark(true, 600.0f));
  }

  TEST_CASE("however old without, so it comes back when the last radar goes, and hides again when radar returns")
  {
    CHECK(ShowsShipMark(false, 0.0f));
    CHECK(ShowsShipMark(false, 600.0f));
    CHECK_FALSE(ShowsShipMark(true, 600.0f));
    CHECK(ShowsShipMark(false, 601.0f));
  }
}

TEST_SUITE("Other sectors: marks of lost ships")
{
  TEST_CASE("a ship that slips out of sight leaves a mark where it was last seen")
  {
    Lost lost;
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, 110}});
    CHECK(lost.TakeNews().empty());
    Pass(lost, {{7, c_iHidden}});
    const std::vector<Lost::News> news = lost.TakeNews();
    REQUIRE(news.size() == 1);
    CHECK(news[0].bCame);
    CHECK(news[0].mark.shipID == 7);
    CHECK(news[0].mark.sight == 110);
    Pass(lost, {{7, c_iHidden}});
    CHECK(lost.TakeNews().empty()); // told once
    CHECK(lost.GetMarks().size() == 1);
  }

  TEST_CASE("a ship that jumps out of sight leaves its mark where it was last seen")
  {
    Lost lost;
    CHECK(lost.GetSeen(7) == nullptr);
    Pass(lost, {{7, 100}});
    REQUIRE(lost.GetSeen(7) != nullptr);
    const float distance = float(5000 - *lost.GetSeen(7));
    CHECK(ShipJumped(distance * distance)); // so the server works out anew who sees it, and nobody does
    Pass(lost, {{7, c_iHidden}});
    CHECK(lost.GetSeen(7) == nullptr);
    REQUIRE(lost.GetMarks().size() == 1);
    CHECK(lost.GetMarks()[0].sight == 100);
  }

  TEST_CASE("a ship that flies doesn't jump, however fast it is")
  {
    for (float speed : {0.0f, 100.0f, 399.0f})
    {
      const float distance = speed * c_msLookUpdate / 1000.0f;
      CHECK_FALSE(ShipJumped(distance * distance));
    }
    CHECK(ShipJumped(150.0f * 150.0f));
  }

  TEST_CASE("a ship that was never seen leaves none")
  {
    Lost lost;
    Pass(lost, {{7, c_iHidden}});
    Pass(lost, {});
    CHECK(lost.TakeNews().empty());
    CHECK(lost.GetMarks().empty());
  }

  TEST_CASE("it goes for good once the ship is seen again, wherever that is")
  {
    Lost lost;
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, c_iHidden}});
    const int id = lost.TakeNews().at(0).mark.id;
    Pass(lost, {{7, 200}});
    const std::vector<Lost::News> news = lost.TakeNews();
    REQUIRE(news.size() == 1);
    CHECK_FALSE(news[0].bCame);
    CHECK(news[0].mark.id == id);
    CHECK(lost.GetMarks().empty());

    Pass(lost, {{7, c_iHidden}});
    const std::vector<Lost::News> again = lost.TakeNews();
    REQUIRE(again.size() == 1);
    CHECK(again[0].mark.sight == 200);
    CHECK(again[0].mark.id != id);
  }

  TEST_CASE("none for a ship that docks or is destroyed in sight")
  {
    Lost lost;
    Pass(lost, {{7, 100}, {8, 300}});
    lost.Leave(7, true);
    Pass(lost, {{7, c_iHidden}, {8, 300}});
    CHECK(lost.TakeNews().empty());
    CHECK(lost.GetMarks().empty());
  }

  TEST_CASE("the mark stays if it docks or is destroyed out of sight, as the team doesn't know")
  {
    Lost lost;
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, c_iHidden}});
    lost.TakeNews();
    lost.Leave(7, false);
    Pass(lost, {{7, c_iHidden}});
    CHECK(lost.TakeNews().empty());
    CHECK(lost.GetMarks().size() == 1);
  }

  TEST_CASE("a drone that is gone from the match keeps its mark, but not its number")
  {
    Lost lost;
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, c_iHidden}});
    lost.TakeNews();
    Pass(lost, {});
    std::vector<Lost::Mark> marks = lost.GetMarks();
    REQUIRE(marks.size() == 1);
    CHECK(marks[0].shipID == -1);
    CHECK(marks[0].sight == 100);
    CHECK(lost.TakeNews().size() == 2); // the old one went, and came without a number

    // the next ship with that number is another one
    Pass(lost, {{7, 500}});
    CHECK(lost.TakeNews().empty());
    CHECK(lost.GetMarks().size() == 1);
  }

  TEST_CASE("a player who left takes the mark along, and so does a ship that went in sight")
  {
    Lost lost;
    Pass(lost, {{7, 100}}, false);
    Pass(lost, {{7, c_iHidden}}, false);
    Pass(lost, {}, false);
    CHECK(lost.GetMarks().empty());

    Pass(lost, {{8, 100}});
    Pass(lost, {});
    CHECK(lost.GetMarks().empty());
  }

  TEST_CASE("a new match starts without marks, and its marks have new numbers")
  {
    Lost lost;
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, c_iHidden}});
    const int id = lost.TakeNews().at(0).mark.id;
    lost.Clear();
    CHECK(lost.GetMarks().empty());
    Pass(lost, {{7, c_iHidden}});
    CHECK(lost.TakeNews().empty());
    Pass(lost, {{7, 100}});
    Pass(lost, {{7, c_iHidden}});
    CHECK(lost.TakeNews().at(0).mark.id != id);
  }

  TEST_CASE("the marks of ships that are gone don't pile up without end")
  {
    Lost lost;
    for (int i = 0; i < 200; i++)
    {
      Pass(lost, {{i, i}});
      Pass(lost, {{i, c_iHidden}});
      Pass(lost, {});
    }
    const std::vector<Lost::Mark> marks = lost.GetMarks();
    CHECK(marks.size() == 50);
    CHECK(marks.back().sight == 199); // the newest ones are kept
  }
}

TEST_SUITE("Other sectors: which ships stay when the game stops showing a sector")
{
  // Sectors: 1 is where we fly, 2 is where we look, 3 is another one. 0 is a base, so we fly nowhere, and we look nowhere
  static bool Stays(bool bOurs, int sectorShip, int sectorFly, int sectorLook)
  {
    ShipStaysFacts facts;
    facts.bOurs = bOurs;
    facts.bWhereWeFly = sectorShip != 0 && sectorShip == sectorFly;
    facts.bWhereWeLook = sectorShip != 0 && sectorShip == sectorLook;
    return ShipStays(facts);
  }

  TEST_CASE("in flight, neither our ship nor those around us ever go")
  {
    for (int sectorLook = 0; sectorLook <= 3; sectorLook++)
    {
      CHECK(Stays(true, 1, 1, sectorLook));
      CHECK(Stays(false, 1, 1, sectorLook));
    }
  }

  TEST_CASE("the ships of the sector that we look at stay, those of the one before go")
  {
    CHECK(Stays(false, 2, 1, 2));
    CHECK_FALSE(Stays(false, 3, 1, 2));
    CHECK_FALSE(Stays(false, 2, 1, 0)); // the look is over
  }

  TEST_CASE("in a base")
  {
    CHECK(Stays(true, 0, 0, 2));
    CHECK(Stays(false, 2, 0, 2));       // we docked while we looked there
    CHECK_FALSE(Stays(false, 1, 0, 2)); // the sector that we flew in
    CHECK_FALSE(Stays(false, 1, 0, 0));
  }
}

TEST_SUITE("Which target an order may name")
{
  TEST_CASE("one of the team, or one that the team or the player's own ship sees")
  {
    CHECK_FALSE(MayOrderTo(OrderTargetFacts()));

    OrderTargetFacts ours, seen, near_;
    ours.bOurs = true;       // a ship in a base isn't seen by any radar
    seen.bTeamSees = true;
    near_.bShipSees = true;  // the server works out what the team sees only a few times a second
    CHECK(MayOrderTo(ours));
    CHECK(MayOrderTo(seen));
    CHECK(MayOrderTo(near_));
  }

  TEST_CASE("a waypoint only if a ship of the team has it in an order")
  {
    OrderTargetFacts waypoint;
    waypoint.bWaypoint = true;
    CHECK_FALSE(MayOrderTo(waypoint));
    waypoint.bOurs = waypoint.bTeamSees = waypoint.bShipSees = true;
    CHECK_FALSE(MayOrderTo(waypoint));
    waypoint.bTeamUses = true;
    CHECK(MayOrderTo(waypoint));
  }
}

TEST_SUITE("Other sectors: how often a player may ask")
{
  TEST_CASE("looks: the first at once, then two a second, and the newest waits half a second at most")
  {
    AskLimit limit(c_cLookMost, c_msLookLimit);
    int cAnswered = 0;
    unsigned int msLast = 0;
    for (unsigned int ms = 0; ms < 10000; ms += c_msLookUpdate) // a new one before each update of the server
    {
      if (!limit.Allow(ms))
        continue;
      CHECK(ms - msLast <= 500);
      msLast = ms;
      cAnswered++;
      CHECK((ms != 0 || cAnswered == 1));
    }
    CHECK(cAnswered == 20);
    CHECK(limit.Allow(60000)); // after a while without any, at once again
    CHECK_FALSE(limit.Allow(60000 + c_msLookUpdate));
    CHECK(limit.Allow(60000 + c_msLookUpdate * 2));
  }

  TEST_CASE("three \"look here\" in ten seconds")
  {
    AskLimit limit(c_cLookHereMost, c_msLookHereLimit);
    CHECK(limit.Allow(1000));
    CHECK(limit.Allow(1100));
    CHECK(limit.Allow(5000));
    CHECK_FALSE(limit.Allow(5001));
    CHECK_FALSE(limit.Allow(10999));
    CHECK(limit.Allow(11000)); // the first one is ten seconds ago
    CHECK_FALSE(limit.Allow(11001));
    CHECK(limit.Allow(11100));
  }

  TEST_CASE("a try that's too early doesn't make the wait longer")
  {
    AskLimit limit(c_cAskProbeMost, c_msAskProbeLimit);
    CHECK(limit.Allow(0));
    for (unsigned int ms = 1; ms < 10000; ms += 500)
      CHECK_FALSE(limit.Allow(ms));
    CHECK(limit.Allow(10000));
  }

  TEST_CASE("when the clock starts again at 0")
  {
    AskLimit limit(1, 10000);
    CHECK(limit.Allow(0xFFFFFF00u));
    CHECK_FALSE(limit.Allow(100));
    CHECK(limit.Allow(10000));
  }
}
