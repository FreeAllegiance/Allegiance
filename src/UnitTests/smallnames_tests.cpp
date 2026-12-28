// Names beside icons on the small map.
#include "smallnames.h"
#include "doctest/doctest.h"

namespace
{
  const SmallMapThing c_middle = { 50, 50, 5, 20, 1 };
  const SmallMapThing c_below = { 50, 37, 2, 10, 0 };
  const SmallMapThing c_above = { 50, 63, 2, 10, 0 };
  const SmallMapThing c_right = { 68, 50, 2, 10, 0 };
  const SmallMapThing c_left = { 32, 50, 2, 10, 0 };

  std::vector<SmallMapName> Place(const std::vector<SmallMapThing>& things)
  {
    auto names = PlaceSmallNames(things, 10, 0, 0, 100, 100);
    REQUIRE(names.size() == things.size());
    return names;
  }

  void CheckName(const SmallMapName& name, float x, float y)
  {
    REQUIRE(name.shown);
    CHECK(name.x == x);
    CHECK(name.y == y);
  }

  std::vector<SmallMapThing> Crowd()
  {
    const int offsets[] = { 2, -3, 4, 0, -2, 3, -4, 1, -1, 4, -3, 2, 0 };
    std::vector<SmallMapThing> things;
    for (int i = 0; i < 60; i++)
    {
      const float x = float(15 + 30 * (i % 10) + offsets[i % 13]);
      const float y = float(14 + 28 * (i / 10) + offsets[(i + 5) % 13]);
      const float width = float(48 + offsets[(i + 8) % 13]);
      // The five heaviest are spread across the last row.
      const int weight = i >= 50 && i % 2 ? 60 + i : i + 1;
      things.push_back({ x, y, 3, width, weight });
    }
    return things;
  }

  bool Apart(const SmallMapName& name, float width, float left, float bottom, float right, float top)
  {
    return name.x + width <= left || right <= name.x || name.y + 10 <= bottom || top <= name.y;
  }
}

TEST_SUITE("Names on the small map")
{
  TEST_CASE("The first place is below the icon")
  {
    CheckName(Place({ c_middle })[0], 40, 32);
  }

  TEST_CASE("An icon without a name blocks the place below")
  {
    const auto names = Place({ c_middle, c_below });
    CheckName(names[0], 40, 58);
    CHECK_FALSE(names[1].shown);
  }

  TEST_CASE("With below and above taken the name goes right")
  {
    CheckName(Place({ c_middle, c_below, c_above })[0], 58, 45);
  }

  TEST_CASE("The last place is left of the icon")
  {
    CheckName(Place({ c_middle, c_below, c_above, c_right })[0], 22, 45);
  }

  TEST_CASE("Four blocked places leave the name hidden")
  {
    const auto names = Place({ c_middle, c_below, c_above, c_right, c_left });
    CHECK_FALSE(names[0].shown);
  }

  TEST_CASE("Names slide along the edge to stay in the map")
  {
    const auto names = PlaceSmallNames({ { 15, 60, 5, 24, 1 }, { 105, 25, 5, 24, 1 } },
                                       12, 10, 20, 110, 90);
    REQUIRE(names.size() == size_t(2));
    CheckName(names[0], 10, 40);
    CheckName(names[1], 86, 33);

    const auto side = Place({ { 50, 3, 3, 20, 1 }, { 50, 14, 2, 10, 0 } });
    CheckName(side[0], 56, 0);
  }

  TEST_CASE("The heavier name takes the first place even when listed second")
  {
    const auto names = Place({ c_middle, { 62, 50, 5, 20, 2 } });
    CheckName(names[1], 52, 32);
    CheckName(names[0], 40, 58);
  }

  TEST_CASE("At equal weight the earlier name takes the first place")
  {
    const auto names = Place({ c_middle, { 62, 50, 5, 20, 1 } });
    CheckName(names[0], 40, 32);
    CheckName(names[1], 52, 58);
  }

  TEST_CASE("A name wider than the map stays hidden")
  {
    const auto names = Place({ { 50, 50, 5, 101, 1 } });
    CHECK_FALSE(names[0].shown);
  }

  TEST_CASE("An empty map has no names")
  {
    CHECK(Place({}).empty());
  }

  TEST_CASE("The same crowd gives the same names in the same places twice")
  {
    const auto things = Crowd();
    const auto first = PlaceSmallNames(things, 10, 0, 0, 320, 168);
    const auto second = PlaceSmallNames(things, 10, 0, 0, 320, 168);
    REQUIRE(first.size() == things.size());
    REQUIRE(second.size() == things.size());
    for (size_t i = 0; i < things.size(); i++)
    {
      CAPTURE(i);
      CHECK(first[i].shown == second[i].shown);
      if (first[i].shown)
        CheckName(second[i], first[i].x, first[i].y);
    }
  }

  TEST_CASE("In a crowd of 60 the five heaviest show and all names clear icons and other names")
  {
    const auto things = Crowd();
    const auto names = PlaceSmallNames(things, 10, 0, 0, 320, 168);
    REQUIRE(names.size() == things.size());
    for (size_t i = 0; i < things.size(); i++)
    {
      CAPTURE(i);
      const auto& name = names[i];
      if (things[i].weight > 60)
        CHECK(name.shown);
      if (!name.shown)
        continue;

      const float width = things[i].width;
      CHECK(name.x >= 0);
      CHECK(name.y >= 0);
      CHECK(name.x + width <= 320);
      CHECK(name.y + 10 <= 168);
      for (size_t j = 0; j < things.size(); j++)
      {
        CAPTURE(j);
        const auto& icon = things[j];
        CHECK(Apart(name, width, icon.x - icon.half, icon.y - icon.half,
                    icon.x + icon.half, icon.y + icon.half));
        if (j < i && names[j].shown)
          CHECK(Apart(name, width, names[j].x, names[j].y, names[j].x + icon.width, names[j].y + 10));
      }
    }
  }
}
