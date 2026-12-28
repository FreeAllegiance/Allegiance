// Large Investments window (item 30).
#include "investwindow.h"
#include "doctest/doctest.h"

TEST_SUITE("Large Investments window")
{
  TEST_CASE("large Investments starts on")
  {
    CHECK(c_bLargeInvest);
  }

  TEST_CASE("the large window shows only when requested, open and on")
  {
    CHECK(ShowInvestWindow(true, true));
    CHECK(ShowInvestWindow(true, true, true));
    CHECK_FALSE(ShowInvestWindow(true, false));
    CHECK_FALSE(ShowInvestWindow(false, true));
    CHECK_FALSE(ShowInvestWindow(true, true, false));
  }

  TEST_CASE("groups 0 and 1 are Buildings and Garrison")
  {
    CHECK(InvestGroupLabel(0) == "Buildings");
    CHECK(InvestGroupLabel(1) == "Garrison");
  }

  TEST_CASE("groups 2 and 3 are Supremacy and Tactical")
  {
    CHECK(InvestGroupLabel(2) == "Supremacy");
    CHECK(InvestGroupLabel(3) == "Tactical");
  }

  TEST_CASE("groups 4 and 5 are Expansion and Shipyard")
  {
    CHECK(InvestGroupLabel(4) == "Expansion");
    CHECK(InvestGroupLabel(5) == "Shipyard");
  }

  TEST_CASE("groups -1 and 6 have no name or lock")
  {
    CHECK(InvestGroupLabel(-1).empty());
    CHECK(InvestGroupLabel(6).empty());
    CHECK_FALSE(InvestLocked(-1, false, false));
    CHECK_FALSE(InvestLocked(6, false, false));
  }

  TEST_CASE("Expansion locks only when unlit and unselected")
  {
    CHECK(InvestLocked(4, false, false));
    CHECK_FALSE(InvestLocked(4, true, false));
    CHECK_FALSE(InvestLocked(4, false, true));
    CHECK_FALSE(InvestLocked(4, true, true));
  }

  TEST_CASE("Buildings locks only when unlit and unselected")
  {
    CHECK(InvestLocked(0, false, false));
    CHECK_FALSE(InvestLocked(0, true, false));
    CHECK_FALSE(InvestLocked(0, false, true));
    CHECK_FALSE(InvestLocked(0, true, true));
  }
}
