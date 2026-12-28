// Investments gear (item 30).
#include "investoptions.h"
#include "doctest/doctest.h"

TEST_SUITE("Investments options")
{
  TEST_CASE("the options start on")
  {
    CHECK(c_bInvestOptions);
  }

  TEST_CASE("4, 7 and All keep their saved values")
  {
    CHECK(InvestRows(4) == 4);
    CHECK(InvestRows(7) == 7);
    CHECK(InvestRows(0) == 0);
  }

  TEST_CASE("invalid choices and disabled options give 7 rows")
  {
    CHECK(InvestRows(-1) == 7);
    CHECK(InvestRows(5) == 7);
    CHECK(InvestRows(100) == 7);
    CHECK(InvestRows(4, false) == 7);
  }

  TEST_CASE("the row choice limits a long list")
  {
    CHECK(InvestVisibleRows(4, 7, 12) == 4);
    CHECK(InvestVisibleRows(7, 7, 12) == 7);
  }

  TEST_CASE("All shows as many items as fit")
  {
    CHECK(InvestVisibleRows(0, 10, 12) == 10);
    CHECK(InvestVisibleRows(0, 10, 3) == 3);
  }

  TEST_CASE("only complete rows fit even when 4 are requested")
  {
    CHECK(InvestVisibleRows(4, 2, 12) == 2);
  }

  TEST_CASE("no items or no room leaves no visible rows")
  {
    CHECK(InvestVisibleRows(4, 7, 0) == 0);
    CHECK(InvestVisibleRows(4, 7, -1) == 0);
    CHECK(InvestVisibleRows(4, 0, 12) == 0);
  }

  TEST_CASE("sounds default to on unless the player turns them off")
  {
    CHECK_FALSE(InvestAudioOption(0));
    CHECK(InvestAudioOption(1));
    CHECK(InvestAudioOption(-1));
    CHECK(InvestAudioOption(0, false));
  }
}
