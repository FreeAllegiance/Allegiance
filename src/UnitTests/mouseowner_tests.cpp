// Who has the mouse in the cockpit, on the map and while we look at a sector.
#include "lookcontrols.h"
#include "doctest/doctest.h"

#include <initializer_list>

static MouseFacts Cockpit()
{
  MouseFacts facts;
  facts.bFlying = true;
  facts.bFlightView = true;
  return facts;
}

static const LookSharing c_vAll[] = { lookAsToday, lookKeysFly, lookHoldForMap, lookHandOver };
static const LookSharing c_vNew[] = { lookKeysFly, lookHoldForMap, lookHandOver };

TEST_SUITE("Mouse owner")
{
  TEST_CASE("into a look and back to the cockpit")
  {
    LookControls look;
    MouseFacts facts = Cockpit();
    look.SetMouseIsStick(true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    CHECK(CanMapHaveMouse(look));
    look.Start(lookHandOver, false, true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    look.Stop();
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
  }

  TEST_CASE("as F3 always was, the key changes nothing")
  {
    LookControls look;
    MouseFacts facts;
    facts.bFlying = true;
    facts.bMapView = true;
    look.Start(lookAsToday, false, true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    look.SetKey(true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    look.SetKey(false);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
  }

  TEST_CASE("way 1: the keys fly and a press hands the mouse over until the next press")
  {
    LookControls look;
    MouseFacts facts;
    facts.bFlying = true;
    facts.bMapView = true;
    look.Start(lookKeysFly, false, true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    look.SetKey(true);
    CHECK_FALSE(CanMapHaveMouse(look));
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    look.SetKey(false);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    look.SetKey(true);
    CHECK(CanMapHaveMouse(look));
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
  }

  TEST_CASE("way 2: the map has the mouse only while the key is held")
  {
    LookControls look;
    look.Start(lookHoldForMap, true, true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
    look.SetKey(true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    look.SetKey(true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    look.SetKey(false);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
  }

  TEST_CASE("way 3: with the ship large the first press gives the mouse to the map")
  {
    LookControls look;
    look.Start(lookHandOver, true, true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
    look.SetKey(true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    look.SetKey(false);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    look.SetKey(true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
  }

  TEST_CASE("the large and small pictures change places")
  {
    LookControls look;
    look.Start(lookHandOver, false, true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    look.Start(lookHandOver, true, true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
    look.Start(lookHandOver, false, true);
    CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
  }

  TEST_CASE("side by side, a player who flies by mouse starts with the ship")
  {
    for (LookSharing sharing : c_vNew)
    {
      LookControls look;
      look.Start(sharing, false, true, true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
      look.SetKey(true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
      look.SetKey(false);
      if (sharing != lookHoldForMap)
        look.SetKey(true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
    }
  }

  TEST_CASE("side by side without flying by mouse, the map has it until the player hands it over")
  {
    for (LookSharing sharing : { lookKeysFly, lookHandOver })
    {
      LookControls look;
      look.Start(sharing, false, false, true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
      look.SetKey(true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Ship);
      look.SetKey(false);
      look.SetKey(true);
      CHECK(GetMouseOwner(look, Cockpit()) == MouseOwner::Map);
    }
  }

  TEST_CASE("a menu opens and closes while the mouse flies the ship")
  {
    LookControls look;
    MouseFacts facts = Cockpit();
    look.SetMouseIsStick(true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    facts.bMenu = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Window);
    facts.bMenu = false;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
  }

  TEST_CASE("Game setup takes the mouse from the map and gives it back")
  {
    LookControls look;
    MouseFacts facts;
    facts.bMapView = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    facts.bGameSetup = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Window);
    facts.bGameSetup = false;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
  }

  TEST_CASE("a panel takes the mouse from the ship until it closes")
  {
    LookControls look;
    MouseFacts facts = Cockpit();
    look.SetMouseIsStick(true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    facts.bPanel = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Window);
    facts.bPanel = false;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
  }

  TEST_CASE("our window goes to the back and comes forward after a hand over")
  {
    LookControls look;
    MouseFacts facts = Cockpit();
    look.Start(lookHandOver, false, true, true);
    look.SetKey(true);
    look.SetKey(false);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
    facts.bActive = false;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Window);
    facts.bActive = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
  }

  TEST_CASE("docking stops steering and F3 still works in the base")
  {
    LookControls look;
    MouseFacts facts = Cockpit();
    look.SetMouseIsStick(true);
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Ship);
    facts.bFlying = false;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Window);
    facts.bFlightView = false;
    facts.bMapView = true;
    CHECK(GetMouseOwner(look, facts) == MouseOwner::Map);
  }

  TEST_CASE("every combination agrees with the old rule for steering and the pointer")
  {
    for (LookSharing sharing : c_vAll)
    for (bool bShipLarge : { false, true })
    for (bool bHalves : { false, true })
    for (bool bMouseIsStick : { false, true })
    for (bool bHanded : { false, true })
    for (bool bLooking : { false, true })
    {
      LookControls look;
      look.Start(sharing, bShipLarge, bMouseIsStick, bHalves);
      look.SetKey(bHanded);
      if (!bLooking)
        look.Stop();

      CAPTURE(sharing);
      CAPTURE(bShipLarge);
      CAPTURE(bHalves);
      CAPTURE(bMouseIsStick);
      CAPTURE(bHanded);
      CAPTURE(bLooking);
      const bool bCanMap = look.DoesMouseMoveMap() == look.IsLooking();
      CHECK(CanMapHaveMouse(look) == bCanMap);
      for (int bits = 0; bits < 128; ++bits)
      {
        MouseFacts facts;
        facts.bActive = (bits & 1) != 0;
        facts.bMenu = (bits & 2) != 0;
        facts.bGameSetup = (bits & 4) != 0;
        facts.bFlying = (bits & 8) != 0;
        facts.bFlightView = (bits & 16) != 0;
        facts.bPanel = (bits & 32) != 0;
        facts.bMapView = (bits & 64) != 0;
        CAPTURE(bits);

        const bool bShip = look.DoesMouseSteer() && facts.bActive && !facts.bMenu && !facts.bGameSetup &&
                           facts.bFlying && (facts.bFlightView || look.IsSharing()) && !facts.bPanel;
        const bool bMap = !bShip && facts.bActive && !facts.bMenu && !facts.bGameSetup && !facts.bPanel &&
                          bCanMap && (facts.bMapView || look.DoesMouseMoveMap());
        const MouseOwner owner = GetMouseOwner(look, facts);
        CHECK((owner == MouseOwner::Ship) == bShip);
        CHECK(owner == (bShip ? MouseOwner::Ship : bMap ? MouseOwner::Map : MouseOwner::Window));
      }
    }
  }
}
