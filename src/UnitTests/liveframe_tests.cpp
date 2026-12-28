#include "liveframe.h"
#include "doctest/doctest.h"

TEST_SUITE("Live ship window")
{
  static void CheckBox(FlightBox box, FlightBox expected)
  {
    CHECK(box.x == expected.x);
    CHECK(box.y == expected.y);
    CHECK(box.width == expected.width);
    CHECK(box.height == expected.height);
  }

  static void CheckLayout(const ShipViewLayout& layout, const ShipViewLayout& expected)
  {
    CHECK(layout.frame == expected.frame);
    CHECK(layout.second == expected.second);
    CHECK(layout.large == expected.large);
    CHECK(layout.title == expected.title);
    CHECK(layout.gauges == expected.gauges);
  }

  TEST_CASE("the first box scales with the screen")
  {
    CheckBox(FirstLiveBox(1920, 1080), { 1486, 806, 420, 260 });
    CheckBox(FirstLiveBox(960, 540), { 743, 403, 210, 130 });
  }

  TEST_CASE("the first window leaves room for its title and the large picture fills the screen")
  {
    const ShipViewLayout layout = LiveLayout(1920, 1080, FirstLiveBox(1920, 1080), false);
    CHECK(layout.frame == (ViewArea{ 1486, 806, 1906, 1066 }));
    CHECK(layout.second == (ViewArea{ 1489, 836, 1903, 1063 }));
    CHECK(layout.title == 30);
    CHECK(layout.large == (ViewArea{ 0, 0, 1920, 1080 }));
  }

  TEST_CASE("the picture follows the moved window and a hit leaves it alone")
  {
    const FlightBox box = { 100, 200, 420, 260 };
    const ShipViewLayout layout = LiveLayout(1920, 1080, box, false, true);
    CHECK(layout.frame == (ViewArea{ 100, 200, 520, 460 }));
    CHECK(layout.second.left == 103);
    CHECK(layout.second.top == 230);
    CHECK(layout.second.Width() == 414);
    CHECK(layout.second.Height() == 227);

    const ShipViewLayout hit = LiveLayout(1920, 1080, box, true, true);
    CHECK(hit.frame == layout.frame);
    CHECK(hit.second == layout.second);
    CHECK(hit.gauges == layout.gauges);
  }

  TEST_CASE("the frame stays on the screen even when it is too large")
  {
    const ShipViewLayout moved = LiveLayout(1920, 1080, { -9, 1090, 420, 260 }, false);
    CHECK(moved.frame == (ViewArea{ 0, 820, 420, 1080 }));
    const ShipViewLayout large = LiveLayout(1920, 1080, { 100, 200, 2000, 1200 }, false);
    CHECK(large.frame == (ViewArea{ 0, 0, 1920, 1080 }));
  }

  TEST_CASE("the gauges fit inside the small picture")
  {
    const ShipViewLayout layout = LiveLayout(1920, 1080, { 100, 200, 252, 156 }, false);
    CHECK(layout.frame.Width() == 252);
    CHECK(layout.frame.Height() == 156);
    CHECK(layout.gauges > 0);
    CHECK(layout.gauges <= 0.46f);
    const float diameter = 2 * GetViewGaugesReach(layout.gauges, 1920, 1080);
    CHECK(diameter <= layout.second.Width());
    CHECK(diameter <= layout.second.Height());
  }

  TEST_CASE("a missing width or height brings back the first window")
  {
    const ShipViewLayout first = LiveLayout(1920, 1080, FirstLiveBox(1920, 1080), false);
    CHECK_FALSE(first.second.IsEmpty());
    CheckLayout(LiveLayout(1920, 1080, { 100, 200, 0, 156 }, false), first);
    CheckLayout(LiveLayout(1920, 1080, { 100, 200, 252, 0 }, false), first);
  }

  TEST_CASE("a room with no width has no second picture")
  {
    CHECK(LiveLayout(0, 1080, { 100, 200, 420, 260 }, false).second.IsEmpty());
  }

  TEST_CASE("with the switch off the first box is empty")
  {
    CheckBox(FirstLiveBox(1920, 1080, false), {});
  }

  TEST_CASE("with the switch off the old window still grows under fire")
  {
    for (bool hit : { false, true }) {
      CAPTURE(hit);
      CheckLayout(LiveLayout(1920, 1080, { 100, 200, 420, 260 }, hit, false),
                  GetShipViewLayout(0, 1920, 1080, hit));
    }
  }
}
