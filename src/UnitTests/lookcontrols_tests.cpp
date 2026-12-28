// Who has the mouse and the keys while you look at a sector: the ship or the map. The three ways are on "Helium Run, your new ideas".
#include "lookcontrols.h"
#include "doctest/doctest.h"

#include <string>

static LookControls Look(LookSharing sharing, bool bShipLarge = false, bool bMouseIsStick = false)
{
  LookControls controls;
  controls.Start(sharing, bShipLarge, bMouseIsStick);
  return controls;
}

static void Press(LookControls& controls)
{
  controls.SetKey(true);
  controls.SetKey(false);
}

static void CheckOrderChangesNothing(LookControls& controls)
{
  const LookControls before = controls;
  CHECK_FALSE(controls.GiveMapTheMouse());
  CHECK(controls.IsLooking() == before.IsLooking());
  CHECK(controls.GetSharing() == before.GetSharing());
  CHECK(controls.IsShipLarge() == before.IsShipLarge());
  CHECK(controls.IsHalves() == before.IsHalves());
  CHECK(controls.PictureClicks() == before.PictureClicks());
  CHECK(controls.HasBorrowedPointer() == before.HasBorrowedPointer());
  CHECK(controls.IsChoosingView() == before.IsChoosingView());
  CHECK(controls.GetMouse() == before.GetMouse());
  CHECK(controls.GetKeys() == before.GetKeys());
  CHECK(controls.DoesMouseSteer() == before.DoesMouseSteer());
  CHECK(controls.DoesMouseMoveMap() == before.DoesMouseMoveMap());
}

static void CheckMapHasMouse(const LookControls& controls)
{
  CHECK(controls.GetMouse() == LookOwner::Map);
  CHECK_FALSE(controls.HasBorrowedPointer());
  CHECK(controls.DoesMouseMoveMap());
  CHECK_FALSE(controls.DoesMouseSteer());
}

static void CheckOrderGivesMapTheMouse(LookControls& controls, bool bMouseIsStick = false)
{
  const bool holdForMap = controls.GetSharing() == lookHoldForMap;
  if (!controls.PictureClicks())
    REQUIRE(controls.DoesMouseSteer());
  const bool steersOnReturn = !controls.PictureClicks() || bMouseIsStick || (!holdForMap && !controls.IsShipLarge());
  CHECK(controls.GiveMapTheMouse());
  CheckMapHasMouse(controls);
  controls.SetKey(true);
  if (holdForMap)
  {
    CheckMapHasMouse(controls);
    controls.SetKey(false);
    CheckMapHasMouse(controls);
    CHECK(controls.HandOver());
  }
  CHECK(controls.GetMouse() == LookOwner::Ship);
  CHECK(controls.DoesMouseSteer() == steersOnReturn);
  CHECK(controls.DoesMouseMoveMap() == !steersOnReturn);
}

static const LookSharing c_vAll[] = { lookAsToday, lookKeysFly, lookHoldForMap, lookHandOver };
static const LookSharing c_vNew[] = { lookKeysFly, lookHoldForMap, lookHandOver };

TEST_SUITE("Look controls")
{
  TEST_CASE("without a look, the ship has everything and the mouse is as the player set it")
  {
    LookControls controls;
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK_FALSE(controls.DoesMouseMoveMap());
    CHECK_FALSE(controls.DoesMouseSteer());
    controls.SetMouseIsStick(true);
    CHECK(controls.DoesMouseSteer());
    CHECK_FALSE(controls.SetKey(true));
    CHECK(std::string(controls.GetHint()).empty());
  }

  TEST_CASE("off, F3 is as it always was")
  {
    LookControls controls = Look(lookAsToday, false, true);
    CHECK(controls.GetOwner(LookKey::Turn) == LookOwner::Map);
    CHECK(controls.GetOwner(LookKey::Slide) == LookOwner::Map);
    CHECK(controls.GetOwner(LookKey::Zoom) == LookOwner::Map);
    CHECK(controls.GetOwner(LookKey::Fly) == LookOwner::Ship);
    CHECK(controls.GetJoystickOwner(LookKey::Slide) == LookOwner::Map);
    CHECK_FALSE(controls.DoesMouseSteer());
    CHECK(controls.DoesMouseMoveMap());
    CHECK_FALSE(controls.HasEdge());
    CHECK_FALSE(controls.IsSharing());
    Press(controls);
    CHECK(controls.GetMouse() == LookOwner::Map);
  }

  TEST_CASE("weapons, throttle and booster are always the ship's")
  {
    for (LookSharing sharing : c_vAll)
    {
      LookControls controls = Look(sharing);
      CHECK(controls.GetOwner(LookKey::Fly) == LookOwner::Ship);
      controls.SetKey(true);
      CHECK(controls.GetOwner(LookKey::Fly) == LookOwner::Ship);
      CHECK(controls.GetJoystickOwner(LookKey::Fly) == LookOwner::Ship);
    }
  }

  TEST_CASE("a joystick always flies")
  {
    for (LookSharing sharing : c_vNew)
    {
      for (bool bShipLarge : { false, true })
      {
        LookControls controls = Look(sharing, bShipLarge);
        for (int press = 0; press < 3; ++press)
        {
          for (LookKey key : { LookKey::Turn, LookKey::Slide, LookKey::Zoom, LookKey::Fly })
            CHECK(controls.GetJoystickOwner(key) == LookOwner::Ship);
          Press(controls);
        }
      }
    }
  }

  TEST_CASE("way 1: the keys always fly, and one key hands the mouse over and back")
  {
    LookControls controls = Look(lookKeysFly);
    CHECK(controls.GetMouse() == LookOwner::Map);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK(controls.DoesMouseMoveMap());

    CHECK(controls.SetKey(true));
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK(controls.DoesMouseSteer());
    CHECK_FALSE(controls.DoesMouseMoveMap());
    CHECK_FALSE(controls.SetKey(false));        // letting go changes nothing
    CHECK(controls.GetMouse() == LookOwner::Ship);

    CHECK(controls.SetKey(true));
    CHECK(controls.GetMouse() == LookOwner::Map);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK_FALSE(controls.HasEdge());
  }

  TEST_CASE("way 2: everything flies, and the mouse has the map only while the key is held")
  {
    LookControls controls = Look(lookHoldForMap, false, true);
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.DoesMouseSteer());

    CHECK(controls.SetKey(true));
    CHECK_FALSE(controls.SetKey(true));         // still held
    CHECK(controls.GetMouse() == LookOwner::Map);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK_FALSE(controls.DoesMouseSteer());
    CHECK(controls.DoesMouseMoveMap());

    CHECK(controls.SetKey(false));
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.DoesMouseSteer());
  }

  TEST_CASE("way 2 for a player who doesn't steer with the mouse: it keeps its pointer")
  {
    LookControls controls = Look(lookHoldForMap, false, false);
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK_FALSE(controls.DoesMouseSteer());
    CHECK(controls.DoesMouseMoveMap());
  }

  TEST_CASE("way 3: mouse and keys go together, with an edge around who has them")
  {
    LookControls controls = Look(lookHandOver);
    CHECK(controls.HasEdge());
    for (int press = 0; press < 4; ++press)
    {
      CHECK(controls.GetMouse() == controls.GetKeys());
      CHECK(controls.GetMouse() == (press % 2 == 0 ? LookOwner::Map : LookOwner::Ship));
      Press(controls);
    }
  }

  TEST_CASE("the other way round, the mouse starts with the ship, as in the cockpit")
  {
    for (LookSharing sharing : c_vNew)
    {
      LookControls controls = Look(sharing, true, true);
      CHECK(controls.GetMouse() == LookOwner::Ship);
      CHECK(controls.GetKeys() == LookOwner::Ship);
      CHECK(controls.DoesMouseSteer());
      CHECK(controls.GetOwner(LookKey::Zoom) == LookOwner::Ship);
      controls.SetKey(true);
      CHECK(controls.GetMouse() == LookOwner::Map);
      CHECK(controls.GetOwner(LookKey::Zoom) == LookOwner::Map);
      CHECK_FALSE(controls.DoesMouseSteer());
    }
  }

  // A player: "when I'm looking at half and half between F3 and the flying mode, I can't control my ship with the mouse anymore"
  TEST_CASE("side by side, the mouse starts with the ship too, and an edge shows who has it")
  {
    for (LookSharing sharing : c_vNew)
    {
      LookControls controls;
      controls.Start(sharing, false, true, true);
      CHECK(controls.IsHalves());
      CHECK(controls.GetMouse() == LookOwner::Ship);
      CHECK(controls.GetKeys() == LookOwner::Ship);
      CHECK(controls.DoesMouseSteer());
      CHECK_FALSE(controls.DoesMouseMoveMap());
      CHECK(controls.HasEdge());
      CHECK(controls.SetKey(true));
      CHECK(controls.GetMouse() == LookOwner::Map);
      CHECK_FALSE(controls.DoesMouseSteer());
      CHECK(controls.DoesMouseMoveMap());
    }
  }

  TEST_CASE("side by side, a player who doesn't fly with the mouse keeps the pointer until they hand it over")
  {
    LookControls controls;
    controls.Start(lookKeysFly, false, false, true);
    CHECK(controls.GetMouse() == LookOwner::Map);
    CHECK(controls.GetKeys() == LookOwner::Ship);
    CHECK_FALSE(controls.DoesMouseSteer());
    Press(controls);
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.DoesMouseSteer());
  }

  TEST_CASE("side by side, a player who switches flying with the mouse on or off meanwhile starts again")
  {
    LookControls controls;
    controls.Start(lookKeysFly, false, true, true);
    CHECK(controls.HandOver());
    CHECK(controls.GetMouse() == LookOwner::Map);
    controls.SetMouseIsStick(true);     // it is called on every frame, and only a change counts
    CHECK(controls.GetMouse() == LookOwner::Map);
    controls.SetMouseIsStick(false);
    CHECK(controls.GetMouse() == LookOwner::Map);
    CHECK_FALSE(controls.DoesMouseSteer());
    controls.SetMouseIsStick(true);
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.DoesMouseSteer());
  }

  TEST_CASE("off, side by side changes nothing")
  {
    LookControls controls;
    controls.Start(lookAsToday, false, true, true);
    CHECK_FALSE(controls.DoesMouseSteer());
    CHECK_FALSE(controls.HasEdge());
    CHECK_FALSE(controls.HandOver());
  }

  TEST_CASE("the key for the pointer hands the mouse over and back, but not where a key has to be held")
  {
    LookControls controls = Look(lookKeysFly, false, true);
    CHECK(controls.HandOver());
    CHECK(controls.GetMouse() == LookOwner::Ship);
    CHECK(controls.HandOver());
    CHECK(controls.GetMouse() == LookOwner::Map);
    controls = Look(lookHoldForMap, false, true);
    CHECK_FALSE(controls.HandOver());
    CHECK(controls.GetMouse() == LookOwner::Ship);
    controls.Stop();
    CHECK_FALSE(controls.HandOver());
  }

  TEST_CASE("an order gives the map the mouse where it can be handed over")
  {
    for (LookSharing sharing : c_vAll)
    for (bool bShipLarge : { false, true })
    for (bool bHalves : { false, true })
    for (bool bMouseIsStick : { false, true })
    for (bool bPictureClicks : { false, true })
    {
      CAPTURE(sharing);
      CAPTURE(bShipLarge);
      CAPTURE(bHalves);
      CAPTURE(bMouseIsStick);
      CAPTURE(bPictureClicks);
      LookControls controls;
      controls.Start(sharing, bShipLarge, bMouseIsStick, bHalves);
      controls.EnablePictureClicks(bPictureClicks);
      if (bPictureClicks)
      {
        if (controls.GetMouse() == LookOwner::Ship || controls.HasBorrowedPointer())
          CheckOrderGivesMapTheMouse(controls, bMouseIsStick);
        else
        {
          CHECK_FALSE(controls.GiveMapTheMouse());
          CheckMapHasMouse(controls);
        }
      }
      else if ((sharing == lookKeysFly || sharing == lookHandOver) && controls.DoesMouseSteer())
        CheckOrderGivesMapTheMouse(controls, bMouseIsStick);
      else
        CheckOrderChangesNothing(controls);
    }
  }

  TEST_CASE("an order leaves the mouse alone outside a look")
  {
    LookControls controls = Look(lookHandOver, true, true);
    controls.Stop();
    REQUIRE(controls.DoesMouseSteer());
    CheckOrderChangesNothing(controls);
  }

  TEST_CASE("the mouse already moves the map even though the ship has it")
  {
    LookControls controls = Look(lookHandOver, true, false);
    REQUIRE(controls.GetMouse() == LookOwner::Ship);
    REQUIRE(controls.DoesMouseMoveMap());
    CheckOrderChangesNothing(controls);
  }

  TEST_CASE("an order can give back a mouse that the pilot took from the map")
  {
    LookControls controls = Look(lookKeysFly);
    Press(controls);
    CheckOrderGivesMapTheMouse(controls);
  }

  TEST_CASE("with picture clicks an order works even where the key is usually held")
  {
    LookControls controls = Look(lookHoldForMap);
    controls.EnablePictureClicks(true);
    controls.TakePicture(LookOwner::Ship);
    REQUIRE(controls.DoesMouseSteer());
    CheckOrderGivesMapTheMouse(controls);
  }

  TEST_CASE("with the ship large an order on the small map takes the free pointer")
  {
    LookControls controls = Look(lookHandOver, true, false);
    controls.EnablePictureClicks(true);
    REQUIRE(controls.GetMouse() == LookOwner::Ship);
    REQUIRE_FALSE(controls.DoesMouseSteer());
    REQUIRE(controls.DoesMouseMoveMap());
    CheckOrderGivesMapTheMouse(controls);
  }

  TEST_CASE("an order gives the map the pointer borrowed with left Alt")
  {
    for (bool bShipLarge : { false, true })
    {
      CAPTURE(bShipLarge);
      LookControls controls = Look(lookKeysFly, bShipLarge, true);
      controls.EnablePictureClicks(true);
      controls.BorrowPointer(true);
      REQUIRE(controls.HasBorrowedPointer());
      REQUIRE(controls.GetMouse() == (bShipLarge ? LookOwner::Ship : LookOwner::Map));
      REQUIRE_FALSE(controls.DoesMouseSteer());
      CheckOrderGivesMapTheMouse(controls, true);
    }
  }

  TEST_CASE("an order while the key is held leaves the mouse with the map when the key goes up")
  {
    LookControls controls = Look(lookHoldForMap, true, true);
    controls.EnablePictureClicks(true);
    REQUIRE(controls.SetKey(true));
    REQUIRE(controls.GetMouse() == LookOwner::Map);
    CHECK_FALSE(controls.GiveMapTheMouse());
    CheckMapHasMouse(controls);
    controls.SetKey(false);
    CheckMapHasMouse(controls);
  }

  TEST_CASE("without picture clicks an order leaves a large ship alone with the old controls")
  {
    LookControls controls = Look(lookAsToday, true, true);
    REQUIRE(controls.DoesMouseSteer());
    CheckOrderChangesNothing(controls);
  }

  TEST_CASE("without picture clicks an order cannot stand in for holding the key")
  {
    LookControls controls = Look(lookHoldForMap, false, true);
    REQUIRE(controls.DoesMouseSteer());
    CheckOrderChangesNothing(controls);
    controls.SetKey(true);
    REQUIRE(controls.DoesMouseMoveMap());
    CheckOrderChangesNothing(controls);
    controls.SetKey(false);
    CHECK(controls.DoesMouseSteer());
  }

  TEST_CASE("a new look starts from the beginning, whatever was handed over before")
  {
    LookControls controls = Look(lookHandOver);
    controls.SetKey(true);
    CHECK(controls.GetMouse() == LookOwner::Ship);
    controls.Stop();
    CHECK_FALSE(controls.IsLooking());
    CHECK_FALSE(controls.HasEdge());
    controls.Start(lookHandOver, false, false);
    CHECK(controls.GetMouse() == LookOwner::Map);
  }

  TEST_CASE("a number that is none of the ways is the old one")
  {
    CHECK(CleanLookSharing(-1) == lookAsToday);
    CHECK(CleanLookSharing(4) == lookAsToday);
    CHECK(CleanLookSharing(2) == lookHoldForMap);

    // the line in the menu goes through the three, and never back to how F3 was
    CHECK(NextLookSharing(lookKeysFly) == lookHoldForMap);
    CHECK(NextLookSharing(lookHoldForMap) == lookHandOver);
    CHECK(NextLookSharing(lookHandOver) == lookKeysFly);
  }

  TEST_CASE("the hint names the key and changes with who has the mouse")
  {
    for (LookSharing sharing : { lookKeysFly, lookHandOver })
    {
      LookControls controls = Look(sharing);
      const std::string before = controls.GetHint();
      Press(controls);
      const std::string after = controls.GetHint();
      CHECK(before != after);
      CHECK(before.find("%s") != std::string::npos);
      CHECK(after.find("%s") != std::string::npos);
    }
  }
}
