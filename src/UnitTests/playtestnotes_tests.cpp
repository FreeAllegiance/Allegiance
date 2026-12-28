// Three faults from a playtest: a way out of the game setup, a click on the map that moves a docked player to
// their base there, and only one thing that says a game is being joined. The rules are in src/Inc: gamesetupkey.h, mapclick.h and
// newscreens.h. The client calls them in WinTrek.cpp (OnGameSetupKey), sectormap.cpp (ChooseCluster) and introscreen.cpp (ShowsJoining).
#include "gamesetupkey.h"
#include "mapclick.h"
#include "newscreens.h"
#include "doctest/doctest.h"

namespace
{
  const int c_vkEscape = 0x1B;

  // Docked, with a base of ours in the sector that is clicked and nothing else going on
  DockedMapFacts BaseThere()
  {
    DockedMapFacts facts;
    facts.bBaseThere = true;
    facts.bConnected = true;
    return facts;
  }
}

TEST_SUITE("Leaving the game setup")
{
  TEST_CASE("Escape leaves it")
  {
    CHECK(LeavesGameSetup(true, c_vkEscape, true, false, false, false));
  }

  TEST_CASE("without the setup, Escape does what it did")
  {
    CHECK_FALSE(LeavesGameSetup(false, c_vkEscape, true, false, false, false));
  }

  TEST_CASE("one press counts once, and letting go doesn't count")
  {
    CHECK_FALSE(LeavesGameSetup(true, c_vkEscape, false, false, false, false));
  }

  TEST_CASE("no other key does, and not with Shift, Control or Alt")
  {
    for (int vk = 0; vk < 256; ++vk)
      CHECK(LeavesGameSetup(true, vk, true, false, false, false) == (vk == c_vkEscape));
    CHECK_FALSE(LeavesGameSetup(true, c_vkEscape, true, true, false, false));
    CHECK_FALSE(LeavesGameSetup(true, c_vkEscape, true, false, true, false));
    CHECK_FALSE(LeavesGameSetup(true, c_vkEscape, true, false, false, true));
  }
}

TEST_SUITE("A docked player's click on the map")
{
  TEST_CASE("a base of ours there: it moves us")
  {
    CHECK(GetDockedMapClick(BaseThere()) == DockedMapClick::Move);
  }

  TEST_CASE("no base of ours there, or our own sector: it looks, also during a move")
  {
    DockedMapFacts facts = BaseThere();
    facts.bBaseThere = false;
    CHECK(GetDockedMapClick(facts) == DockedMapClick::Look);
    facts.bLockedDown = true;
    CHECK(GetDockedMapClick(facts) == DockedMapClick::Look);
  }

  TEST_CASE("a second click during a move sends nothing")
  {
    DockedMapFacts facts = BaseThere();
    facts.bLockedDown = true;
    CHECK(GetDockedMapClick(facts) == DockedMapClick::Nothing);
  }

  TEST_CASE("where a move would be wrong or can't work, it only looks")
  {
    bool DockedMapFacts::* const reasons[] = {
      &DockedMapFacts::bAboard, &DockedMapFacts::bNoLivesLeft, &DockedMapFacts::bPickingRock, &DockedMapFacts::bInCommand,
    };
    for (bool DockedMapFacts::* reason : reasons) {
      DockedMapFacts facts = BaseThere();
      facts.*reason = true;
      CHECK(GetDockedMapClick(facts) == DockedMapClick::Look);
    }

    DockedMapFacts training = BaseThere();
    training.bConnected = false;
    CHECK(GetDockedMapClick(training) == DockedMapClick::Look);
  }

  TEST_CASE("the line under the hangar's map says what the click does")
  {
    CHECK(GetHangarMapHint(false, true, "", false) == "Click to move to this base");
    CHECK(GetHangarMapHint(false, true, "Bomber", false) == "This base can't keep your Bomber");
    CHECK(GetHangarMapHint(true, true, "", false) == "Click to move to this base"); // pointing at it comes first
    CHECK(GetHangarMapHint(true, false, "", false) == "Click it again to see it in Command");
    CHECK(GetHangarMapHint(false, false, "", false) == "Click your base to move there, any other to see it");
    CHECK(GetHangarMapHint(false, false, "", true) == "Click a sector to see it"); // no move from someone else's ship
  }
}

TEST_SUITE("A click on the map while our ship is in space")
{
  static FlightMapFacts InF3(bool bOwnSector)
  {
    FlightMapFacts facts;
    facts.bLooks = true;
    facts.bOwnSector = bOwnSector;
    return facts;
  }

  TEST_CASE("in F3 it shows the sector, or our own again")
  {
    CHECK(GetFlightMapClick(InF3(false)) == FlightMapClick::Look);
    CHECK(GetFlightMapClick(InF3(true)) == FlightMapClick::Home);
  }

  TEST_CASE("in the cockpit, and without the setting, it sends the ship there")
  {
    FlightMapFacts facts;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::Order);
    facts.bOwnSector = true;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::Nothing);
  }

  TEST_CASE("while ripcording it picks the goal in both, and nothing while we have no ship")
  {
    for (bool bLooks : { false, true })
      for (bool bOwnSector : { false, true }) {
        FlightMapFacts facts = InF3(bOwnSector);
        facts.bLooks = bLooks;
        facts.bRipcording = true;
        CHECK(GetFlightMapClick(facts) == FlightMapClick::Ripcord);
        facts.bAwake = false;
        CHECK(GetFlightMapClick(facts) == FlightMapClick::Nothing);
      }
  }

  TEST_CASE("where our team has found nothing yet: F3 shows it, but no ship is sent there and no ripcord goes there")
  {
    FlightMapFacts facts = InF3(false);
    facts.bNoWay = true;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::Look);
    facts.bRipcording = true;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::NoWay);
    facts.bLooks = false;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::NoWay);
    facts.bRipcording = false;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::NoWay);
    facts.bAwake = false;
    CHECK(GetFlightMapClick(facts) == FlightMapClick::Nothing);
  }

  TEST_CASE("the line says so before the click")
  {
    FlightMapLine line;
    line.facts = InF3(false);
    CHECK(GetFlightMapLine(line) == "Click a sector to look at it");
    line.strPointed = "Altair";
    CHECK(GetFlightMapLine(line) == "Click to look at Altair");
    line.facts.bNoWay = true;   // looking needs no way
    CHECK(GetFlightMapLine(line) == "Click to look at Altair");
    line.facts.bNoWay = false;
    line.strLooking = "Altair";
    CHECK(GetFlightMapLine(line) == "Looking at Altair");
    line.strPointed = "";
    CHECK(GetFlightMapLine(line) == "Looking at Altair. F3 goes to your ship");
    line.facts.bOwnSector = true;
    line.strPointed = "Vega";
    CHECK(GetFlightMapLine(line) == "Click to see your own sector");
    line.strLooking = "";
    CHECK(GetFlightMapLine(line) == "Your ship is here");
  }

  TEST_CASE("the line of a ripcord names where we come out")
  {
    FlightMapLine line;
    line.facts = InF3(false);
    line.facts.bRipcording = true;
    CHECK(GetFlightMapLine(line) == "Click where you want to come out");
    line.strPointed = "Altair";
    CHECK(GetFlightMapLine(line) == "Click to ripcord close to Altair");
    line.bRipcordThere = true;
    CHECK(GetFlightMapLine(line) == "Click to ripcord to Altair");
    line.facts.bNoWay = true;
    CHECK(GetFlightMapLine(line) == "Nobody knows the way to Altair yet");
    line.facts.bAwake = false;
    CHECK(GetFlightMapLine(line) == "");
  }
}

TEST_SUITE("What says that a game is being joined")
{
  TEST_CASE("the newer home screen, signed in, says it itself, so no box does")
  {
    CHECK(ScreenShowsJoining(true, true, true));
  }

  TEST_CASE("a box says it on the classic screens")
  {
    for (bool bSignedIn : { false, true })
      for (bool bJoining : { false, true })
        CHECK_FALSE(ScreenShowsJoining(false, bSignedIn, bJoining));
  }

  TEST_CASE("a box says it when the newer home screen doesn't: on the local network, or while its list shows")
  {
    CHECK_FALSE(ScreenShowsJoining(true, false, false));
    CHECK_FALSE(ScreenShowsJoining(true, false, true));
    CHECK_FALSE(ScreenShowsJoining(true, true, false));
  }
}
