// Moving a name off panels must give the same place as trying every pair of sides.
#include "markernames.h"
#include "doctest/doctest.h"

#include <random>

namespace
{
inline void OldAddNameArea(std::vector<NameArea>& areas, const NameArea& area)
{
    const auto isInside = [](const NameArea& a, const NameArea& b) {
        return a.xMin >= b.xMin && a.yMin >= b.yMin && a.xMax <= b.xMax && a.yMax <= b.yMax;
    };
    if (area.xMin >= area.xMax || area.yMin >= area.yMax)
        return;
    if (std::any_of(areas.begin(), areas.end(), [&](const NameArea& other) { return isInside(area, other); }))
        return;
    areas.erase(std::remove_if(areas.begin(), areas.end(), [&](const NameArea& other) { return isInside(other, area); }), areas.end());
    areas.push_back(area);
}

inline bool OldMoveOffAreas(MarkerNameBox& box, const std::vector<NameArea>& areas, const NameArea& window, float xLast, float yLast, float clear,
                         float farthest = FLT_MAX)
{
    if (!IsOnArea(box, areas))
        return true;
    const float width = box.xMax - box.xMin;
    const float height = box.yMax - box.yMin;
    const float wayLast = std::sqrt(xLast * xLast + yLast * yLast);

    // The nearest free place is at the side of an area, or as far across or up as the name is now.
    std::vector<float> xs(1, box.xMin);
    std::vector<float> ys(1, box.yMin);
    for (const NameArea& area : areas)
    {
        xs.push_back(area.xMin - width);
        xs.push_back(area.xMax);
        ys.push_back(area.yMin - height);
        ys.push_back(area.yMax);
    }

    bool bFound = false;
    float best = 0.0f;
    MarkerNameBox boxFound = box;
    for (float x : xs)
    {
        if (x < window.xMin || x + width > window.xMax)
            continue;
        for (float y : ys)
        {
            if (y < window.yMin || y + height > window.yMax)
                continue;
            const float xWay = x - box.xMin;
            const float yWay = y - box.yMin;
            const float way = std::sqrt(xWay * xWay + yWay * yWay);
            if (way > farthest || (bFound && way >= best))
                continue;
            const bool bSameSide = xWay * xLast + yWay * yLast >= 0.7f * way * wayLast;     // also if it wasn't moved
            const float cost = way + (bSameSide ? 0.0f : clear);
            if (bFound && cost >= best)
                continue;
            MarkerNameBox boxNew = box;
            boxNew.xMin = x;
            boxNew.yMin = y;
            boxNew.xMax = x + width;
            boxNew.yMax = y + height;
            if (IsOnArea(boxNew, areas))
                continue;
            bFound = true;
            best = cost;
            boxFound = boxNew;
        }
    }
    box = boxFound;
    return bFound;
}

  typedef std::vector<NameArea> Areas;
  const NameArea c_window = { -1280, -720, 1280, 720 };

  template<class T>
  void CheckSame(const T& a, const T& b)
  {
    REQUIRE(a.xMin == b.xMin);
    REQUIRE(a.yMin == b.yMin);
    REQUIRE(a.xMax == b.xMax);
    REQUIRE(a.yMax == b.yMax);
  }

  float Pick(std::mt19937& random, float low, float high, bool whole)
  {
    const float value = std::uniform_real_distribution<float>(low, high)(random);
    return whole ? std::round(value) : value;
  }

  NameArea Panel(std::mt19937& random, bool whole)
  {
    const float width = Pick(random, 5, 600, whole);
    const float height = Pick(random, 5, 400, whole);
    const float x = Pick(random, -1280, 1280 - width, whole);
    const float y = Pick(random, -720, 720 - height, whole);
    return { x, y, x + width, y + height };
  }

  void CheckRandomPlaces(int count, bool checkMoveOffAreas)
  {
    std::mt19937 random(76543);
    for (int i = 0; i < count; i++)
    {
      CAPTURE(i);
      const bool whole = random() % 2 == 0;
      Areas areas;
      const int n = std::uniform_int_distribution<int>(0, 40)(random);
      for (int j = 0; j < n; j++)
        areas.push_back(Panel(random, whole));

      const float width = Pick(random, 30, 300, whole);
      const float height = Pick(random, 15, 60, whole);
      const float x = Pick(random, -1280, 1280 - width, whole);
      const float y = Pick(random, -720, 720 - height, whole);
      const float xLast = random() % 2 ? Pick(random, -200, 200, whole) : 0;
      const float yLast = random() % 2 ? Pick(random, -200, 200, whole) : 0;
      const float clear = Pick(random, 0, 20, whole);
      const float farthest = random() % 2 ? Pick(random, 5, 300, whole) : FLT_MAX;
      MarkerNameBox box = { x, y, x + width, y + height, nameOfOrder };
      MarkerNameBox old = box;
      const bool expected = OldMoveOffAreas(old, areas, c_window, xLast, yLast, clear, farthest);
      size_t places = 0;
      const bool found = checkMoveOffAreas
        ? MoveOffAreas(box, areas, c_window, xLast, yLast, clear, farthest)
        : FindPlaceOffAreas(box, areas, c_window, xLast, yLast, clear, farthest, places);
      REQUIRE(found == expected);
      CheckSame(box, old);
    }
  }
}

TEST_SUITE("Nearest place off panels")
{
  TEST_CASE("the search gives the old place for whole and fractional pixels")
  {
    CheckRandomPlaces(3000, false);
  }

  TEST_CASE("equally near places on a ten pixel grid keep the old order of x and then y")
  {
    std::mt19937 random(418);
    for (int i = 0; i < 500; i++)
    {
      CAPTURE(i);
      const float x = 10.0f * Pick(random, -90, 90, true);
      const float y = 10.0f * Pick(random, -40, 40, true);
      const float w = 10.0f * Pick(random, 2, 10, true);
      const float h = 10.0f * Pick(random, 1, 3, true);
      MarkerNameBox box = { x - w, y - h, x + w, y + h, nameOfOrder };
      // Each side is the same move away. Sometimes block one or both vertical moves.
      const float move = std::max(w, h) + 10.0f * Pick(random, 1, 10, true);
      Areas areas = { { x - move + w, y - move + h, x + move - w, y + move - h } };
      if (i % 3 != 0)
        areas.push_back({ x - 10, y - 250, x + 10, y - move + h });
      if (i % 3 == 2)
        areas.push_back({ x - 10, y + move - h, x + 10, y + 250 });
      MarkerNameBox old = box;
      const bool expected = OldMoveOffAreas(old, areas, c_window, 0, 0, 0);
      size_t places = 0;
      REQUIRE(FindPlaceOffAreas(box, areas, c_window, 0, 0, 0, FLT_MAX, places) == expected);
      CheckSame(box, old);
    }
  }

  TEST_CASE("a full window leaves the name where it was")
  {
    const Areas areas = { c_window };
    const MarkerNameBox start = { -50, -20, 50, 20, nameOfOrder };
    MarkerNameBox old = start, box = start;
    size_t places = 0;
    CHECK_FALSE(OldMoveOffAreas(old, areas, c_window, 0, 0, 0));
    CHECK_FALSE(FindPlaceOffAreas(box, areas, c_window, 0, 0, 0, FLT_MAX, places));
    CheckSame(old, start);
    CheckSame(box, old);
  }

  TEST_CASE("a name already clear needs no search")
  {
    const Areas areas = { { 50, -100, 200, 100 } };
    const MarkerNameBox start = { -50, -20, 50, 20, nameOfOrder };
    MarkerNameBox box = start;
    size_t places = 1;
    CHECK(FindPlaceOffAreas(box, areas, c_window, 0, 0, 0, FLT_MAX, places));
    CheckSame(box, start);
    CHECK(places == 0);
  }

  TEST_CASE("a name one pixel over a column edge takes at most 400 places")
  {
    Areas areas;
    for (int i = 0; i < 60; i++)
    {
      const float x = 40.0f * (i - 30);
      areas.push_back({ x, -500.0f + i, x + 8, 500.0f - i });
    }
    MarkerNameBox box = { 7, -10, 37, 10, nameOfOrder };
    MarkerNameBox old = box;
    REQUIRE(OldMoveOffAreas(old, areas, c_window, 0, 0, 0));
    size_t places = 14641;
    CHECK(FindPlaceOffAreas(box, areas, c_window, 0, 0, 0, FLT_MAX, places));
    CHECK(places <= 400);
    CheckSame(box, old);
  }

  TEST_CASE("MoveOffAreas keeps the old result for the first 300 searches")
  {
    CheckRandomPlaces(300, true);
  }

  TEST_CASE("AddNameArea keeps the same panels in the same order")
  {
    std::mt19937 random(973);
    for (int i = 0; i < 300; i++)
    {
      CAPTURE(i);
      Areas old, areas;
      for (int j = 0; j < 80; j += 2)
      {
        CAPTURE(j);
        // Add a panel and its contents in either order.
        const NameArea panel = Panel(random, i % 2 == 0);
        const NameArea inside = { panel.xMin + 1, panel.yMin + 1, panel.xMax - 1, panel.yMax - 1 };
        const bool first = random() % 2 == 0;
        for (const NameArea& area : { first ? panel : inside, first ? inside : panel })
        {
          OldAddNameArea(old, area);
          AddNameArea(areas, area);
          REQUIRE(areas.size() == old.size());
          for (size_t k = 0; k < old.size(); k++)
            CheckSame(areas[k], old[k]);
        }
      }
    }
  }
}
