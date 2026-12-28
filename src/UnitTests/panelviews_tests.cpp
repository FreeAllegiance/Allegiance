#include "openpanels.h"
#include "doctest/doctest.h"

TEST_SUITE("Panels on a change of view")
{
  TEST_CASE("nothing closes when both views keep panels")
  {
    CHECK(PanelsToCloseOnView(true, true) == 0);
  }

  TEST_CASE("all three close if either view does not keep panels")
  {
    CHECK(PanelsToCloseOnView(true, false) == 7);
    CHECK(PanelsToCloseOnView(false, true) == 7);
    CHECK(PanelsToCloseOnView(false, false) == 7);
  }

  TEST_CASE("both views need the modern look in flight to keep panels open")
  {
    const bool flight = KeepsPanels(true, true);
    const bool oldLook = KeepsPanels(true, false);
    const bool base = KeepsPanels(false, true);
    CHECK(PanelsToCloseOnView(flight, flight) == 0);
    CHECK(PanelsToCloseOnView(oldLook, flight) == 7);
    CHECK(PanelsToCloseOnView(flight, oldLook) == 7);
    CHECK(PanelsToCloseOnView(base, flight) == 7);
    CHECK(PanelsToCloseOnView(flight, base) == 7);
  }

  TEST_CASE("all three close with the switch off in flight")
  {
    const bool off = KeepsPanels(true, true, false);
    CHECK(PanelsToCloseOnView(off, off) == 7);
  }

  TEST_CASE("a change of view only keeps panels that were already open")
  {
    const unsigned keep = PanelsToCloseOnView(true, true);
    const unsigned close = PanelsToCloseOnView(true, false);
    CHECK((0 & ~keep) == 0);
    CHECK((0 & ~close) == 0);
    CHECK((5 & ~keep) == 5);
    CHECK((5 & ~close) == 0);
  }

  TEST_CASE("the ship keeps the mouse on entry until the mouse key is pressed")
  {
    CHECK_FALSE(PanelsTakeMouse(5, 0));
    CHECK(PanelsTakeMouse(5, FreshAfterMouseKey(5, 0)));
  }
}
