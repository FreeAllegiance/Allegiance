// The bases that a docked player can move to: only those that they can launch a ship from. The rules are in src/Inc/launchrules.h, and
// the maps and the Teleport list call them (src/WinTrek/teleportpane.cpp).
#include "launchrules.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("Launch rules")
{
  // ChooseBaseShips(bHasHangar, bKeepsOwn, bSellsOne, bSellsOneInBudget)

  TEST_CASE("a base that keeps our ship is the best, whatever it sells")
  {
    CHECK(ChooseBaseShips(true, true, false, false) == BaseShips::OwnShip);
    CHECK(ChooseBaseShips(true, true, true, true) == BaseShips::OwnShip);
  }

  TEST_CASE("any other ship that we can pay for is enough")
  {
    CHECK(ChooseBaseShips(true, false, true, true) == BaseShips::OtherShip);
  }

  TEST_CASE("without one, it says whether money would help")
  {
    CHECK(ChooseBaseShips(true, false, true, false) == BaseShips::TooExpensive);
    CHECK(ChooseBaseShips(true, false, false, false) == BaseShips::NoShips);
  }

  TEST_CASE("nothing starts from a base without a hangar")
  {
    CHECK(ChooseBaseShips(false, true, true, true) == BaseShips::NoHangar);
    CHECK(ChooseBaseShips(false, false, false, false) == BaseShips::NoHangar);
  }

  // CanLaunch, GetNoLaunchText and GetNoLaunchNote

  TEST_CASE("there is a reason exactly where we can't launch")
  {
    for (BaseShips ships : { BaseShips::OwnShip, BaseShips::OtherShip, BaseShips::TooExpensive, BaseShips::NoShips, BaseShips::NoHangar })
    {
      CAPTURE((int)ships);
      CHECK(CanLaunch(ships) == (ships == BaseShips::OwnShip || ships == BaseShips::OtherShip));
      CHECK(GetNoLaunchText(ships, "Outpost").empty() == CanLaunch(ships));
      CHECK(std::string(GetNoLaunchNote(ships)).empty() == CanLaunch(ships));
      CHECK(GetNoLaunchText(ships, "Outpost").size() <= 42);    // the room under the map
      CHECK(std::string(GetNoLaunchHereText(ships)).empty() == CanLaunch(ships));
      CHECK(std::string(GetNoLaunchHereText(ships)).size() <= 30);  // and on the Launch button
    }
    CHECK(GetNoLaunchText(BaseShips::NoShips, "Refinery") == "Refinery has no ship for you");
    CHECK(GetNoLaunchText(BaseShips::TooExpensive, "Shipyard") == "You can't afford a ship at Shipyard");
    CHECK(GetNoLaunchText(BaseShips::NoHangar, "Refinery") == "No ship can launch from Refinery");
  }

  // GetBaseNote

  TEST_CASE("in the Teleport list, only a base that keeps our ship has no note, and without a ship there is none to lose")
  {
    CHECK(std::string(GetBaseNote(BaseShips::OwnShip, true)) == "");
    CHECK(std::string(GetBaseNote(BaseShips::OtherShip, true)) == "(can't keep your ship)");
    CHECK(std::string(GetBaseNote(BaseShips::OtherShip, false)) == "");
    for (BaseShips ships : { BaseShips::TooExpensive, BaseShips::NoShips, BaseShips::NoHangar })
    {
      CAPTURE((int)ships);
      CHECK(std::string(GetBaseNote(ships, true)) == GetNoLaunchNote(ships));
      CHECK(std::string(GetBaseNote(ships, false)) == GetNoLaunchNote(ships));
    }
  }

  // FindBestBase(bases)

  TEST_CASE("of several bases in a sector, one that we can launch from counts, and first one that keeps our ship")
  {
    CHECK(FindBestBase({}) == -1);
    CHECK(FindBestBase({ BaseShips::NoHangar, BaseShips::OtherShip }) == 1);
    CHECK(FindBestBase({ BaseShips::NoShips, BaseShips::OtherShip, BaseShips::OwnShip }) == 2);
    CHECK(FindBestBase({ BaseShips::OwnShip, BaseShips::OwnShip }) == 0);
    CHECK(FindBestBase({ BaseShips::NoHangar, BaseShips::TooExpensive, BaseShips::NoShips }) == 1);
  }
}
