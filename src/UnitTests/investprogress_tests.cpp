// Investment progress (item 30).
#include "investprogress.h"
#include "doctest/doctest.h"

TEST_SUITE("Investment progress")
{
  TEST_CASE("investment progress starts on")
  {
    CHECK(c_bInvestProgress);
  }

  TEST_CASE("a double left click pays only on the selected row")
  {
    CHECK(InvestGesture(7, 7, true, false));
    CHECK_FALSE(InvestGesture(7, 7, false, false));
    CHECK_FALSE(InvestGesture(8, 7, true, false));
  }

  TEST_CASE("a right click allows part payment on another row")
  {
    CHECK(InvestGesture(8, 7, false, true));
    CHECK_FALSE(InvestGesture(-1, 7, false, true));
    CHECK_FALSE(InvestGesture(-1, -1, true, false));
    CHECK_FALSE(InvestGesture(8, 7, false, true, false));
    CHECK_FALSE(InvestGesture(7, 7, true, false, false));
  }

  TEST_CASE("an unpaid item shows its full cost and empty bars")
  {
    CHECK(InvestValue(0, 3750, 38, false, false, "$3,750") == "$3,750");
    const InvestFill fill = InvestBar(0, 3750, 0, false, false);
    CHECK(fill.gold == doctest::Approx(0));
    CHECK(fill.green == doctest::Approx(0));
  }

  TEST_CASE("part payment shows the paid and built fractions")
  {
    CHECK(InvestValue(2170, 3500, 38, false, false, "$3,500") == "62% paid");
    const InvestFill fill = InvestBar(2170, 3500, 45, false, false);
    CHECK(fill.gold == doctest::Approx(0.62));
    CHECK(fill.green == doctest::Approx(0.45));

    const InvestFill ahead = InvestBar(2170, 3500, 90, false, false);
    CHECK(ahead.gold == doctest::Approx(0.62));
    CHECK(ahead.green == doctest::Approx(0.62));
  }

  TEST_CASE("just paid has no effect before full funding")
  {
    CHECK(InvestValue(2170, 3500, 38, false, true, "$3,500") == "62% paid");
    const InvestFill fill = InvestBar(2170, 3500, 45, false, true);
    CHECK(fill.gold == doctest::Approx(0.62));
    CHECK(fill.green == doctest::Approx(0.45));
  }

  TEST_CASE("full payment first fills the bar with gold alone")
  {
    CHECK(InvestValue(3750, 3750, 38, false, true, "$3,750") == "paid");
    const InvestFill fill = InvestBar(3750, 3750, 45, false, true);
    CHECK(fill.gold == doctest::Approx(1));
    CHECK(fill.green == doctest::Approx(0));
  }

  TEST_CASE("building shows time left and green progress over full gold")
  {
    CHECK(InvestValue(3750, 3750, 38, false, false, "$3,750") == "Building, 0:38");
    const InvestFill fill = InvestBar(3750, 3750, 45, false, false);
    CHECK(fill.gold == doctest::Approx(1));
    CHECK(fill.green == doctest::Approx(0.45));
  }

  TEST_CASE("ready overrides just paid and fills both bars")
  {
    CHECK(InvestValue(3750, 3750, 38, true, true, "$3,750") == "ready");
    const InvestFill fill = InvestBar(3750, 3750, 45, true, true);
    CHECK(fill.gold == doctest::Approx(1));
    CHECK(fill.green == doctest::Approx(1));
  }

  TEST_CASE("zero seconds without ready still shows paid")
  {
    CHECK(InvestValue(3750, 3750, 0, false, false, "$3,750") == "paid");
  }

  TEST_CASE("zero price without ready shows cost and empty bars")
  {
    CHECK(InvestValue(0, 0, 0, false, false, "$0") == "$0");
    const InvestFill fill = InvestBar(0, 0, 45, false, false);
    CHECK(fill.gold == doctest::Approx(0));
    CHECK(fill.green == doctest::Approx(0));
  }

  TEST_CASE("negative payment and build progress stop at zero")
  {
    const InvestFill unpaid = InvestBar(-1, 3750, 45, false, false);
    CHECK(unpaid.gold == doctest::Approx(0));
    CHECK(unpaid.green == doctest::Approx(0));
    const InvestFill unbuilt = InvestBar(2170, 3500, -1, false, false);
    CHECK(unbuilt.green == doctest::Approx(0));
  }

  TEST_CASE("overpayment and excess build progress stop at one")
  {
    const InvestFill fill = InvestBar(4000, 3750, 110, false, false);
    CHECK(fill.gold == doctest::Approx(1));
    CHECK(fill.green == doctest::Approx(1));
  }
}
