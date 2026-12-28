// Room for names and their bars on the F3 map.
#include "markernames.h"
#include "doctest/doctest.h"

#include <cmath>
#include <utility>
#include <vector>

namespace
{
  const NameArea c_window = { 0.0f, 0.0f, 640.0f, 480.0f };
  const MarkerNameRoom c_room = { 5.0f, 20.0f, 16.0f, 1.0f / 60.0f, false };
  const MarkerNameLook c_start = { true, 0.0f, 0.0f, 1.0f, 0.0f };

  // One line of text, four pixels per bar and a pixel of edge on each side.
  MarkerNameBox Rock(float x, float y)
  {
    return { x, y, x + 76.0f, y + 30.0f, nameOfRock, 100.0f, size_t(1), x + 38.0f, y - 20.0f };
  }

  MarkerNameBox Miner(float x, float y, int rank = nameOfOurs)
  {
    return { x, y, x + 80.0f, y + 34.0f, rank, 100.0f, size_t(2), x + 40.0f, y - 20.0f };
  }

  NameArea Drawn(const MarkerNameBox& box, const MarkerNameLook& look)
  {
    CHECK(look.bPlace);
    CHECK(look.alpha > 0.0f);
    return { box.xMin + look.x, box.yMin + look.y, box.xMax + look.x, box.yMax + look.y };
  }

  bool Apart(const NameArea& a, const NameArea& b)
  {
    return a.xMax <= b.xMin || b.xMax <= a.xMin || a.yMax <= b.yMin || b.yMax <= a.yMin;
  }

  bool InWindow(const NameArea& area)
  {
    return area.xMin >= c_window.xMin && area.yMin >= c_window.yMin
        && area.xMax <= c_window.xMax && area.yMax <= c_window.yMax;
  }

  bool AtHome(const MarkerNameLook& look)
  {
    return look.x == 0.0f && look.y == 0.0f;
  }

  void CheckHome(const MarkerNameLook& look)
  {
    CHECK(AtHome(look));
    CHECK(look.line == 0.0f);
  }

  struct Map
  {
    MapNameShift rockShift, minerShift;
    MarkerNameLook rock = c_start, miner = c_start;

    void Frame(const MarkerNameBox& stone, const MarkerNameBox& ship, bool pointed, bool minerFirst = false)
    {
      std::vector<MapName> names = {
        { stone, &rockShift, size_t(0), pointed, c_start },
        { ship, &minerShift, size_t(1), false, c_start }
      };
      if (minerFirst)
      {
        std::swap(names[0], names[1]);
        names[0].index = size_t(0);
        names[1].index = size_t(1);
      }
      std::vector<NameArea> taken;
      SeparateMapNames(names, taken, size_t(0), c_window, c_room);
      REQUIRE(names.size() == size_t(2));
      CHECK(taken.size() == size_t(2));
      const size_t i = names[0].box.id == stone.id ? size_t(0) : size_t(1);
      rock = names[i].look;
      miner = names[1 - i].look;
      CHECK(Apart(Drawn(stone, rock), Drawn(ship, miner)));
    }
  };
}

TEST_SUITE("Names on the F3 map")
{
  TEST_CASE("A miner's name moves smoothly past the rock under the pointer")
  {
    Map map;
    for (int frame = 0; frame <= 160; frame++)
    {
      CAPTURE(frame);
      const float x = frame < 100 ? 300.0f - float(frame) : 200.0f;
      const MarkerNameLook before = map.miner;
      map.Frame(Rock(200.0f, 200.0f), Miner(x, 200.0f), true);
      CHECK(AtHome(map.rock));
      CHECK(std::fabs(map.miner.x - before.x) <= 3.0f);
      CHECK(std::fabs(map.miner.y - before.y) <= 3.0f);
    }
    CHECK(map.miner.line > 0.0f);
  }

  TEST_CASE("The miner's bars move up six pixels to clear the rock even when the text fits")
  {
    Map map;
    map.Frame(Rock(200.0f, 200.0f), Miner(200.0f, 224.0f), true);
    CHECK(AtHome(map.rock));
    CHECK(map.miner.x == 0.0f);
    CHECK(map.miner.y == 6.0f);
  }

  TEST_CASE("The marked miner's name stays aside while the pointer fades from the rock")
  {
    MarkerNameLook first = c_start;
    for (bool minerFirst : { false, true })
    {
      Map map;
      for (int frame = 0; frame <= 12; frame++)
      {
        CAPTURE(frame);
        map.Frame(Rock(200.0f, 200.0f), Miner(200.0f, 200.0f, nameOfMarked), true, minerFirst);
        CHECK(AtHome(map.rock));
        CHECK_FALSE(AtHome(map.miner));
        CHECK(map.miner.line == 1.0f);
        if (!minerFirst && frame == 0)
          first = map.miner;
        CHECK(map.miner.x == first.x);
        CHECK(map.miner.y == first.y);
      }
      for (int frame = 13; frame <= 72; frame++)
      {
        CAPTURE(frame);
        const MarkerNameLook beforeMiner = map.miner;
        const MarkerNameLook beforeRock = map.rock;
        map.Frame(Rock(200.0f, 200.0f), Miner(200.0f, 200.0f, nameOfMarked), false, minerFirst);
        CHECK(std::fabs(map.miner.x - beforeMiner.x) <= 3.0f);
        CHECK(std::fabs(map.miner.y - beforeMiner.y) <= 3.0f);
        CHECK(std::fabs(map.rock.x - beforeRock.x) <= 3.0f);
        CHECK(std::fabs(map.rock.y - beforeRock.y) <= 3.0f);
      }
      CheckHome(map.miner);
      CHECK_FALSE(AtHome(map.rock));
    }
  }

  TEST_CASE("A rock gives way to the selected miner even under the pointer and to a marked miner otherwise")
  {
    for (bool pointed : { true, false })
    {
      Map map;
      map.Frame(Rock(200.0f, 200.0f), Miner(200.0f, 200.0f, pointed ? nameOfTarget : nameOfMarked), pointed);
      CHECK(AtHome(map.miner));
      CHECK_FALSE(AtHome(map.rock));
    }
  }

  TEST_CASE("Both names and all their bars stay fully visible at opposite corners of the map")
  {
    for (bool topRight : { true, false })
    {
      Map map;
      const float x = topRight ? 560.0f : 0.0f;
      const float y = topRight ? 446.0f : 0.0f;
      const MarkerNameBox rock = Rock(x, y);
      const MarkerNameBox miner = Miner(x, y);
      map.Frame(rock, miner, false);
      CHECK(InWindow(Drawn(rock, map.rock)));
      CHECK(InWindow(Drawn(miner, map.miner)));
      CHECK(map.rock.alpha == 1.0f);
      CHECK(map.miner.alpha == 1.0f);
    }
  }

  TEST_CASE("The rock's name travels steadily beside the miner and returns when they part")
  {
    Map map;
    map.Frame(Rock(200.0f, 200.0f), Miner(200.0f, 200.0f), false);
    const MarkerNameLook first = map.rock;
    CHECK_FALSE(AtHome(first));
    for (int frame = 1; frame <= 100; frame++)
    {
      const float x = 200.0f + float(frame);
      map.Frame(Rock(x, 200.0f), Miner(x, 200.0f), false, frame % 2 != 0);
      CHECK(map.rock.x == first.x);
      CHECK(map.rock.y == first.y);
    }
    for (int frame = 0; frame < 60; frame++)
      map.Frame(Rock(300.0f, 200.0f), Miner(460.0f, 200.0f), false, frame % 2 == 0);
    CheckHome(map.rock);
    CheckHome(map.miner);
  }

  TEST_CASE("The miner's name clears fading text and returns when the text is gone")
  {
    const NameArea fading = { 200.0f, 200.0f, 276.0f, 222.0f };
    MapNameShift shift;
    for (int frame = 0; frame < 12 + 30; frame++)
    {
      const MarkerNameBox miner = Miner(200.0f, 200.0f);
      std::vector<MapName> names = { { miner, &shift, size_t(0), false, c_start } };
      std::vector<NameArea> taken;
      if (frame < 12)
        taken.push_back(fading);
      SeparateMapNames(names, taken, size_t(0), c_window, c_room);
      REQUIRE(names.size() == size_t(1));
      const NameArea drawn = Drawn(miner, names[0].look);
      if (frame < 12)
        CHECK(Apart(drawn, fading));
      if (frame == 41)
        CheckHome(names[0].look);
    }
  }

  TEST_CASE("Names five pixels apart stay still without lines even under the pointer")
  {
    for (bool pointed : { false, true })
    {
      Map map;
      for (int frame = 0; frame < 120; frame++)
      {
        map.Frame(Rock(200.0f, 200.0f), Miner(281.0f, 200.0f), pointed);
        CheckHome(map.rock);
        CheckHome(map.miner);
      }
    }
  }
}
