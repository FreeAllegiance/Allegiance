#include "quickbox.h"
#include "doctest/doctest.h"

static void CheckZeroBox(FlightBox box)
{
  CHECK(box.x == 0);
  CHECK(box.y == 0);
  CHECK(box.width == 0);
  CHECK(box.height == 0);
}

TEST_SUITE("Quick chat box")
{
  TEST_CASE("quick chat starts on with seven rows")
  {
    CHECK(c_bQuickBox);
    CHECK(c_quickRows == 7);
  }

  TEST_CASE("quick chat fits the 1920 by 1080 cockpit")
  {
    const FlightBox box = GetQuickBox(1920, 1080, true, true);
    CHECK(box.x == 1330);
    CHECK(box.y == 120);
    CHECK(box.width == 250);
    CHECK(box.height == 330);
    CHECK(box.x + box.width == 1580);
  }

  TEST_CASE("quick chat scales at 960 by 540 and stays right at 2560 by 1080")
  {
    const FlightBox box = GetQuickBox(960, 540, true, true);
    CHECK(box.x == 665);
    CHECK(box.y == 60);
    CHECK(box.width == 125);
    CHECK(box.height == 165);
    CHECK(GetQuickBox(2560, 1080, true, true).x == 1970);
  }

  TEST_CASE("search keeps the right edge of quick chat")
  {
    const FlightBox box = GetFindBox(1920, 1080);
    CHECK(box.x == 1196);
    CHECK(box.y == 120);
    CHECK(box.width == 384);
    CHECK(box.height == 336);
    CHECK(box.x + box.width == 1580);

    const FlightBox small = GetFindBox(960, 540);
    CHECK(small.x == 598);
    CHECK(small.y == 60);
    CHECK(small.width == 192);
    CHECK(small.height == 168);
  }

  TEST_CASE("quick chat needs both flight and modern menus")
  {
    CheckZeroBox(GetQuickBox(1920, 1080, false, true));
    CheckZeroBox(GetQuickBox(1920, 1080, true, false));
    CheckZeroBox(GetQuickBox(1920, 1080, false, false));
  }

  TEST_CASE("both boxes are empty when off or with no height")
  {
    CheckZeroBox(GetQuickBox(1920, 1080, true, true, false));
    CheckZeroBox(GetFindBox(1920, 1080, false));
    CheckZeroBox(GetQuickBox(1920, 0, true, true));
    CheckZeroBox(GetFindBox(1920, 0));
  }

  TEST_CASE("quick chat scrolls down past the seventh row")
  {
    CHECK(QuickFirst(0, 6, 22) == 0);
    CHECK(QuickFirst(0, 7, 22) == 1);
    CHECK(QuickFirst(0, 21, 22) == 15);
  }

  TEST_CASE("quick chat scrolls up only when the selection leaves view")
  {
    CHECK(QuickFirst(15, 14, 22) == 14);
    CHECK(QuickFirst(8, 8, 22) == 8);
    CHECK(QuickFirst(8, 11, 22) == 8);
    CHECK(QuickFirst(8, 14, 22) == 8);
  }

  TEST_CASE("the first row stays within the list")
  {
    CHECK(QuickFirst(-2, 3, 22) == 0);
    CHECK(QuickFirst(19, 20, 22) == 15);
    CHECK(QuickFirst(3, 4, 5) == 0);
    CHECK(QuickFirst(3, 0, 0) == 0);
  }

  TEST_CASE("quick chat steps through choices and wraps both ways")
  {
    CHECK(QuickStep(21, 1, 22) == 0);
    CHECK(QuickStep(0, -1, 22) == 21);
    CHECK(QuickStep(4, 1, 22) == 5);
    CHECK(QuickStep(0, 1, 0) == -1);
  }

  TEST_CASE("quick chat starts at the first group or the last full page")
  {
    CHECK(QuickStart(10, 22) == 10);
    CHECK(QuickStart(19, 22) == 15);
  }

  TEST_CASE("quick chat starts at zero without groups or when all choices fit")
  {
    CHECK(QuickStart(-1, 22) == 0);
    CHECK(QuickStart(3, 7) == 0);
    CHECK(QuickStart(2, 5) == 0);
    CHECK(QuickStart(-1, 0) == 0);
  }
}
