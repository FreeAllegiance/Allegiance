// The five Modern maps, their doors and the checks before a map goes on the list.
#include "modernmaps.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <set>
#include <vector>

namespace
{
  const char* const files[] = {"mmhour", "mmnine", "mmcities", "mmriver", "mmroads"};
  const int sectors[] = {7, 9, 18, 22, 30};
  const int links[] = {8, 16, 32, 41, 49};
  const int hops[] = {4, 3, 6, 6, 8};

  // Drawing A numbers the sectors from 1.
  ModernMap HalfTurn(int n, const std::vector<ModernSector>& left, const std::vector<ModernLink>& pairs)
  {
    ModernMap map;
    map.sectors = left;
    if (n % 2)
      map.sectors.push_back({0, 0});
    for (auto p = left.rbegin(); p != left.rend(); ++p)
      map.sectors.push_back({-p->x, -p->y});

    for (auto pair : pairs)
    {
      map.links.push_back({pair.a - 1, pair.b - 1});
      if (pair.a + pair.b != n + 1)
        map.links.push_back({n - pair.b, n - pair.a});
    }
    return map;
  }

  ModernMap Drawing(int kind)
  {
    switch (kind)
    {
      case 0:
        return HalfTurn(7, {{-143,0}, {-71,48}, {-71,-48}},
          {{1,2}, {1,3}, {2,4}, {3,4}});
      case 1:
        return HalfTurn(9, {{-146,0}, {-84,51}, {-84,-51}, {-55,0}},
          {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {2,7}, {3,4}, {4,5}});
      case 2:
        return HalfTurn(18, {{-149,0}, {-120,45}, {-120,-45}, {-97,0}, {-75,54},
          {-75,-54}, {-55,17}, {-55,-23}, {-19,37}},
          {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {3,4}, {3,6}, {4,7},
           {4,8}, {5,7}, {5,9}, {6,8}, {6,10}, {7,8}, {7,9}, {8,10}});
      case 3:
        return HalfTurn(22, {{-152,0}, {-130,43}, {-130,-43}, {-104,0}, {-97,57},
          {-97,-57}, {-71,23}, {-71,-26}, {-52,60}, {-45,-60}, {-26,14}},
          {{1,2}, {1,3}, {1,4}, {2,4}, {2,5}, {3,4}, {3,6}, {4,7}, {4,8}, {5,7},
           {5,9}, {6,8}, {6,10}, {7,9}, {7,11}, {8,10}, {8,11}, {8,12}, {9,11}, {9,13}, {11,12}});
    }

    ModernMap roads;
    roads.sectors.push_back({-144, 0});
    for (int c = 0; c < 7; ++c)
      for (int r = 0; r < 4; ++r)
      {
        int i = 1 + 4 * c + r;
        roads.sectors.push_back({36 * (c - 3), 54 - 36 * r});
        if (c > 0)
          roads.links.push_back({i - 4, i});
        if (r > 0)
          roads.links.push_back({i - 1, i});
      }
    roads.sectors.push_back({144, 0});
    roads.links.insert(roads.links.end(), {{0,2}, {0,3}, {26,29}, {27,29}});
    return roads;
  }

  void CheckSizes(int kind, const ModernMap& map)
  {
    REQUIRE(map.sectors.size() == sectors[kind]);
    REQUIRE(map.links.size() == links[kind]);
  }

  using Graph = std::vector<std::set<int>>;

  Graph Neighbours(int kind, const ModernMap& map)
  {
    CheckSizes(kind, map);
    int n = sectors[kind];
    Graph graph(n);
    for (auto pair : map.links)
    {
      REQUIRE(pair.a >= 0);
      REQUIRE(pair.a < n);
      REQUIRE(pair.b >= 0);
      REQUIRE(pair.b < n);
      REQUIRE(pair.a != pair.b);
      REQUIRE(graph[pair.a].count(pair.b) == 0);
      graph[pair.a].insert(pair.b);
      graph[pair.b].insert(pair.a);
    }
    return graph;
  }

  int WalkFromHome(const Graph& graph)
  {
    REQUIRE_FALSE(graph.empty());
    std::vector<int> distance(graph.size(), -1);
    std::vector<int> queue = {0};
    distance[0] = 0;
    for (size_t i = 0; i < queue.size(); ++i)
    {
      int from = queue[i];
      for (int to : graph[from])
        if (distance[to] == -1)
        {
          distance[to] = distance[from] + 1;
          queue.push_back(to);
        }
    }
    CHECK(queue.size() == graph.size());
    return distance.back();
  }

  void CheckPoints(int kind, const ModernMap& map, const ModernMap& drawing, unsigned seed)
  {
    CheckSizes(kind, map);
    CheckSizes(kind, drawing);
    const int offset[] = {0, 1, 2, -2, -1};
    int n = sectors[kind];
    for (int i = 0; i < n; ++i)
    {
      auto p = map.sectors[i];
      auto opposite = map.sectors[n - 1 - i];
      REQUIRE(p.x >= -160);
      REQUIRE(p.x <= 160);
      REQUIRE(p.y >= -160);
      REQUIRE(p.y <= 160);
      CHECK(p.x + opposite.x == 0);
      CHECK(p.y + opposite.y == 0);
      CHECK(p.x == drawing.sectors[i].x);
      if (i > 0 && i < n / 2)
      {
        CHECK(p.y == drawing.sectors[i].y + offset[seed % 5]);
        seed /= 5;
      }
      else if (i == 0 || i == n - 1 - i)
        CHECK(p.y == drawing.sectors[i].y);

      for (int j = 0; j < i; ++j)
      {
        int dx = p.x - map.sectors[j].x;
        int dy = p.y - map.sectors[j].y;
        CHECK(dx * dx + dy * dy >= 900);
      }
    }
  }
}

TEST_SUITE("Modern maps")
{
  TEST_CASE("only the five exact file names have Modern kinds")
  {
    for (int kind = 0; kind < 5; ++kind)
      CHECK(ModernKind(files[kind]) == kind);
    CHECK(ModernKind(nullptr) == -1);
    for (auto file : {"", "mmhour2", "MMHOUR", "m2xhighway"})
      CHECK(ModernKind(file) == -1);
  }

  TEST_CASE("Modern rows are on by default and only offered for two teams")
  {
    CHECK(c_bModernMaps);
    for (int teams = 1; teams <= 3; ++teams)
    {
      for (auto file : {"mmhour2", "MMHOUR", "m2xhighway"})
      {
        CHECK(OfferMap(file, teams, false));
        CHECK(OfferMap(file, teams, true));
      }
      for (auto file : files)
      {
        CHECK(OfferMap(file, teams) == (teams == 2));
        CHECK(OfferMap(file, teams, true) == (teams == 2));
        CHECK_FALSE(OfferMap(file, teams, false));
      }
    }
  }

  TEST_CASE("seed zero matches Drawing A and the shortest routes home")
  {
    for (int kind = 0; kind < 5; ++kind)
    {
      CAPTURE(kind);
      auto map = MakeModernMap(kind, 0);
      auto drawing = Drawing(kind);
      CheckPoints(kind, map, drawing, 0);
      auto graph = Neighbours(kind, map);
      CHECK(graph == Neighbours(kind, drawing));
      CHECK(WalkFromHome(graph) == hops[kind]);
    }
  }

  TEST_CASE("unknown kinds give empty maps and never validate")
  {
    for (int kind : {-1, 5})
    {
      auto map = MakeModernMap(kind, 1);
      CHECK(map.sectors.empty());
      CHECK(map.links.empty());
      CHECK_FALSE(ValidModernMap(kind, map));
      CHECK_FALSE(ValidModernMap(kind, Drawing(0)));
    }
  }

  TEST_CASE("every seed joins all sectors and pairs every link")
  {
    for (int kind = 0; kind < 5; ++kind)
      for (unsigned seed = 0; seed < 1000; ++seed)
      {
        CAPTURE(kind);
        CAPTURE(seed);
        auto map = MakeModernMap(kind, seed);
        CHECK(ValidModernMap(kind, map));
        auto graph = Neighbours(kind, map);
        WalkFromHome(graph);
        int last = sectors[kind] - 1;
        for (int i = 0; i <= last; ++i)
        {
          CHECK(graph[i].size() >= 2);
          CHECK(graph[i].size() <= 5);
          for (int j : graph[i])
            CHECK(graph[last - i].count(last - j) == 1);
        }
      }
  }

  TEST_CASE("seed offsets keep opposite sectors apart and inside the map")
  {
    for (int kind = 0; kind < 5; ++kind)
    {
      auto drawing = Drawing(kind);
      auto zero = MakeModernMap(kind, 0);
      CheckSizes(kind, zero);
      for (unsigned seed = 0; seed < 1000; ++seed)
      {
        CAPTURE(kind);
        CAPTURE(seed);
        auto map = MakeModernMap(kind, seed);
        CheckPoints(kind, map, drawing, seed);
        if (seed == 1)
          CHECK(map.sectors[1].y == zero.sectors[1].y + 1);
      }
    }
  }

  TEST_CASE("a repeated seed gives the same points and links in the same order")
  {
    for (int kind = 0; kind < 5; ++kind)
      for (unsigned seed = 0; seed < 1000; ++seed)
      {
        CAPTURE(kind);
        CAPTURE(seed);
        auto map = MakeModernMap(kind, seed);
        MakeModernMap(kind, seed + 1);
        auto again = MakeModernMap(kind, seed);
        CheckSizes(kind, map);
        CheckSizes(kind, again);
        CHECK(map.seed == seed);
        CHECK(again.seed == map.seed);
        for (int i = 0; i < sectors[kind]; ++i)
        {
          CHECK(again.sectors[i].x == map.sectors[i].x);
          CHECK(again.sectors[i].y == map.sectors[i].y);
        }
        for (int i = 0; i < links[kind]; ++i)
        {
          CHECK(again.links[i].a == map.links[i].a);
          CHECK(again.links[i].b == map.links[i].b);
        }
      }
  }

  TEST_CASE("Hourglass home doors turn with the seed")
  {
    auto zero = MakeModernMap(0, 0);
    auto one = MakeModernMap(0, 1);
    CheckSizes(0, zero);
    CheckSizes(0, one);
    CHECK(ModernDegrees(zero, 0, 1) == 0);
    CHECK(ModernDegrees(zero, 0, 2) == 180);
    CHECK(ModernDegrees(zero, 0, 6) == -1);
    CHECK(ModernDegrees(one, 0, 1) == 1);
  }

  TEST_CASE("doors follow neighbour order and stay at least 72 degrees apart")
  {
    for (int kind = 0; kind < 5; ++kind)
      for (unsigned seed = 0; seed < 1000; ++seed)
      {
        CAPTURE(kind);
        CAPTURE(seed);
        auto map = MakeModernMap(kind, seed);
        auto graph = Neighbours(kind, map);
        int last = sectors[kind] - 1;
        for (int from = 0; from <= last; ++from)
        {
          std::vector<int> angles;
          int rank = 0;
          for (int to : graph[from])
          {
            int angle = ModernDegrees(map, from, to);
            REQUIRE(angle >= 0);
            REQUIRE(angle < 360);
            CHECK(ModernDegrees(map, last - from, last - to) == (angle + 180) % 360);
            // At the centre the upper neighbours get their angles from the lower ones.
            if (from < last - from || (from == last - from && to < from))
              CHECK(angle == (seed % 360 + rank * 360 / graph[from].size()) % 360);
            ++rank;
            for (int other : angles)
            {
              int gap = (360 + angle - other) % 360;
              CHECK(gap >= 72);
              CHECK(gap <= 288);
            }
            angles.push_back(angle);
          }
        }
      }
  }

  TEST_CASE("Hourglass needs the right kind, counts and distinct paired links")
  {
    CHECK_FALSE(ValidModernMap(0, ModernMap{}));
    auto good = Drawing(0);
    CheckSizes(0, good);
    REQUIRE(ValidModernMap(0, good));
    CHECK_FALSE(ValidModernMap(1, good));

    auto map = good;
    map.sectors.pop_back();
    CHECK_FALSE(ValidModernMap(0, map));
    map = good;
    map.links.pop_back();
    CHECK_FALSE(ValidModernMap(0, map));
    for (int endpoint : {-1, 7})
    {
      map = good;
      map.links[0].a = endpoint;
      CHECK_FALSE(ValidModernMap(0, map));
      map = good;
      map.links[0].b = endpoint;
      CHECK_FALSE(ValidModernMap(0, map));
    }
    map = good;
    map.links[0].b = map.links[0].a;
    CHECK_FALSE(ValidModernMap(0, map));
    map = good;
    map.links[1] = {map.links[0].b, map.links[0].a};
    CHECK_FALSE(ValidModernMap(0, map));
    map = good;
    map.links[4] = {1, 2}; // Replace 1-3, leaving 3-5 without its partner.
    CHECK_FALSE(ValidModernMap(0, map));
  }

  TEST_CASE("Hourglass rejects a shifted partner, out of bounds or crowded points")
  {
    auto good = Drawing(0);
    CheckSizes(0, good);
    REQUIRE(ValidModernMap(0, good));
    auto map = good;
    ++map.sectors[5].y;
    CHECK_FALSE(ValidModernMap(0, map));
    map = good;
    map.sectors[1].x = -161;
    map.sectors[5].x = 161;
    CHECK_FALSE(ValidModernMap(0, map));
    map = good;
    map.sectors[1] = {-14, 0};
    map.sectors[5] = {14, 0};
    CHECK_FALSE(ValidModernMap(0, map));
  }

  TEST_CASE("Hourglass rejects two components even with paired links")
  {
    auto map = Drawing(0);
    REQUIRE(ValidModernMap(0, map));
    map.links = {{0,1}, {1,5}, {5,6}, {0,5}, {1,6}, {2,3}, {3,4}, {4,2}};
    CHECK_FALSE(ValidModernMap(0, map));
  }

  TEST_CASE("Hourglass rejects homes only two hops apart")
  {
    auto map = Drawing(0);
    REQUIRE(ValidModernMap(0, map));
    map.links = {{0,3}, {3,6}, {0,1}, {5,6}, {1,2}, {4,5}, {2,3}, {3,4}};
    CHECK_FALSE(ValidModernMap(0, map));
  }
}
