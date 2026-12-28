// Room for icons under the names on the F3 map.
#include "markernames.h"
#include "doctest/doctest.h"

#include <cmath>
#include <vector>

namespace
{
  const NameArea c_window = { 0.0f, 0.0f, 640.0f, 480.0f };
  const MarkerNameRoom c_room = { 5.0f, 20.0f, 16.0f, 1.0f / 60.0f, false };
  const MarkerNameLook c_start = { true, 0.0f, 0.0f, 1.0f, 0.0f };

  MarkerNameBox Row(float x, float y, int rank)
  {
    const float height = rank == nameOfRock ? 30.0f : 34.0f;
    return { x, y, x + 80.0f, y + height, rank, 100.0f, 0, x + 40.0f, y - 20.0f };
  }

  NameArea Icon(const MarkerNameBox& box, const MarkerNameRoom& room = c_room)
  {
    const float half = 0.4f * room.symbol;
    return { box.xMarker - half, box.yMarker - half, box.xMarker + half, box.yMarker + half };
  }

  bool Apart(const NameArea& a, const NameArea& b)
  {
    return a.xMax <= b.xMin || b.xMax <= a.xMin || a.yMax <= b.yMin || b.yMax <= a.yMin;
  }

  void CheckHome(const MarkerNameLook& look)
  {
    CHECK(look.x == 0.0f);
    CHECK(look.y == 0.0f);
    CHECK(look.line == 0.0f);
  }

  struct Map
  {
    MapNameShift shifts[10];
    std::vector<MapName> home;
    MarkerNameLook looks[10];

    size_t Add(MarkerNameBox box, bool keep)
    {
      const size_t i = home.size();
      box.id = i + 1;
      home.push_back({ box, &shifts[i], i, false, c_start, keep });
      return i;
    }

    void Frame(const NameArea& window = c_window, const MarkerNameRoom& room = c_room)
    {
      std::vector<MapName> names = home;
      std::vector<NameArea> taken;
      SeparateMapNames(names, taken, size_t(0), window, room);
      REQUIRE(names.size() == home.size());
      for (const MapName& name : names)
      {
        REQUIRE(name.index < home.size());
        looks[name.index] = name.look;
        CHECK(name.look.bPlace);
        CHECK(name.look.alpha > 0.0f);
      }
    }

    NameArea Drawn(size_t i) const
    {
      const MarkerNameBox& box = home[i].box;
      const MarkerNameLook& look = looks[i];
      return { box.xMin + look.x, box.yMin + look.y, box.xMax + look.x, box.yMax + look.y };
    }
  };
}

TEST_SUITE("Icons on the F3 map")
{
  TEST_CASE("The miner's name clears the star of a base even when the miner goes first")
  {
    Map map;
    const size_t miner = map.Add(Row(200, 200, nameOfTarget), true);
    const size_t base = map.Add(Row(200, 252, nameOfOurs), true);
    map.Frame();
    CHECK(Apart(map.Drawn(miner), Icon(map.home[base].box)));
    CHECK(Apart(map.Drawn(miner), Icon(map.home[miner].box)));
    CHECK(Apart(map.Drawn(miner), map.Drawn(base)));
    CheckHome(map.looks[base]);
  }

  TEST_CASE("A miner giving way to another name stays off its own icon")
  {
    Map map;
    const size_t miner = map.Add(Row(200, 200, nameOfOurs), true);
    const size_t target = map.Add(Row(200, 210, nameOfTarget), false);
    map.Frame();
    CheckHome(map.looks[target]);
    CHECK(Apart(map.Drawn(miner), map.Drawn(target)));
    CHECK(Apart(map.Drawn(miner), Icon(map.home[miner].box)));
  }

  TEST_CASE("An ordinary rock's name clears the edge of a base icon")
  {
    Map map;
    const size_t rock = map.Add(Row(200, 200, nameOfRock), false);
    const size_t base = map.Add(Row(200, 256, nameOfOurs), true);
    map.Frame();
    CHECK(Apart(map.Drawn(rock), Icon(map.home[base].box)));
    CHECK(Apart(map.Drawn(rock), map.Drawn(base)));
  }

  TEST_CASE("An ordinary rock's icon moves nobody")
  {
    Map map;
    const size_t miner = map.Add(Row(200, 200, nameOfOurs), true);
    const size_t rock = map.Add(Row(200, 252, nameOfRock), false);
    map.Frame();
    CheckHome(map.looks[miner]);
    CheckHome(map.looks[rock]);
  }

  TEST_CASE("A lone name beside its icon stays still without a line")
  {
    Map map;
    const size_t miner = map.Add(Row(200, 200, nameOfOurs), true);
    for (int frame = 0; frame < 60; frame++)
    {
      map.Frame();
      CheckHome(map.looks[miner]);
    }
  }

  TEST_CASE("A name may still touch its own icon if it did from the start")
  {
    Map map;
    MarkerNameBox miner = Row(200, 200, nameOfOurs);
    miner.yMarker = 196;
    const size_t i = map.Add(miner, true);
    map.Frame();
    CheckHome(map.looks[i]);
  }

  TEST_CASE("When an icon covers four lines in every direction the nearest gap between names wins")
  {
    Map map;
    MarkerNameRoom room = c_room;
    room.symbol = 225.0f;
    MarkerNameBox base = Row(200, 320, nameOfOurs);
    base.yMarker = 215;
    map.Add(base, true);
    const size_t target = map.Add(Row(200, 194, nameOfTarget), false);
    const size_t rock = map.Add(Row(200, 200, nameOfRock), false);
    map.Frame(c_window, room);
    CheckHome(map.looks[target]);
    CHECK(map.looks[rock].x == 0.0f);
    CHECK(map.Drawn(rock).yMin == map.Drawn(target).yMax);
    CHECK_FALSE(Apart(map.Drawn(rock), Icon(base, room)));
  }

  TEST_CASE("Ten names in 200 by 200 pixels stay close and clear of one another")
  {
    Map map;
    const NameArea window = { 0, 0, 200, 200 };
    for (int i = 0; i < 10; i++)
      map.Add(Row(i % 2 ? 110.0f : 10.0f, 80, nameOfRock), true);
    map.Frame(window);
    for (size_t i = 0; i < map.home.size(); i++)
    {
      CAPTURE(i);
      const NameArea row = map.Drawn(i);
      CHECK(row.xMin >= window.xMin);
      CHECK(row.yMin >= window.yMin);
      CHECK(row.xMax <= window.xMax);
      CHECK(row.yMax <= window.yMax);
      CHECK(std::fabs(map.looks[i].x) <= 4 * c_room.line + row.xMax - row.xMin);
      CHECK(std::fabs(map.looks[i].y) <= 4 * c_room.line + row.yMax - row.yMin);
      for (size_t j = 0; j < i; j++)
        CHECK(Apart(row, map.Drawn(j)));
    }
  }

  TEST_CASE("A miner's name moves at most three pixels per frame as a base icon comes and goes")
  {
    Map map;
    const size_t miner = map.Add(Row(200, 200, nameOfOurs), true);
    const size_t base = map.Add(Row(200, 270, nameOfTarget), true);
    map.Frame();
    CheckHome(map.looks[miner]);
    for (int frame = 1; frame <= 60; frame++)
    {
      CAPTURE(frame);
      const MarkerNameLook before = map.looks[miner];
      const int travel = std::min(18, std::min(frame, 60 - frame));
      MarkerNameBox& box = map.home[base].box;
      box.yMin = 270.0f - float(travel);
      box.yMax = box.yMin + 34.0f;
      box.yMarker = box.yMin - 20.0f;
      map.Frame();
      const float dx = map.looks[miner].x - before.x;
      const float dy = map.looks[miner].y - before.y;
      CHECK(dx * dx + dy * dy <= 9.0f);
      if (frame == 30)
        CHECK(Apart(map.Drawn(miner), Icon(box)));
    }
    CheckHome(map.looks[miner]);
  }
}
