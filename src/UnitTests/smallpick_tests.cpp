// Pick ships and rocks and give orders in the live sector.
#include "smallpick.h"
#include "doctest/doctest.h"

TEST_SUITE("Live sector picks")
{
  TEST_CASE("small marks can be picked up to six pixels away")
  {
    CHECK(NearSectorMark(6, 0, 2, 100, true, true));
    CHECK_FALSE(NearSectorMark(6, 1, 2, 100, true, true));
  }

  TEST_CASE("a mark can tie the best distance but a negative radius never hits")
  {
    CHECK(NearSectorMark(6, 8, 12, 101, true, true));
    CHECK(NearSectorMark(6, 8, 12, 100, true, true));
    CHECK_FALSE(NearSectorMark(6, 8, 12, 99, true, true));
    CHECK_FALSE(NearSectorMark(0, 0, -1, 100, true, true));
  }

  TEST_CASE("a zero radius mark must be visible and inside with picking on")
  {
    CHECK(NearSectorMark(0, 0, 0, 100, true, true));
    CHECK_FALSE(NearSectorMark(0, 0, 0, 100, false, true));
    CHECK_FALSE(NearSectorMark(0, 0, 0, 100, true, false));
    CHECK_FALSE(NearSectorMark(0, 0, 0, 100, true, true, false));
  }

  TEST_CASE("button 0 picks a recipient or target even without a legal order")
  {
    CHECK(SectorChoice(0, true, true, true, false, false, false) == SectorAction::Recipient);
    CHECK(SectorChoice(0, true, true, false, false, false, false) == SectorAction::Target);
    CHECK(SectorChoice(0, true, false, false, true, false, false) == SectorAction::Target);
  }

  TEST_CASE("button 0 ignores stations and empty grid, button 2 and picking off do nothing")
  {
    CHECK(SectorChoice(0, true, false, false, false, true, false) == SectorAction::None);
    CHECK(SectorChoice(0, false, false, false, false, true, true) == SectorAction::None);
    CHECK(SectorChoice(2, true, true, true, false, true, true) == SectorAction::None);
    CHECK(SectorChoice(0, true, true, true, false, true, true, false) == SectorAction::None);
    CHECK(SectorChoice(1, true, true, true, false, true, true, false) == SectorAction::None);
  }

  TEST_CASE("button 1 uses the model over the grid even when the order is illegal")
  {
    CHECK(SectorChoice(1, true, false, false, true, true, false) == SectorAction::Order);
    CHECK(SectorChoice(1, true, false, false, true, true, true) == SectorAction::Order);
    CHECK(SectorChoice(1, true, false, false, true, false, true) == SectorAction::None);
  }

  TEST_CASE("button 1 on empty space needs a legal order and a grid for a waypoint")
  {
    CHECK(SectorChoice(1, false, false, false, false, false, false) == SectorAction::None);
    CHECK(SectorChoice(1, false, false, false, false, false, true) == SectorAction::None);
    CHECK(SectorChoice(1, false, false, false, false, true, false) == SectorAction::None);
    CHECK(SectorChoice(1, false, false, false, false, true, true) == SectorAction::Waypoint);
  }
}
