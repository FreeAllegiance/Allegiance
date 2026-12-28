// Room for marker names at the edges of the cockpit window.
#include "markernames.h"
#include "doctest/doctest.h"

namespace
{
  const NameArea c_window = { 0, 0, 1280, 720 };
  const MarkerNameRoom c_room = { 4, 20, 16, 1.0f / 60.0f, true };
  const MarkerNameLook c_start = { true, 0, 0, 1, 0 };
  enum Edge { Left, Right, Top };

  bool Apart(const NameArea& a, const NameArea& b)
  {
    return a.xMax <= b.xMin || b.xMax <= a.xMin || a.yMax <= b.yMin || b.yMax <= a.yMin;
  }

  bool Home(const MarkerNameLook& look)
  {
    return look.bPlace && look.alpha > 0 && look.x == 0 && look.y == 0;
  }

  struct Flight
  {
    Edge edge;
    std::vector<MarkerNameBox> boxes;
    std::vector<NameArea> panels;
    MapNameShift shifts[12];
    MarkerNameLook looks[12];

    explicit Flight(Edge side) : edge(side) {}

    // Along the edge, measured from the left or from the bottom.
    void Add(float along, int rank, float distance, float width = 48, float height = 32)
    {
      const float x = edge == Top ? along : edge == Left ? 0 : c_window.xMax - width;
      const float y = edge == Top ? c_window.yMax - height : along;
      const float mx = edge == Top ? x + width / 2 : edge == Left ? 0 : c_window.xMax;
      const float my = edge == Top ? c_window.yMax : y + height / 2;
      looks[boxes.size()] = c_start;
      boxes.push_back({ x, y, x + width, y + height, rank, distance, boxes.size() + 1, mx, my });
    }

    void Pair(int rank = nameOfOurs)
    {
      Add(300, nameOfOurs, 100);
      Add(edge == Top ? 346.0f : 330.0f, rank, 200);
    }

    NameArea Drawn(size_t i) const
    {
      const MarkerNameBox& box = boxes[i];
      const MarkerNameLook& look = looks[i];
      return { box.xMin + look.x, box.yMin + look.y, box.xMax + look.x, box.yMax + look.y };
    }

    void Frame(const MarkerNameLook& start = c_start)
    {
      std::vector<MapName> names;
      for (size_t i = 0; i < boxes.size(); ++i)
        names.push_back({ boxes[i], &shifts[i], i, false, start });
      std::vector<NameArea> taken = panels;
      SeparateFlightNames(names, taken, c_window, c_room);
      REQUIRE(names.size() == boxes.size());
      for (const MapName& name : names)
      {
        const size_t i = name.index;
        REQUIRE(i < boxes.size());
        const MarkerNameLook& look = name.look;
        const float dx = look.x - looks[i].x, dy = look.y - looks[i].y;
        REQUIRE(dx * dx + dy * dy <= 36);
        const float reach = 2 * (boxes[i].yMax - boxes[i].yMin);
        REQUIRE(look.x * look.x + look.y * look.y <= reach * reach);
        looks[i] = look;
        if (look.alpha > 0)
        {
          const NameArea row = Drawn(i);
          REQUIRE(row.xMin >= c_window.xMin);
          REQUIRE(row.xMax <= c_window.xMax);
          REQUIRE(row.yMin >= c_window.yMin);
          REQUIRE(row.yMax <= c_window.yMax);
          for (const NameArea& panel : panels)
            REQUIRE(Apart(row, panel));
        }
      }
    }

    void CheckPair(size_t winner) const
    {
      REQUIRE(Home(looks[winner]));
      const MarkerNameLook& moved = looks[1 - winner];
      REQUIRE(moved.bPlace);
      REQUIRE(moved.alpha > 0);
      CHECK(Apart(Drawn(0), Drawn(1)));
      REQUIRE((edge == Top ? moved.y : moved.x) == 0);
    }
  };
}

TEST_SUITE("Names in flight")
{
  TEST_CASE("A clear name keeps its whole look")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Add(300, nameOfOurs, 100);
        const MarkerNameLook start = { true, edge == Right ? -3.0f : 3.0f, -4, 0.65f, 0.25f };
        flight.Frame(start);
        const MarkerNameLook& look = flight.looks[0];
        CHECK(look.bPlace == start.bPlace);
        CHECK(look.x == start.x);
        CHECK(look.y == start.y);
        CHECK(look.alpha == start.alpha);
        CHECK(look.line == start.line);
      }
  }

  TEST_CASE("A farther name of higher rank stays and the nearer row slides along the edge")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Pair(nameOfMarked);
        flight.Frame();
        flight.CheckPair(1);
      }
  }

  TEST_CASE("At equal rank the nearer name stays even when it comes last")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Pair();
        flight.boxes[1].distance = 50;
        flight.Frame();
        flight.CheckPair(1);
      }
  }

  TEST_CASE("Rows starting together part by at most six pixels per name per frame")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Add(300, nameOfMarked, 200);
        flight.Add(300, nameOfOurs, 100);
        for (int frame = 0; frame < 60; ++frame)
        {
          CAPTURE(frame);
          flight.Frame();
          REQUIRE(Home(flight.looks[0]));
          REQUIRE((edge == Top ? flight.looks[1].y : flight.looks[1].x) == 0);
        }
        flight.CheckPair(0);
      }
  }

  TEST_CASE("At a corner both rows fit along the edge inside the window")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Add(0, nameOfOurs, 100);
        flight.Add(0, nameOfMarked, 200);
        for (int frame = 0; frame < 60; ++frame)
          flight.Frame();
        flight.CheckPair(1);
      }
  }

  TEST_CASE("A panel rules out one way along the edge")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        for (bool reverse : { false, true })
        {
          Flight pair(edge);
          pair.Add(300, nameOfOurs, 100);
          pair.Add(300, nameOfMarked, 200);
          if (edge == Top)
            pair.panels.push_back(reverse ? NameArea{ 348, 600, 500, 720 } : NameArea{ 150, 600, 300, 720 });
          else
            pair.panels.push_back(reverse ? NameArea{ 0, 332, 1280, 500 } : NameArea{ 0, 150, 1280, 300 });
          for (int frame = 0; frame < 60; ++frame)
            pair.Frame();
          pair.CheckPair(1);
        }
      }
  }

  TEST_CASE("A row with no place within twice its height fades within a second and stays gone")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        // The nearest exit along the edge is 48 pixels away. This row can go only 40.
        flight.Add(300, nameOfOurs, 100, 48, 20);
        flight.Add(edge == Top ? 300.0f : 272.0f, nameOfMarked, 200, 48, 76);
        for (int frame = 1; frame <= 120; ++frame)
        {
          CAPTURE(frame);
          const float before = flight.looks[0].alpha;
          flight.Frame();
          REQUIRE(Home(flight.looks[1]));
          const MarkerNameLook& look = flight.looks[0];
          CHECK_FALSE(look.bPlace);
          REQUIRE(look.alpha >= 0);
          REQUIRE(look.alpha <= before);
          if (frame >= 60)
            CHECK(look.alpha == 0);
        }
      }
  }

  TEST_CASE("Changing which name is nearer every four frames does not change who stays")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Pair();
        for (int frame = 0; frame < 120; ++frame)
        {
          CAPTURE(frame);
          flight.boxes[1].distance = frame / 4 % 2 ? 50.0f : 200.0f;
          flight.Frame();
          flight.CheckPair(0);
        }
      }
  }

  TEST_CASE("The other name takes the place only after half a second nearer")
  {
    for (Edge edge : { Left, Right, Top })
      SUBCASE(edge == Left ? "Left" : edge == Right ? "Right" : "Top")
      {
        Flight flight(edge);
        flight.Pair();
        flight.Frame();
        flight.CheckPair(0);
        flight.boxes[1].distance = 50;
        for (int frame = 1; frame <= 31; ++frame)
        {
          CAPTURE(frame);
          flight.Frame();
          if (frame < 30)
            flight.CheckPair(0);
        }
        flight.CheckPair(1);
      }
  }

  TEST_CASE("After two seconds twelve names at one edge show the highest rank and no overlaps")
  {
    Flight flight(Left);
    for (int i = 0; i < 12; ++i)
      flight.Add(300 + float(i % 3), i == 7 ? nameOfTarget : nameOfOurs, 100 + float(i));
    for (int frame = 0; frame < 120; ++frame)
      flight.Frame();
    CHECK(flight.looks[7].bPlace);
    CHECK(flight.looks[7].alpha > 0);
    for (size_t i = 0; i < flight.boxes.size(); ++i)
      for (size_t j = 0; j < i; ++j)
        if (flight.looks[i].alpha > 0 && flight.looks[j].alpha > 0)
        {
          CAPTURE(i);
          CAPTURE(j);
          CHECK(Apart(flight.Drawn(i), flight.Drawn(j)));
        }
  }
}
