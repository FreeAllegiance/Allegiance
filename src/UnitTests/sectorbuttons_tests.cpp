#include "sectorbuttons.h"
#include <initializer_list>
#include "doctest/doctest.h"

TEST_SUITE("The Sectors window")
{
  TEST_CASE("the buttons start on and one click looks at the sector")
  {
    CHECK(c_bSectorButtons);
    CHECK(GetSectorButtonClick(true, true, false, false, false, true) == SectorButtonClick::Look);
  }

  TEST_CASE("when we can't look, Look ignores the click")
  {
    CHECK(GetSectorButtonClick(true, true, false, false, false, false) == SectorButtonClick::Ignore);
  }

  TEST_CASE("Orders gives an order whether we can look or not")
  {
    CHECK(GetSectorButtonClick(true, true, false, false, true, true) == SectorButtonClick::Orders);
    CHECK(GetSectorButtonClick(true, true, false, false, true, false) == SectorButtonClick::Orders);
  }

  TEST_CASE("both buttons ignore the click while busy in space")
  {
    CHECK(GetSectorButtonClick(true, true, true, false, false, true) == SectorButtonClick::Ignore);
    CHECK(GetSectorButtonClick(true, true, true, false, true, true) == SectorButtonClick::Ignore);
  }

  TEST_CASE("both buttons ignore the click while we aren't awake in space")
  {
    CHECK(GetSectorButtonClick(true, false, false, false, false, true) == SectorButtonClick::Ignore);
    CHECK(GetSectorButtonClick(true, false, false, false, true, true) == SectorButtonClick::Ignore);
  }

  TEST_CASE("a special task keeps the usual click for both buttons")
  {
    for (bool canLook : { false, true })
    {
      CHECK(GetSectorButtonClick(true, true, false, true, false, canLook) == SectorButtonClick::Usual);
      CHECK(GetSectorButtonClick(true, true, false, true, true, canLook) == SectorButtonClick::Usual);
    }
  }

  TEST_CASE("docked, both buttons keep the usual click even when busy")
  {
    for (bool busy : { false, true })
      for (bool canLook : { false, true })
      {
        CHECK(GetSectorButtonClick(false, true, busy, false, false, canLook) == SectorButtonClick::Usual);
        CHECK(GetSectorButtonClick(false, true, busy, false, true, canLook) == SectorButtonClick::Usual);
      }
  }

  TEST_CASE("with the switch off the click stays as usual even when busy and unable to look")
  {
    for (bool orders : { false, true })
    {
      CHECK(GetSectorButtonClick(true, true, false, false, orders, true, false) == SectorButtonClick::Usual);
      CHECK(GetSectorButtonClick(true, true, false, false, orders, false, false) == SectorButtonClick::Usual);
      CHECK(GetSectorButtonClick(true, true, true, false, orders, false, false) == SectorButtonClick::Usual);
    }
  }
}
