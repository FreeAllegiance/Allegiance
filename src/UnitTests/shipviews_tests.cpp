// The four ways to see your own ship while you look at a sector: where the two live pictures go, and what a click does
#include "shipviews.h"
#include "doctest/doctest.h"

#include <set>
#include <string>

static bool IsInside(const ViewArea& inner, const ViewArea& outer)
{
  return inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right && inner.bottom <= outer.bottom;
}

TEST_SUITE("Ship views")
{
  TEST_CASE("the key steps through all four and starts again")
  {
    int view = c_shipViewAtFirst;
    std::set<int> seen;
    for (int i = 0; i < c_cShipViews; ++i)
    {
      seen.insert(view);
      view = NextShipView(view);
    }
    CHECK(seen.size() == 4);
    CHECK(view == c_shipViewAtFirst);
  }

  TEST_CASE("a new player starts with the small live window")
  {
    CHECK(c_shipViewAtFirst == shipViewWindow);
  }

  TEST_CASE("a wrong number in config.json is the small live window")
  {
    CHECK(CleanShipView(-1) == shipViewWindow);
    CHECK(CleanShipView(4) == shipViewWindow);
    CHECK(CleanShipView(shipViewSideBySide) == shipViewSideBySide);
    CHECK(NextShipView(99) == shipViewBars);
  }

  TEST_CASE("every view has its own words in the menu")
  {
    std::set<std::string> texts;
    for (int view = 0; view < c_cShipViews; ++view)
      texts.insert(GetShipViewMenuText(view));
    CHECK(texts.size() == 4);
  }

  TEST_CASE("only bars has no second picture")
  {
    CHECK(HasSecondPicture(shipViewWindow));
    CHECK_FALSE(HasSecondPicture(shipViewBars));
    CHECK(HasSecondPicture(shipViewSwapped));
    CHECK(HasSecondPicture(shipViewSideBySide));
    CHECK(GetShipViewLayout(shipViewBars, 1920, 1080).second.IsEmpty());
    CHECK(GetShipViewLayout(shipViewBars, 1920, 1080).frame.IsEmpty());
  }

  TEST_CASE("a click on the window swaps large and small, and another one swaps them back")
  {
    CHECK(GetShipViewAfter(shipViewWindow, ShipViewClick::Window) == shipViewSwapped);
    CHECK(GetShipViewAfter(shipViewSwapped, ShipViewClick::Window) == shipViewWindow);
    CHECK(GetShipViewAfter(shipViewSideBySide, ShipViewClick::Window) == shipViewSideBySide);
  }

  TEST_CASE("a closed window stays closed until a click on the bars")
  {
    int view = GetShipViewAfter(shipViewWindow, ShipViewClick::Close);
    CHECK(view == shipViewBars);
    CHECK(GetShipViewAfter(view, ShipViewClick::Window) == shipViewBars);
    CHECK(GetShipViewAfter(view, ShipViewClick::Close) == shipViewBars);
    CHECK(GetShipViewAfter(view, ShipViewClick::Bars) == shipViewWindow);
  }

  TEST_CASE("closing the sector's window ends the look")
  {
    CHECK(GetShipViewAfter(shipViewSwapped, ShipViewClick::Close) == c_shipViewEndsLook);
  }

  TEST_CASE("the bars do nothing while there is a picture already")
  {
    for (int view : { shipViewWindow, shipViewSwapped, shipViewSideBySide })
      CHECK(GetShipViewAfter(view, ShipViewClick::Bars) == view);
  }

  TEST_CASE("the window is where the drawing has it")
  {
    const ShipViewLayout layout = GetShipViewLayout(shipViewWindow, 1280, 720);
    CHECK(layout.large == ViewArea{ 0, 0, 1280, 720 });
    CHECK(layout.frame == ViewArea{ 937, 455, 1265, 705 });
    CHECK(layout.second == ViewArea{ 939, 483, 1263, 703 });
    CHECK(layout.title == 28);
  }

  TEST_CASE("the window grows under fire and keeps its corner")
  {
    const ShipViewLayout quiet = GetShipViewLayout(shipViewWindow, 1920, 1080), hit = GetShipViewLayout(shipViewWindow, 1920, 1080, true);
    CHECK(hit.frame.right == quiet.frame.right);
    CHECK(hit.frame.bottom == quiet.frame.bottom);
    CHECK(hit.frame.Width() > quiet.frame.Width() * 1.15f);
    CHECK(hit.frame.Height() > quiet.frame.Height() * 1.1f);
  }

  TEST_CASE("under fire the window stays beside the order buttons")
  {
    // Where the buttons' panel ends in each window, from flying/places.lua
    const float sizes[][3] = { { 1366, 768, 922 }, { 1920, 1080, 1296 }, { 2560, 1440, 1728 }, { 3840, 2160, 2592 }, { 1440, 960, 972 },
      { 800, 600, 575 }, { 1024, 768, 736 }, { 1280, 1024, 921 }, { 1320, 990, 949 }, { 1600, 1200, 1150 } };
    for (const auto& size : sizes)
      CHECK(GetShipViewLayout(shipViewWindow, size[0], size[1], true).frame.left > size[2]);
  }

  TEST_CASE("the target's name keeps off the round gauges, its mark and the edges")
  {
    CHECK(GetViewGaugesReach(1.0f, 1024, 768) == 94);       // 0.82 * 114, as in the cockpit of a narrow window
    CHECK(GetViewGaugesReach(1.0f, 2560, 1440) == 285);

    const auto isOff = [](const MarkerNameBox& name, const NameArea& area) {
      return name.xMin >= area.xMax || name.xMax <= area.xMin || name.yMin >= area.yMax || name.yMax <= area.yMin;
    };
    const float sizes[][2] = { { 800, 600 }, { 1024, 768 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
    for (const auto& size : sizes)
    {
      for (int view : { shipViewWindow, shipViewSideBySide })
      {
        for (bool bLarger : { false, true })
        {
          const ShipViewLayout layout = GetShipViewLayout(view, size[0], size[1], bLarger);
          const float reach = GetViewGaugesReach(layout.gauges, size[0], size[1]);
          const float right = layout.second.Width() / 2 - 4, top = layout.second.Height() / 2 - 4;
          const NameArea picture = { -right, -top, right, top }, gauges = { -reach, -reach, reach, reach };
          const float height = (float)GetMarkerNameHeight(size[0], size[1]), width = height * 5.5f, half = height * 0.8f;
          for (float across = -0.9f; across <= 0.91f; across += 0.1f)
          {
            for (float up = -0.9f; up <= 0.91f; up += 0.1f)
            {
              const float x = across * right, y = up * top;
              const float xStart = KeepBetween(x - width / 2, width, -right, right), yStart = std::max(-top, y - half - height);
              const NameArea mark = { x - half + 1, y - half + 1, x + half - 1, y + half - 1 };
              MarkerNameBox name = { xStart, yStart, xStart + width, yStart + height, nameOfTarget, 0.0f, 0 };
              const bool bStays = isOff(name, { -reach - 2, -reach - 2, reach + 2, reach + 2 }) && isOff(name, mark);
              MoveOffViewGauges(name, mark, reach, 2.0f, picture, 0.0f, 0.0f);
              CAPTURE(size[0]); CAPTURE(view); CAPTURE(x); CAPTURE(y);
              CHECK(isOff(name, gauges));
              CHECK(isOff(name, mark));
              CHECK(name.xMin >= -right);
              CHECK(name.xMax <= right);
              CHECK(name.yMin >= -top);
              CHECK(name.yMax <= top);
              if (bStays)
              {
                CHECK(name.xMin == xStart);
                CHECK(name.yMin == yStart);
              }
            }
          }
        }
      }
    }
  }

  TEST_CASE("without round gauges in the picture, the target's name stays under its mark")
  {
    MarkerNameBox name = { -50, -40, 50, -20, nameOfTarget, 0.0f, 0 };
    MoveOffViewGauges(name, { -19, -19, 19, 19 }, GetViewGaugesReach(GetShipViewLayout(shipViewSwapped, 1920, 1080).gauges, 1920, 1080), 2.0f,
      { -400, -200, 400, 200 }, 0.0f, 0.0f);
    CHECK(name.xMin == -50);
    CHECK(name.yMin == -40);
  }

  TEST_CASE("the other way round, the window is at the top right")
  {
    const ShipViewLayout layout = GetShipViewLayout(shipViewSwapped, 1280, 720);
    CHECK(layout.frame == ViewArea{ 853, 15, 1265, 277 });
    CHECK(layout.gauges == 0);      // the cockpit has them on the full screen
    CHECK(layout.large == ViewArea{ 0, 0, 1280, 720 });
  }

  TEST_CASE("side by side, both halves are as large, and nothing overlaps")
  {
    for (float width : { 1280.0f, 1366.0f, 1920.0f, 3440.0f, 3840.0f })
    {
      const ShipViewLayout layout = GetShipViewLayout(shipViewSideBySide, width, width * 9 / 16);
      CHECK(layout.second.left == 0);
      CHECK(layout.large.right == width);
      CHECK(layout.second.right < layout.large.left);
      CHECK(std::abs(layout.second.Width() - layout.large.Width()) <= 1);
      CHECK(layout.frame.IsEmpty());
    }
  }

  TEST_CASE("everything fits into every window")
  {
    const float sizes[][2] = { { 800, 600 }, { 1024, 768 }, { 1366, 768 }, { 1920, 1080 }, { 3440, 1440 }, { 3840, 2160 } };
    for (const auto& size : sizes)
    {
      const ViewArea screen = { 0, 0, size[0], size[1] };
      for (int view = 0; view < c_cShipViews; ++view)
      {
        for (bool bLarger : { false, true })
        {
          const ShipViewLayout layout = GetShipViewLayout(view, size[0], size[1], bLarger);
          CHECK(IsInside(layout.large, screen));
          CHECK(IsInside(layout.second, screen));
          if (!layout.frame.IsEmpty())
          {
            CHECK(IsInside(layout.second, layout.frame));
            CHECK(layout.second.top - layout.frame.top == layout.title);
          }
        }
      }
    }
  }

  TEST_CASE("a window without a size has no second picture")
  {
    CHECK(GetShipViewLayout(shipViewWindow, 0, 0).second.IsEmpty());
    CHECK(GetShipViewLayout(shipViewSideBySide, 0, 0).second.IsEmpty());
  }
}
