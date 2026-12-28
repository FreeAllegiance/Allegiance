#include "chartdetails.h"
#include "doctest/doctest.h"

TEST_SUITE("The large map")
{
  TEST_CASE("shows sector and aleph counts by default")
  {
    CHECK(c_bLargeChart);
    CHECK(GetChartCounts(14, 21) == "14 sectors, 21 alephs");
  }

  TEST_CASE("one sector with one aleph or none")
  {
    CHECK(GetChartCounts(1, 1) == "1 sector, 1 aleph");
    CHECK(GetChartCounts(1, 0) == "1 sector, 0 alephs");
  }

  TEST_CASE("shows zero sectors and one aleph")
  {
    CHECK(GetChartCounts(0, 1) == "0 sectors, 1 aleph");
  }

  TEST_CASE("no counts when switched off")
  {
    CHECK(GetChartCounts(14, 21, false).empty());
  }

  TEST_CASE("keeps the picked sector's details when the mouse moves")
  {
    CHECK(ChartDetailId(7, 3, 2) == 7);
  }

  TEST_CASE("with nothing picked, shows the sector under the mouse, then home, then none")
  {
    CHECK(ChartDetailId(-1, 3, 2) == 3);
    CHECK(ChartDetailId(-1, -1, 2) == 2);
    CHECK(ChartDetailId(-1, -1, -1) == -1);
  }

  TEST_CASE("when switched off, shows the sector under the mouse, then the pick, then home")
  {
    CHECK(ChartDetailId(7, 3, 2, false) == 3);
    CHECK(ChartDetailId(7, -1, 2, false) == 7);
    CHECK(ChartDetailId(-1, -1, 2, false) == 2);
  }

  TEST_CASE("sector zero counts")
  {
    CHECK(ChartDetailId(0, 3, 2) == 0);
    CHECK(ChartDetailId(-1, 0, 2) == 0);
    CHECK(ChartDetailId(7, 0, 2, false) == 0);
    CHECK(ChartDetailId(0, -1, 2, false) == 0);
  }

  TEST_CASE("a double-click includes the corners of its rectangle and stops at the edges")
  {
    CHECK(SameChartSpot(-2, 3, 4, 6));
    CHECK(SameChartSpot(2, -3, 4, 6));
    CHECK_FALSE(SameChartSpot(2.1f, 0, 4, 6));
    CHECK_FALSE(SameChartSpot(0, -3.1f, 4, 6));
  }

  TEST_CASE("no double-click when switched off or without width or height")
  {
    CHECK_FALSE(SameChartSpot(0, 0, 4, 6, false));
    CHECK_FALSE(SameChartSpot(0, 0, 0, 6));
    CHECK_FALSE(SameChartSpot(0, 0, 4, 0));
  }
}
