// Investment details (item 30).
#include "investdetail.h"
#include "doctest/doctest.h"

TEST_SUITE("Investment details")
{
  TEST_CASE("investment details start on")
  {
    CHECK(c_bInvestDetail);
  }

  TEST_CASE("only the large layout keeps the selection when pointing elsewhere")
  {
    CHECK(InvestDetailId(7, 3, true) == 7);
    CHECK(InvestDetailId(7, 3, false) == 3);
    CHECK(InvestDetailId(7, 3, true, false) == 3);
    CHECK(InvestDetailId(7, 3, false, false) == 3);
  }

  TEST_CASE("the large layout shows no details without a selection")
  {
    CHECK(InvestDetailId(-1, 3, true) == -1);
  }

  TEST_CASE("every layout shows the selection when pointing at nothing")
  {
    CHECK(InvestDetailId(7, -1, true) == 7);
    CHECK(InvestDetailId(7, -1, false) == 7);
    CHECK(InvestDetailId(7, -1, true, false) == 7);
    CHECK(InvestDetailId(7, -1, false, false) == 7);
  }

  TEST_CASE("duration shows minutes and two digits for seconds")
  {
    CHECK(InvestDuration(70) == "1:10");
    CHECK(InvestDuration(8) == "0:08");
    CHECK(InvestDuration(-1) == "0:00");
  }

  TEST_CASE("paying the rest shows the full amount")
  {
    CHECK(InvestPayLabel(1330, 1330, "$1,330") == "Pay the rest, $1,330");
  }

  TEST_CASE("a partial payment shows only what the player can pay")
  {
    CHECK(InvestPayLabel(1330, 400, "$400") == "Pay $400");
    CHECK(InvestPayLabel(1330, 0, "$0") == "Pay the rest");
  }

  TEST_CASE("the team count includes zero and hides an unknown count")
  {
    CHECK(InvestCount(3) == "Your team has 3 now.");
    CHECK(InvestCount(0) == "Your team has 0 now.");
    CHECK(InvestCount(-1).empty());
  }
}
