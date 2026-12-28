// HUD styles: the looks of the flying screen the menu goes through, what it saves and what it says (R5-03). The rules are in
// src/Inc/hudstyles.h and the client calls them. Whether Modern is in the menu yet is not checked here: that changes later.
#include "hudstyles.h"
#include "doctest/doctest.h"

#include <cstdlib>
#include <string>

TEST_SUITE("HUD styles")
{
  // NextHudStyle(style, bModernInMenu)

  TEST_CASE("without Modern the menu goes 0 to 5 and back to 0")
  {
    CHECK(NextHudStyle(0, false) == 1);
    CHECK(NextHudStyle(1, false) == 2);
    CHECK(NextHudStyle(2, false) == 3);
    CHECK(NextHudStyle(3, false) == 4);
    CHECK(NextHudStyle(4, false) == 5);
    CHECK(NextHudStyle(5, false) == 0);
  }

  TEST_CASE("with Modern the menu goes 0 to 6 and back to 0")
  {
    CHECK(NextHudStyle(0, true) == 1);
    CHECK(NextHudStyle(1, true) == 2);
    CHECK(NextHudStyle(2, true) == 3);
    CHECK(NextHudStyle(3, true) == 4);
    CHECK(NextHudStyle(4, true) == 5);
    CHECK(NextHudStyle(5, true) == 6);
    CHECK(NextHudStyle(6, true) == 0);
  }

  TEST_CASE("from Modern the menu goes to 0 when Modern is not in it")
  {
    CHECK(NextHudStyle(6, false) == 0); // config.json picked it
  }

  // HudStyleSetting(style)

  TEST_CASE("each style saves its own number")
  {
    for (int style = 0; style <= 6; ++style)
    {
      CAPTURE(style);
      CHECK(atof(HudStyleSetting(style)) == double(style));
    }
  }

  TEST_CASE("Classic saves exactly 0.0")
  {
    CHECK(std::string(HudStyleSetting(0)) == "0.0");
  }

  TEST_CASE("a new player starts on Modern, and a saved style is the one that was chosen")
  {
    CHECK(c_hudStyleAtFirst == hudModern);
    CHECK(atof(HudStyleSetting(c_hudStyleAtFirst)) == double(hudModern));
  }

  // GetCenterStyle(style, reticle)

  TEST_CASE("the reticle only counts in the Modern style")
  {
    for (int reticle = 0; reticle <= 6; ++reticle)
    {
      CAPTURE(reticle);
      CHECK(GetCenterStyle(hudModern, reticle) == reticle);
      CHECK(GetCenterStyle(hudClassic, reticle) == hudClassic);
      CHECK(GetCenterStyle(hudGlass, reticle) == hudGlass);
    }
    CHECK(GetCenterStyle(hudModern, 9) == hudModern);   // from config.json
    CHECK(GetCenterStyle(hudModern, -1) == hudModern);
  }

  // NextPartLook(part, look), PartLookText(look), ReadPartLook(part, saved)

  // What the menu says for a part, from Modern until it says that again
  static std::string GetLooks(HudStylePart part)
  {
    std::string strLooks;
    int look = hudModern;
    for (int i = 0; i < 8; ++i)
    {
      strLooks += std::string(PartLookText(look)) + ", ";
      look = NextPartLook(part, look);
      if (look == hudModern)
        return strLooks + PartLookText(look);
    }
    return strLooks + "and never back";
  }

  TEST_CASE("the line of each part goes from Modern through the older styles that have a look of their own for it")
  {
    CHECK(GetLooks(HudStylePart::Center) == "Modern, Normal, Software, Custom 1, Custom 2, Custom 3, Custom 4, Modern");
    CHECK(GetLooks(HudStylePart::Map) == "Modern, Normal, Custom 1, Custom 2, Modern");
    CHECK(GetLooks(HudStylePart::Weapons) == "Modern, Normal, Custom 1, Custom 2, Modern");
    CHECK(GetLooks(HudStylePart::Target) == "Modern, Normal, Software, Custom 1, Custom 2, Modern");
    CHECK(GetLooks(HudStylePart::Messages) == "Modern, Normal, Modern");
    CHECK(GetLooks(HudStylePart::Chat) == "Modern, Normal, Modern");
  }

  TEST_CASE("a saved look comes back, and one that the part doesn't have is Modern")
  {
    for (int i = 0; i < (int)HudStylePart::Count; ++i)
    {
      const HudStylePart part = (HudStylePart)i;
      CAPTURE(i);
      int look = hudModern;
      do {
        CHECK(ReadPartLook(part, int(atof(HudStyleSetting(look)))) == look);
        look = NextPartLook(part, look);
      } while (look != hudModern);
      CHECK(ReadPartLook(part, -1) == hudModern);
      CHECK(ReadPartLook(part, 7) == hudModern);
      CHECK(ReadPartLook(part, 40) == hudModern);
    }
    CHECK(ReadPartLook(HudStylePart::Chat, hudGlass) == hudModern);
  }

  TEST_CASE("each part has a setting and a line of its own")
  {
    std::string strSettings, strNames;
    for (const HudPartLooks& part : c_hudPartLooks)
    {
      CAPTURE(part.szName);
      CHECK(strSettings.find(std::string(part.szSetting) + ";") == std::string::npos);
      CHECK(strNames.find(std::string(part.szName) + ";") == std::string::npos);
      strSettings += std::string(part.szSetting) + ";";
      strNames += std::string(part.szName) + ";";
      CHECK((part.older & 1 << hudClassic) != 0);   // so NextPartLook always ends
      CHECK((part.older & 1 << hudModern) == 0);
    }
  }

  // HudStyleMenuText(style)

  TEST_CASE("the seven menu texts are all different")
  {
    for (int a = 0; a <= 6; ++a)
    {
      for (int b = a + 1; b <= 6; ++b)
      {
        CAPTURE(a);
        CAPTURE(b);
        CHECK(std::string(HudStyleMenuText(a)) != std::string(HudStyleMenuText(b)));
      }
    }
  }

  TEST_CASE("styles 0 to 4 keep the words they had before Modern")
  {
    CHECK(std::string(HudStyleMenuText(0)) == "Style: Normal");
    CHECK(std::string(HudStyleMenuText(1)) == "Style: Software");
    CHECK(std::string(HudStyleMenuText(2)) == "Style: Custom Hud 1");
    CHECK(std::string(HudStyleMenuText(3)) == "Style: Custom Hud 2");
    CHECK(std::string(HudStyleMenuText(4)) == "Style: Custom Hud 3");
  }

  // GetPanelView(bInCockpitOrThirdPerson, bInFlightCommand, bInStationCommand, bGameCamera, bInSpace)

  TEST_CASE("each view of the player has its name")
  {
    CHECK(GetPanelView(true, false, false, false, true) == viewFlight);
    CHECK(GetPanelView(false, true, false, false, true) == viewCommandInFlight);
    CHECK(GetPanelView(false, false, true, false, false) == viewCommandInBase);
    CHECK(GetPanelView(false, false, false, false, true) == viewOutside);
    CHECK(GetPanelView(false, false, false, false, false) == viewOther); // the hangar and the loadout
  }

  TEST_CASE("the camera of a launch or a lost ship counts before anything else")
  {
    for (bool bCockpit : { false, true })
      for (bool bFlightCommand : { false, true })
        for (bool bStationCommand : { false, true })
        {
          CHECK(GetPanelView(bCockpit, bFlightCommand, bStationCommand, true, true) == viewLaunch);
          CHECK(GetPanelView(bCockpit, bFlightCommand, bStationCommand, true, false) == viewLost);
        }
  }

  // GetPanelLook(bModern, view, viewsNew, bOldInOther, bScriptLoaded, bScriptFailed, bHidden)

  static const PanelView c_views[] = { viewOther, viewFlight, viewCommandInFlight, viewCommandInBase, viewLaunch, viewLost, viewOutside };

  TEST_CASE("the other styles have the old panels in every view")
  {
    for (PanelView view : c_views)
      for (int viewsNew : { (int)viewAll, (int)viewFlight, (int)viewCommand })
        for (bool bOldInOther : { false, true })
          CHECK(GetPanelLook(false, view, viewsNew, bOldInOther, true, false, false) == PanelLook::Old);
  }

  TEST_CASE("Modern shows a panel for all views in flight and in the command view, and the old one in the hangar")
  {
    CHECK(GetPanelLook(true, viewFlight, viewAll, true, true, false, false) == PanelLook::New);
    CHECK(GetPanelLook(true, viewCommandInFlight, viewAll, true, true, false, false) == PanelLook::New);
    CHECK(GetPanelLook(true, viewCommandInBase, viewAll, true, true, false, false) == PanelLook::New);
    CHECK(GetPanelLook(true, viewOther, viewAll, true, true, false, false) == PanelLook::Old);
  }

  TEST_CASE("the old panel never shows from the launch to the cockpit, whatever views the new one has")
  {
    for (PanelView view : { viewLaunch, viewFlight, viewLost, viewOutside })
      for (int viewsNew : { (int)viewAll, (int)viewFlight, (int)viewCommand })
        for (bool bOldInOther : { false, true })
          CHECK(GetPanelLook(true, view, viewsNew, bOldInOther, true, false, false) != PanelLook::Old);
    CHECK(GetPanelLook(true, viewLaunch, viewAll, true, true, false, false) == PanelLook::New);
    CHECK(GetPanelLook(true, viewLaunch, viewFlight, false, true, false, false) == PanelLook::Neither); // the gauges
  }

  TEST_CASE("a panel of one view shows nothing in the others, so nobody sees the old one slide away")
  {
    CHECK(GetPanelLook(true, viewCommandInFlight, viewFlight, false, true, false, false) == PanelLook::Neither); // the gauges
    CHECK(GetPanelLook(true, viewOther, viewFlight, false, true, false, false) == PanelLook::Neither);
    CHECK(GetPanelLook(true, viewFlight, viewCommand, true, true, false, false) == PanelLook::Neither); // the ship
  }

  TEST_CASE("the old one comes back in the hangar if it is there too")
  {
    CHECK(GetPanelLook(true, viewOther, viewCommand, true, true, false, false) == PanelLook::Old);
  }

  TEST_CASE("a script that failed gives the old panel in every view")
  {
    for (PanelView view : c_views)
      for (int viewsNew : { (int)viewAll, (int)viewFlight, (int)viewCommand })
        for (bool bOldInOther : { false, true })
          CHECK(GetPanelLook(true, view, viewsNew, bOldInOther, true, true, false) == PanelLook::Old);
  }

  TEST_CASE("a panel that the player hid shows neither in the command view")
  {
    CHECK(GetPanelLook(true, viewCommandInBase, viewAll, true, true, false, true) == PanelLook::Neither);
  }
}
