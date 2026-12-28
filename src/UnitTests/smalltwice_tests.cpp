// Double-click free space or the title to open the small sector large.
#include "smalltwice.h"
#include "doctest/doctest.h"
#include <initializer_list>

static SectorTap SpaceTap(unsigned time, float x = 100, float y = 80)
{
  return { SectorPart::Space, 3, x, y, time };
}

static void CheckTap(SectorTap first, SectorTap expected)
{
  CHECK(first.part == expected.part);
  CHECK(first.sector == expected.sector);
  CHECK(first.x == expected.x);
  CHECK(first.y == expected.y);
  CHECK(first.time == expected.time);
}

TEST_SUITE("Small sector double clicks")
{
  TEST_CASE("two space clicks 249 ms apart open and the third starts over")
  {
    SectorTap first{};
    CHECK_FALSE(SectorTwice(first, SpaceTap(1000), true));
    CheckTap(first, SpaceTap(1000));
    CHECK(SectorTwice(first, SpaceTap(1249), true));
    CheckTap(first, {});
    CHECK_FALSE(SectorTwice(first, SpaceTap(1250), true));
    CheckTap(first, SpaceTap(1250));
  }

  TEST_CASE("a click 250 ms later starts a new pair")
  {
    SectorTap first = SpaceTap(1000);
    CHECK_FALSE(SectorTwice(first, SpaceTap(1250), true));
    CheckTap(first, SpaceTap(1250));
    CHECK(SectorTwice(first, SpaceTap(1300), true));
  }

  TEST_CASE("six pixels each way count but seven on either axis start over")
  {
    SectorTap first = SpaceTap(1000);
    CHECK(SectorTwice(first, SpaceTap(1200, 106, 74), true));

    for (SectorTap next : { SpaceTap(1200, 107, 80), SpaceTap(1200, 100, 73) })
    {
      first = SpaceTap(1000);
      CHECK_FALSE(SectorTwice(first, next, true));
      CheckTap(first, next);
    }
  }

  TEST_CASE("two title clicks open sector zero but space and title do not pair")
  {
    SectorTap first{};
    CHECK_FALSE(SectorTwice(first, { SectorPart::Title, 0, 101, 80, 1000 }, true));
    CHECK(SectorTwice(first, { SectorPart::Title, 0, 101, 80, 1100 }, true));

    first = SpaceTap(1000);
    const SectorTap title = { SectorPart::Title, 3, 101, 80, 1100 };
    CHECK_FALSE(SectorTwice(first, title, true));
    CheckTap(first, title);
  }

  TEST_CASE("another sector starts over and a negative sector clears the click")
  {
    SectorTap first = SpaceTap(1000);
    const SectorTap next = { SectorPart::Space, 4, 100, 80, 1100 };
    CHECK_FALSE(SectorTwice(first, next, true));
    CheckTap(first, next);
    CHECK_FALSE(SectorTwice(first, { SectorPart::Space, -2, 100, 80, 1150 }, true));
    CheckTap(first, {});
  }

  TEST_CASE("other clicks break a pair and never open")
  {
    SectorTap first = SpaceTap(1000);
    const SectorTap other = { SectorPart::Other, 3, 100, 80, 1050 };
    CHECK_FALSE(SectorTwice(first, other, true));
    CheckTap(first, {});
    CHECK_FALSE(SectorTwice(first, SpaceTap(1100), true));

    first = {};
    CHECK_FALSE(SectorTwice(first, other, true));
    CHECK_FALSE(SectorTwice(first, { SectorPart::Other, 3, 100, 80, 1070 }, true));
    CheckTap(first, {});
  }

  TEST_CASE("already large or switched off clears the click and needs a fresh pair")
  {
    for (bool small : { false, true })
    {
      CAPTURE(small);
      SectorTap first = SpaceTap(1000);
      CHECK_FALSE(SectorTwice(first, SpaceTap(1050), small, !small));
      CheckTap(first, {});
      CHECK_FALSE(SectorTwice(first, SpaceTap(1100), true));
      CHECK(SectorTwice(first, SpaceTap(1150), true));
    }
  }
}
