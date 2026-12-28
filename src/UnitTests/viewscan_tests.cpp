#include "viewscan.h"
#include "doctest/doctest.h"

static bool SameBox(FlightBox box, FlightBox expected)
{
  return box.x == expected.x && box.y == expected.y && box.width == expected.width && box.height == expected.height;
}

TEST_SUITE("Show row on F3")
{
  TEST_CASE("the small window leaves the Show row at the top")
  {
    CHECK(SameBox(GetShowRow(shipViewWindow, 1920, 1080), { 745, 46, 424, 32 }));
    CHECK(SameBox(GetScanButton(shipViewWindow, 1920, 1080), { 871, 49, 112, 26 }));
  }

  TEST_CASE("Half puts the Show row over the sector")
  {
    CHECK(SameBox(GetShowRow(shipViewSideBySide, 1920, 1080, true), { 1009, 46, 424, 32 }));
    CHECK(SameBox(GetScanButton(shipViewSideBySide, 1920, 1080, true), { 1135, 49, 112, 26 }));
  }

  TEST_CASE("bars alone leave the row and Scan zones in the same places as the small window")
  {
    CHECK(SameBox(GetShowRow(shipViewBars, 1920, 1080), { 745, 46, 424, 32 }));
    CHECK(SameBox(GetScanButton(shipViewBars, 1920, 1080), { 871, 49, 112, 26 }));
  }

  TEST_CASE("a sector in the small window or a wrong view number has no row or buttons")
  {
    for (int view : { 2, -1, 4 })
    {
      CAPTURE(view);
      CHECK(SameBox(GetShowRow(view, 1920, 1080), {}));
      CHECK(SameBox(GetScanButton(view, 1920, 1080), {}));
      CHECK(SameBox(GetShadowButton(view, 1920, 1080), {}));
    }
  }

  TEST_CASE("at 960 by 540 in Half the gap between buttons shrinks to four pixels")
  {
    CHECK(SameBox(GetShowRow(shipViewSideBySide, 960, 540), { 505, 23, 212, 16 }));
    CHECK(SameBox(GetScanButton(shipViewSideBySide, 960, 540), { 568, 25, 56, 13 }));
    CHECK(SameBox(GetShadowButton(shipViewSideBySide, 960, 540), { 628, 25, 50, 13 }));
  }

  TEST_CASE("with the switch off or no height there is no row or button")
  {
    for (int view : { shipViewWindow, shipViewBars, shipViewSideBySide })
    {
      CAPTURE(view);
      CHECK(SameBox(GetShowRow(view, 1920, 1080, false), {}));
      CHECK(SameBox(GetScanButton(view, 1920, 1080, false), {}));
      CHECK(SameBox(GetShadowButton(view, 1920, 1080, false), {}));
      CHECK(SameBox(GetShowRow(view, 1920, 0), {}));
      CHECK(SameBox(GetScanButton(view, 1920, 0), {}));
      CHECK(SameBox(GetShadowButton(view, 1920, 0), {}));
    }
  }

  TEST_CASE("Shadows stands eight pixels to the right of Scan zones")
  {
    CHECK(SameBox(GetShadowButton(shipViewWindow, 1920, 1080), { 991, 49, 100, 26 }));
    CHECK(SameBox(GetShadowButton(shipViewSideBySide, 1920, 1080, true), { 1255, 49, 100, 26 }));
  }
}
