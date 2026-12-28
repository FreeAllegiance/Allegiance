#include "openpanels.h"
#include "doctest/doctest.h"

TEST_SUITE("Panels open together")
{
  TEST_CASE("only modern flight with the switch on keeps panels together")
  {
    CHECK(c_bPanelsTogether);
    CHECK(KeepsPanels(true, true));
    CHECK(KeepsPanels(true, true, true));
    CHECK_FALSE(KeepsPanels(true, false, true));
    CHECK_FALSE(KeepsPanels(false, true, true));
    CHECK_FALSE(KeepsPanels(false, false, true));
    CHECK_FALSE(KeepsPanels(true, true, false));
    CHECK_FALSE(KeepsPanels(true, false, false));
    CHECK_FALSE(KeepsPanels(false, true, false));
    CHECK_FALSE(KeepsPanels(false, false, false));
  }

  TEST_CASE("a panel key closes the other two unless panels stay together")
  {
    CHECK(PanelsToClose(c_panelInvest, false) == 6);
    CHECK(PanelsToClose(c_panelTeam, false) == 5);
    CHECK(PanelsToClose(c_panelScore, false) == 3);
    CHECK(PanelsToClose(c_panelInvest, true) == 0);
    CHECK(PanelsToClose(c_panelTeam, true) == 0);
    CHECK(PanelsToClose(c_panelScore, true) == 0);
  }

  TEST_CASE("a panel key makes the new panel fresh and drops closed panels")
  {
    CHECK(FreshAfterKey(3, 1, c_panelTeam) == 3);
    CHECK(FreshAfterKey(1, 3, c_panelTeam) == 1);
    CHECK(FreshAfterKey(2, 5, c_panelTeam) == 2);
    CHECK(FreshAfterKey(7, 0, c_panelScore) == 4);
  }

  TEST_CASE("only an open fresh panel takes the mouse")
  {
    CHECK_FALSE(PanelsTakeMouse(c_panelsAll, 0));
    CHECK(PanelsTakeMouse(c_panelsAll, 4));
    CHECK_FALSE(PanelsTakeMouse(3, 4));
  }

  TEST_CASE("the mouse key switches between the ship and all open panels")
  {
    CHECK(FreshAfterMouseKey(c_panelsAll, 4) == 0);
    CHECK(FreshAfterMouseKey(c_panelsAll, 0) == 7);
    CHECK(FreshAfterMouseKey(3, 0) == 3);
    CHECK(FreshAfterMouseKey(3, 4) == 3);
    CHECK(FreshAfterMouseKey(0, 0) == 0);
  }

  TEST_CASE("without the new map it never stays in command view")
  {
    for (unsigned open = 0; open <= c_panelsAll; ++open)
    {
      CHECK_FALSE(MapStaysInCommand(false, false, open, false));
      CHECK_FALSE(MapStaysInCommand(false, true, open, false));
      CHECK_FALSE(MapStaysInCommand(false, false, open, true));
      CHECK_FALSE(MapStaysInCommand(false, true, open, true));
    }
  }

  TEST_CASE("the new map stays in command view with nothing open")
  {
    CHECK(MapStaysInCommand(true, false, 0, false));
    CHECK(MapStaysInCommand(true, true, 0, false));
  }

  TEST_CASE("the new map stays in command view when panels stay together")
  {
    for (unsigned open = 1; open <= c_panelsAll; ++open)
    {
      CAPTURE(open);
      CHECK(MapStaysInCommand(true, true, open, false));
    }
  }

  TEST_CASE("any open panel hides the new map when panels do not stay together")
  {
    for (unsigned open = 1; open <= c_panelsAll; ++open)
    {
      CAPTURE(open);
      CHECK_FALSE(MapStaysInCommand(true, false, open, false));
    }
  }

  TEST_CASE("another old pane always hides the new map")
  {
    for (unsigned open = 0; open <= c_panelsAll; ++open)
    {
      CHECK_FALSE(MapStaysInCommand(true, false, open, true));
      CHECK_FALSE(MapStaysInCommand(true, true, open, true));
    }
  }
}
