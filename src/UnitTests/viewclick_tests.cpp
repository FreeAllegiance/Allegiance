// A click gives the controls to a picture without moving either picture.
#include "viewclick.h"
#include "doctest/doctest.h"

static ShipViewLayout Halves()
{
  ShipViewLayout layout;
  layout.second = { 0, 0, 957, 1080 };
  layout.large = { 963, 0, 1920, 1080 };
  layout.gauges = 0.6f;
  return layout;
}

TEST_SUITE("View clicks")
{
  TEST_CASE("the two halves leave six pixels between them")
  {
    const ShipViewLayout layout = FitHalves(1920, 1080);
    CHECK(layout.second == Halves().second);
    CHECK(layout.large == Halves().large);
    CHECK(layout.gauges == 0.6f);

    const ShipViewLayout off = FitHalves(1920, 1080, false);
    const ShipViewLayout old = GetShipViewLayout(3, 1920, 1080);
    CHECK(off.second == old.second);
    CHECK(off.large == old.large);
    CHECK(off.frame == old.frame);
    CHECK(off.title == old.title);
    CHECK(off.gauges == old.gauges);
  }

  TEST_CASE("click the ship or the map but block the gap")
  {
    const ShipViewLayout layout = Halves();
    CHECK(GetViewHit(3, layout, 956, 540, true, true) == ViewHit::Fly);
    CHECK(GetViewHit(3, layout, 957, 540, true, true) == ViewHit::Block);
    CHECK(GetViewHit(3, layout, 962, 540, true, true) == ViewHit::Block);
    CHECK(GetViewHit(3, layout, 963, 540, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(3, layout, 963, 540, true, false) == ViewHit::Map);
  }

  TEST_CASE("without a pointer or with picture clicks off every click passes")
  {
    const ShipViewLayout layout = Halves();
    for (bool mapOwns : { false, true })
      for (int x = 0; x < 1920; ++x)
      {
        CAPTURE(mapOwns);
        CAPTURE(x);
        CHECK(GetViewHit(3, layout, float(x), 540, false, mapOwns) == ViewHit::Pass);
        CHECK(GetViewHit(3, layout, float(x), 540, true, mapOwns, false) == ViewHit::Pass);
      }
  }

  TEST_CASE("click the small ship picture to fly and block its title")
  {
    const ShipViewLayout layout = GetShipViewLayout(0, 1280, 720);
    const ViewArea& area = layout.second;
    const float x = (area.left + area.right) / 2;
    const float y = (area.top + area.bottom) / 2;
    CHECK(GetViewHit(0, layout, x, y, true, true) == ViewHit::Fly);
    CHECK(GetViewHit(0, layout, x, layout.frame.top + layout.title / 2, true, true) == ViewHit::Block);
    CHECK(GetViewHit(0, layout, 20, 300, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(0, layout, 20, 300, true, false) == ViewHit::Map);
  }

  TEST_CASE("click the small map once to take it and the large picture to fly")
  {
    const ShipViewLayout layout = GetShipViewLayout(2, 1280, 720);
    const ViewArea& area = layout.second;
    const float x = (area.left + area.right) / 2;
    const float y = (area.top + area.bottom) / 2;
    CHECK(GetViewHit(2, layout, x, y, true, false) == ViewHit::Map);
    CHECK(GetViewHit(2, layout, x, y, true, true) == ViewHit::Block);
    CHECK(GetViewHit(2, layout, 20, 300, true, true) == ViewHit::Fly);
    CHECK(GetViewHit(2, layout, 20, 300, true, false) == ViewHit::Fly);
  }

  TEST_CASE("other views and missing pictures pass, areas include only their top and left edges")
  {
    ShipViewLayout layout = Halves();
    CHECK(GetViewHit(1, layout, 20, 300, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(4, layout, 20, 300, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(3, layout, -1, 300, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(3, layout, 0, 0, true, true) == ViewHit::Fly);
    CHECK(GetViewHit(3, layout, 963, 0, true, false) == ViewHit::Map);
    CHECK(GetViewHit(3, layout, 20, 1080, true, true) == ViewHit::Pass);
    CHECK(GetViewHit(3, layout, 1920, 300, true, false) == ViewHit::Pass);
    layout.second = {};
    CHECK(GetViewHit(3, layout, 1000, 300, true, false) == ViewHit::Pass);
  }

  TEST_CASE("the fly prompt scales with the screen and disappears when off")
  {
    const FlightBox full = FlyPrompt(1920, 1080);
    CHECK(full.x == 320);
    CHECK(full.y == 66);
    CHECK(full.width == 320);
    CHECK(full.height == 34);

    const FlightBox half = FlyPrompt(960, 540);
    CHECK(half.x == 160);
    CHECK(half.y == 33);
    CHECK(half.width == 160);
    CHECK(half.height == 17);
    CHECK(FlyPrompt(1920, 1080, false).width == 0);
  }
}
