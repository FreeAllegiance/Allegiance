// The names at the markers in space with the Modern style: how large they are, and that they keep off the panels and off each
// other.
// The rules are in src/Inc/markernames.h and the client calls them to draw the names (src/WinTrek/radarimage.cpp).
#include "markernames.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
  // A name of 100 x 40 pixels, two lines of text. Its marker is in the middle under it.
  MarkerNameBox Name(size_t id, float x, float y, int rank = nameOfOther, float distance = 100)
  {
    return { x, y, x + 100.0f, y + 40.0f, rank, distance, id, x + 50.0f, y - 20.0f };
  }

  typedef std::vector<MarkerNameBox> Boxes;
  typedef std::vector<bool> Drawn;
  typedef std::vector<NameArea> Areas;

  // A window of 1600 x 900 pixels, from its middle, and a panel at its right edge
  const NameArea c_window = { -800, -450, 800, 450 };
  const NameArea c_right = { 500, -420, 800, 100 };

  bool IsAt(const MarkerNameBox& box, float x, float y)
  {
    return box.xMin == x && box.yMin == y && box.xMax == x + 100 && box.yMax == y + 40;
  }

  // One frame, as long as everything needs to come to its place unless a test needs another. Which of the names have a place?
  Drawn Arrange(MarkerNameArranger& arranger, Boxes& boxes, const Areas& panels, float gap, float seconds = 1.0f, bool bFlying = false)
  {
    Drawn drawn;
    for (const MarkerNameLook& look : arranger.Arrange(boxes, panels, c_window, { gap, 20, 16, seconds, bFlying }))
      drawn.push_back(look.bPlace);
    return drawn;
  }

  Drawn Arrange(Boxes& boxes, const Areas& panels, float gap)
  {
    MarkerNameArranger arranger;
    return Arrange(arranger, boxes, panels, gap);
  }

  bool IsSame(const NameArea& a, const NameArea& b)
  {
    return a.xMin == b.xMin && a.yMin == b.yMin && a.xMax == b.xMax && a.yMax == b.yMax;
  }
}

TEST_SUITE("Marker names")
{
  // GetMarkerNameHeight(widthWindow, heightWindow)

  TEST_CASE("the names grow with the window's height")
  {
    CHECK(GetMarkerNameHeight(1920.0f, 1080.0f) == 22);
    CHECK(GetMarkerNameHeight(2560.0f, 1440.0f) == 29);
    CHECK(GetMarkerNameHeight(3840.0f, 2160.0f) == 44);
  }

  TEST_CASE("a wider window of the same height has names of the same size")
  {
    CHECK(GetMarkerNameHeight(3440.0f, 1440.0f) == 29);
  }

  TEST_CASE("a narrow window follows its width")
  {
    CHECK(GetMarkerNameHeight(1280.0f, 1440.0f) == 20);
  }

  TEST_CASE("the names are never lower than 17 pixels")
  {
    CHECK(GetMarkerNameHeight(1366.0f, 768.0f) == 17);
    CHECK(GetMarkerNameHeight(1024.0f, 768.0f) == 17);
    CHECK(GetMarkerNameHeight(800.0f, 600.0f) == 17);
    CHECK(GetMarkerNameHeight(0.0f, 0.0f) == 17);
  }

  // KeepBetween(start, size, low, high)

  TEST_CASE("a name that would leave the window is moved back to its edge")
  {
    CHECK(KeepBetween(950.0f, 100.0f, -1000.0f, 1000.0f) == 900.0f);
    CHECK(KeepBetween(-1020.0f, 100.0f, -1000.0f, 1000.0f) == -1000.0f);
    CHECK(KeepBetween(300.0f, 100.0f, -1000.0f, 1000.0f) == 300.0f);
  }

  TEST_CASE("a name that is wider than the window starts at its left edge")
  {
    CHECK(KeepBetween(0.0f, 300.0f, -100.0f, 100.0f) == -100.0f);
  }

  // AddNameArea(areas, area)

  TEST_CASE("what a panel draws inside of its box adds nothing")
  {
    Areas areas;
    AddNameArea(areas, { 10, 10, 200, 100 });
    AddNameArea(areas, { 20, 20, 90, 40 });
    AddNameArea(areas, { 10, 10, 200, 100 });
    REQUIRE(areas.size() == 1);
    CHECK(IsSame(areas[0], { 10, 10, 200, 100 }));
  }

  TEST_CASE("a box that is drawn over smaller things takes their place, and one that only touches them doesn't")
  {
    Areas areas;
    AddNameArea(areas, { 20, 20, 90, 40 });
    AddNameArea(areas, { 20, 50, 250, 70 });
    AddNameArea(areas, { 10, 10, 200, 100 });
    REQUIRE(areas.size() == 2);
    CHECK(IsSame(areas[0], { 20, 50, 250, 70 }));
    CHECK(IsSame(areas[1], { 10, 10, 200, 100 }));
  }

  TEST_CASE("something without a size, such as what is cut off, adds nothing")
  {
    Areas areas;
    AddNameArea(areas, { 10, 10, 10, 100 });
    AddNameArea(areas, { 10, 100, 200, 10 });
    CHECK(areas.empty());
  }

  // GetAreaAround(areas)

  TEST_CASE("lines of text make one block, with the gaps between them")
  {
    CHECK(IsSame(GetAreaAround({ { 20, 10, 200, 30 }, { 40, 60, 260, 80 }, { 22, 35, 90, 55 } }), { 20, 10, 260, 80 }));
    CHECK(IsSame(GetAreaAround({ { 20, 10, 200, 30 } }), { 20, 10, 200, 30 }));
  }

  // KeepsNamesOff(red, green, blue, alpha)

  TEST_CASE("a clear area keeps no names off, unless it is white, which says that it does")
  {
    CHECK(KeepsNamesOff(0.0f, 0.0f, 0.0f, 0.88f));
    CHECK(KeepsNamesOff(0.2f, 0.4f, 0.4f, 0.01f));
    CHECK_FALSE(KeepsNamesOff(0.0f, 0.0f, 0.0f, 0.0f));
    CHECK_FALSE(KeepsNamesOff(0.2f, 0.4f, 0.4f, 0.0f));
    CHECK(KeepsNamesOff(1.0f, 1.0f, 1.0f, 0.0f));
  }

  // GetAreaFromMiddle(area, xMiddle, yMiddle, heightWindow, gap)

  TEST_CASE("a panel at the top left of the window is up and left from the middle, with the gap around it")
  {
    CHECK(IsSame(GetAreaFromMiddle({ 20, 30, 320, 130 }, 800, 450, 900, 5), { -785, 315, -475, 425 }));
  }

  TEST_CASE("a panel between pixels takes all the pixels that it touches")
  {
    CHECK(IsSame(GetAreaFromMiddle({ 20.5f, 30.25f, 319.5f, 129.75f }, 800, 450, 900, 0), { -780, 320, -480, 420 }));
  }

  // MarkerNameArranger::Arrange(boxes, panels, window, room), without a gap unless a test needs one

  TEST_CASE("the name of a marker under a panel isn't drawn, and one beside the panel moves off it")
  {
    Boxes boxes = { Name(1, 600, 0), Name(2, 401, -100), Name(3, 400, 0), Name(4, 600, 121) };
    CHECK(Arrange(boxes, { c_right }, 0) == Drawn{ false, true, true, true });
    CHECK(IsAt(boxes[1], 400, -100));
    CHECK(IsAt(boxes[2], 400, 0));      // beside it
    CHECK(IsAt(boxes[3], 600, 121));    // over it
  }

  TEST_CASE("a name between two lines of a block isn't drawn, and the target moves out of the block")
  {
    const Areas block = { GetAreaAround({ { -780, 380, -500, 420 }, { -780, 250, -400, 290 } }) };
    Boxes boxes = { Name(1, -700, 310), Name(2, -700, 310, nameOfTarget) };
    CHECK(Arrange(boxes, block, 0) == Drawn{ false, true });
    CHECK(IsAt(boxes[1], -700, 210));
  }

  TEST_CASE("without panels and other names all names stay where they are")
  {
    Boxes boxes = { Name(1, 600, 0), Name(2, -800, -450, nameOfTarget) };
    CHECK(Arrange(boxes, {}, 0) == Drawn{ true, true });
    CHECK(IsAt(boxes[0], 600, 0));
    CHECK(IsAt(boxes[1], -800, -450));
    boxes.clear();
    CHECK(Arrange(boxes, { c_right }, 0) == Drawn{});
  }

  TEST_CASE("the target and an order on a panel move beside it, the shortest way")
  {
    Boxes boxes = { Name(1, 600, -200, nameOfTarget), Name(2, 700, 80, nameOfOrder) };
    CHECK(Arrange(boxes, { c_right }, 0) == Drawn{ true, true });
    CHECK(IsAt(boxes[0], 400, -200));
    CHECK(IsAt(boxes[1], 700, 100));
  }

  TEST_CASE("the target doesn't move out of the window, or from one panel onto the next")
  {
    // Down is the shortest way, but there is no room under the panel. To the left there is another one.
    Boxes boxes = { Name(1, 700, -390, nameOfTarget) };
    CHECK(Arrange(boxes, { c_right }, 0) == Drawn{ true });
    CHECK(IsAt(boxes[0], 400, -390));

    boxes = { Name(1, 700, -390, nameOfTarget) };
    CHECK(Arrange(boxes, { c_right, { 0, -450, 490, -300 } }, 0) == Drawn{ true });
    CHECK(IsAt(boxes[0], 400, -300));
  }

  TEST_CASE("a target in a corner between two panels moves both ways")
  {
    Boxes boxes = { Name(1, 650, -400, nameOfTarget) };
    CHECK(Arrange(boxes, { { 0, -450, 800, -300 }, { 600, -450, 800, 450 } }, 0) == Drawn{ true });
    CHECK(IsAt(boxes[0], 500, -300));
  }

  TEST_CASE("the target is drawn even where there is no free place")
  {
    Boxes boxes = { Name(1, 0, 0, nameOfTarget), Name(2, 0, 0) };
    CHECK(Arrange(boxes, { c_window }, 0) == Drawn{ true, false });
    CHECK(IsAt(boxes[0], 0, 0));
  }

  TEST_CASE("of two names on each other the one that matters more stays and the other moves, whatever their order is")
  {
    const struct { int rank; float distance; int rankOther; float distanceOther; } cases[] = {
      { nameOfOther, 100, nameOfOther, 500 },       // the nearer one
      { nameOfOther, 5000, nameOfRock, 100 },       // a ship or a base before a rock
      { nameOfRock, 5000, nameOfAge, 100 },
      { nameOfOurs, 5000, nameOfOther, 100 },       // our own thing before that of others
      { nameOfOurs, 100, nameOfOurs, 500 },
      { nameOfMarked, 5000, nameOfOurs, 100 },      // an enemy with our flag before the ships that chase it
      { nameOfOrder, 5000, nameOfMarked, 100 },
      { nameOfOrder, 5000, nameOfOurs, 100 },
      { nameOfTarget, 5000, nameOfOurs, 100 },
    };
    for (const auto& c : cases)
    {
      Boxes boxes = { Name(1, 0, 0, c.rank, c.distance), Name(2, 50, 20, c.rankOther, c.distanceOther) };
      CHECK(Arrange(boxes, {}, 0) == Drawn{ true, true });
      CHECK(IsAt(boxes[0], 0, 0));
      CHECK_FALSE(IsOnArea(boxes[1], { { 0, 0, 100, 40 } }));
      CHECK(GetWayToMarker(boxes[1]) <= 20.0f + 20.0f);     // as near as its own place, or a line farther
      boxes = { Name(2, 50, 20, c.rankOther, c.distanceOther), Name(1, 0, 0, c.rank, c.distance) };
      CHECK(Arrange(boxes, {}, 0) == Drawn{ true, true });
      CHECK(IsAt(boxes[1], 0, 0));
    }
  }

  TEST_CASE("a name that moves doesn't lie on markers, unless there is no other place")
  {
    // Down is the nearest place, but there are markers
    Boxes boxes = { Name(1, 0, 0), Name(2, 0, 10, nameOfRock), Name(3, 30, -60), Name(4, -30, -60) };
    CHECK(Arrange(boxes, {}, 0) == Drawn{ true, true, true, true });
    CHECK(IsAt(boxes[0], 0, 0));
    for (const MarkerNameBox& marker : boxes)
      CHECK_FALSE(IsOnArea(boxes[1], { { marker.xMarker - 8, marker.yMarker - 8, marker.xMarker + 8, marker.yMarker + 8 } }));
  }

  TEST_CASE("names side by side are both drawn if the gap is between them, and names under each other need none")
  {
    Boxes boxes = { Name(1, 0, 0), Name(2, 106, 0), Name(3, 0, 40) };
    CHECK(Arrange(boxes, {}, 6) == Drawn{ true, true, true });
    CHECK(IsAt(boxes[1], 106, 0));
    CHECK(IsAt(boxes[2], 0, 40));
    boxes = { Name(1, 0, 0), Name(2, 105, 0, nameOfOther, 500) };
    CHECK(Arrange(boxes, {}, 6) == Drawn{ true, true });
    CHECK(IsAt(boxes[1], 109, 0));      // and half a gap more, so that it doesn't have to move again at once
  }

  TEST_CASE("a name without a place takes no other name's place")
  {
    // The second has no room between the two others, which don't touch each other
    const Areas panels = { { -800, 40, 800, 450 }, { -800, -450, 800, 0 } };
    Boxes boxes = { Name(1, 0, 0, nameOfOrder, 100), Name(2, 60, 0, nameOfOther, 200), Name(3, 120, 0, nameOfOrder, 300) };
    for (MarkerNameBox& box : boxes)
      box.yMarker = 20;
    CHECK(Arrange(boxes, panels, 0) == Drawn{ true, false, true });
    CHECK(IsAt(boxes[2], 120, 0));
  }

  TEST_CASE("an order's name moves beside the target's, which stays")
  {
    Boxes boxes = { Name(1, 0, 0, nameOfOrder), Name(2, 0, 10, nameOfTarget), Name(3, 400, 0, nameOfOrder) };
    CHECK(Arrange(boxes, {}, 0) == Drawn{ true, true, true });
    CHECK(IsAt(boxes[0], 0, -30));
    CHECK(IsAt(boxes[1], 0, 10));
    CHECK(IsAt(boxes[2], 400, 0));
  }

  TEST_CASE("many names at one place are around it, and those without room near it have no place")
  {
    for (const int rank : { nameOfAge, nameOfRock, nameOfOther })
    {
      Boxes boxes;
      for (int i = 0; i < 40; i++)
        boxes.push_back(Name(i + 1, 0, 0, rank, 100.0f + i));
      const Boxes own = boxes;
      MarkerNameArranger arranger;
      Drawn drawn;
      for (int i = 0; i < 60; i++)      // each frame finds places for a few of them
      {
        boxes = own;
        drawn = Arrange(arranger, boxes, {}, 6, 0.1f);
      }
      size_t cDrawn = 0;
      for (size_t i = 0; i < boxes.size(); i++)
      {
        cDrawn += drawn[i];
        CHECK(GetWayToMarker(boxes[i]) <= 20.0f + (rank == nameOfOther ? 100.0f : 60.0f));
        if (!drawn[i])
          CHECK(IsAt(boxes[i], 0, 0));
      }
      CHECK(IsAt(boxes[0], 0, 0));
      CHECK(cDrawn >= (rank == nameOfOther ? 12u : 7u));
      CHECK(cDrawn < 40);
    }
  }

  TEST_CASE("in the cockpit the name of a rock stays at its marker or goes, and a ship's name moves less far")
  {
    MarkerNameArranger arranger;
    Boxes boxes = { Name(1, 0, 0), Name(2, 0, 10, nameOfRock), Name(3, 300, 0), Name(4, 300, 10) };
    CHECK(Arrange(arranger, boxes, {}, 0, 1.0f, true) == Drawn{ true, false, true, true });
    CHECK(IsAt(boxes[1], 0, 10));
    CHECK(GetWayToMarker(boxes[3]) <= 80.0f);
  }

  // The same, frame after frame

  TEST_CASE("a name that was pushed away goes back only when its own place is clearly free")
  {
    MarkerNameArranger arranger;
    const auto draw = [&arranger](float x) {
      Boxes boxes = { Name(1, 0, 0, nameOfOurs), Name(2, x, 0) };
      CHECK(Arrange(arranger, boxes, {}, 5) == Drawn{ true, true });
      CHECK(IsAt(boxes[0], 0, 0));
      return IsAt(boxes[1], x, 0);
    };
    CHECK(draw(105));
    CHECK(draw(100));       // it keeps its place until the letters touch
    CHECK_FALSE(draw(99));
    CHECK_FALSE(draw(105));
    CHECK_FALSE(draw(114));
    CHECK(draw(115));
    CHECK(draw(100));
  }

  TEST_CASE("a name keeps the place that it moved to while its marker goes over the screen")
  {
    MarkerNameArranger arranger;
    float xWay = 0.0f, yWay = 0.0f;
    for (int i = 0; i < 200; i++)
    {
      // Both go the same way, and slowly closer together
      Boxes boxes = { Name(1, float(i), float(i / 2), nameOfOurs), Name(2, i + 30.0f - i / 20, i / 2 + 10.0f) };
      const Boxes own = boxes;
      CHECK(Arrange(arranger, boxes, {}, 5, 1.0f / 60.0f) == Drawn{ true, true });
      const float x = boxes[1].xMin - own[1].xMin, y = boxes[1].yMin - own[1].yMin;
      CHECK((x != 0.0f || y != 0.0f));
      if (i > 0)
        CHECK(std::fabs(x - xWay) + std::fabs(y - yWay) <= 2.0f);
      xWay = x;
      yWay = y;
    }
  }

  TEST_CASE("two names that cross while the view zooms are both there in every frame, and none jumps")
  {
    // The markers come together, cross and go apart again within two seconds
    for (const int rank : { nameOfOther, nameOfOurs, nameOfRock, nameOfAge })
    {
      MarkerNameArranger arranger;
      float xBefore[2] = {}, yBefore[2] = {}, xPlace[2] = {}, yPlace[2] = {};
      int cMoves = 0;
      for (int i = 0; i < 240; i++)
      {
        const float x = std::floor(-300.0f + i * 2.5f), y = std::floor(-30.0f + i * 0.25f);
        Boxes boxes = { Name(1, x, y, rank, 1000), Name(2, -x, -y, nameOfOther, 1001) };
        const Boxes own = boxes;
        const std::vector<MarkerNameLook> looks = arranger.Arrange(boxes, {}, c_window, { 5, 20, 16, 1.0f / 120.0f, false });
        for (int k = 0; k < 2; k++)
        {
          CHECK(looks[k].bPlace);
          CHECK(looks[k].alpha >= std::min((i + 1) / 24.0f, 1.0f) - 0.001f);
          const float xWay = boxes[k].xMin - own[k].xMin, yWay = boxes[k].yMin - own[k].yMin;
          if (i > 0)
          {
            // It takes 18 frames for a way, and the longest is about 150 pixels
            CHECK(std::fabs(looks[k].x - xBefore[k]) <= 13.0f);
            CHECK(std::fabs(looks[k].y - yBefore[k]) <= 13.0f);
            cMoves += std::fabs(xWay - xPlace[k]) + std::fabs(yWay - yPlace[k]) > 20.0f;
          }
          xBefore[k] = looks[k].x;
          yBefore[k] = looks[k].y;
          xPlace[k] = xWay;
          yPlace[k] = yWay;
        }
      }
      CHECK(cMoves >= 1);
      CHECK(cMoves <= 4);
      CHECK(xBefore[0] == 0.0f);    // back at their own places
      CHECK(yBefore[1] == 0.0f);
    }
  }

  TEST_CASE("a name without a place fades where it was, and fades in again")
  {
    MarkerNameArranger arranger;
    const auto draw = [&arranger](const Areas& panels) {
      Boxes boxes = { Name(1, 0, 0) };
      return arranger.Arrange(boxes, panels, c_window, { 5, 20, 16, 0.05f, false })[0];
    };
    CHECK(draw({}).alpha == doctest::Approx(0.25f));
    for (int i = 0; i < 3; i++)
      draw({});
    CHECK(draw({}).alpha == 1.0f);
    const Areas full = { c_window };
    for (const float alpha : { 0.75f, 0.5f, 0.25f, 0.0f, 0.0f })
    {
      const MarkerNameLook look = draw(full);
      CHECK_FALSE(look.bPlace);
      CHECK(look.alpha == doctest::Approx(alpha).epsilon(0.01));
      CHECK(look.x == 0.0f);
      CHECK(look.y == 0.0f);
    }
    float alpha = 0.0f;
    for (int i = 0; i < 12; i++)
    {
      const float next = draw({}).alpha;
      CHECK(next <= alpha + 0.2501f);
      alpha = next;
    }
    CHECK(alpha == 1.0f);
  }

  TEST_CASE("a line leads to the marker when the name is more than a line of text farther away than its own place")
  {
    MarkerNameArranger arranger;
    const auto draw = [&arranger](float yPanel) {
      Boxes boxes = { Name(1, 0, 0) };
      return arranger.Arrange(boxes, { { -800, -450, 800, -10 }, { -800, -9, 800, yPanel } }, c_window, { 0, 20, 16, 1.0f, false })[0];
    };
    CHECK(draw(-5).line == 0.0f);
    MarkerNameArranger other;
    Boxes boxes = { Name(1, 0, 0, nameOfTarget), Name(2, 0, 0, nameOfTarget), Name(3, 0, 0, nameOfTarget) };
    const std::vector<MarkerNameLook> looks = other.Arrange(boxes, {}, c_window, { 0, 20, 16, 1.0f, false });
    CHECK(looks[0].line == 0.0f);
    CHECK(looks[1].line == 0.0f);       // on the marker
    CHECK(looks[2].line == 1.0f);       // 40 higher
  }

  TEST_CASE("two names at nearly the same distance don't take turns, and one that comes nearer doesn't push the other away")
  {
    MarkerNameArranger arranger;
    const auto draw = [&arranger](float distance, float distanceOther) {
      Boxes boxes = { Name(1, 0, 0, nameOfOther, distance), Name(2, 50, 20, nameOfOther, distanceOther) };
      CHECK(Arrange(arranger, boxes, {}, 0) == Drawn{ true, true });
      return IsAt(boxes[0], 0, 0) && !IsAt(boxes[1], 50, 20);
    };
    for (const auto& distances : { std::make_pair(100.0f, 101.0f), std::make_pair(101.0f, 100.0f), std::make_pair(100.0f, 85.0f), std::make_pair(100.0f, 75.0f),
                                   std::make_pair(75.0f, 85.0f), std::make_pair(75.0f, 100.0f) })
      CHECK(draw(distances.first, distances.second));
  }

  TEST_CASE("a target in the middle of a panel doesn't jump from side to side")
  {
    // 200 wide: from the middle, both ways are 150
    const Areas panel = { { -100, -450, 100, 450 } };
    MarkerNameArranger arranger;
    const auto draw = [&](float x) {
      Boxes boxes = { Name(1, x, 0, nameOfTarget) };
      REQUIRE(Arrange(arranger, boxes, panel, 6) == Drawn{ true });
      return boxes[0].xMin;
    };
    CHECK(draw(-51) == -200.0f);
    CHECK(draw(-49) == -200.0f);
    CHECK(draw(-45) == -200.0f);
    CHECK(draw(-43) == 100.0f);     // 157 to the left, and 143 to the right
    CHECK(draw(-51) == 100.0f);
    CHECK(draw(-250) == -250.0f);
    CHECK(draw(-60) == -200.0f);
  }

  // PlacePointedName(xMouse, yMouse, width, height, areas, gap, yTop)

  TEST_CASE("the name of what the mouse points at is under the pointer")
  {
    float y = 0;
    CHECK(PlacePointedName(600, 300, 100, 32, {}, 8, y));
    CHECK(y == 308);
    // beside a panel too, if the gap is between them
    CHECK(PlacePointedName(600, 300, 100, 32, { { 658, 200, 900, 500 } }, 8, y));
    CHECK(y == 308);
    // and right over one
    CHECK(PlacePointedName(600, 300, 100, 32, { { 400, 348, 900, 500 } }, 8, y));
    CHECK(y == 308);
  }

  TEST_CASE("the name of what the mouse points at goes over the pointer where it would lie on a panel")
  {
    float y = 0;
    CHECK(PlacePointedName(600, 300, 100, 32, { { 400, 347, 900, 500 } }, 8, y));
    CHECK(y == 260);
    CHECK(PlacePointedName(600, 300, 100, 32, { { 657, 310, 900, 500 } }, 8, y));
    CHECK(y == 260);
  }

  TEST_CASE("nothing is named on a panel, between two, or where there is no room over the pointer")
  {
    float y = 0;
    CHECK_FALSE(PlacePointedName(600, 300, 100, 32, { { 400, 200, 900, 500 } }, 8, y));
    CHECK_FALSE(PlacePointedName(600, 300, 100, 32, { { 400, 310, 900, 500 }, { 400, 100, 900, 290 } }, 8, y));
    CHECK_FALSE(PlacePointedName(600, 39, 100, 32, { { 400, 50, 900, 500 } }, 8, y));
  }

  TEST_CASE("the name doesn't lie on the order buttons or the messages of the command view")
  {
    // 2560 x 1440 pixels: the order buttons, the bar "Messages" and the messages under it. The pointer is where "Launch" was in the hangar,
    // and where it last was over space before that
    const Areas panels = { { 833, 1068, 1727, 1280 }, { 849, 1289, 1709, 1318 }, { 1061, 1319, 1499, 1415 } };
    float y = 0;
    CHECK_FALSE(PlacePointedName(1203, 1336, 94, 31, panels, 7, y));
    CHECK_FALSE(PlacePointedName(1325, 1214, 94, 31, panels, 7, y));
    // just over the buttons
    CHECK(PlacePointedName(1325, 1050, 94, 31, panels, 7, y));
    CHECK(y == 1011);
  }

  TEST_CASE("a hundred and fifty names in a view that zooms out and in: none stays on another, and none blinks")
  {
    MarkerNameArranger arranger;
    Areas panels;
    for (int i = 0; i < 40; i++)
      panels.push_back({ -800.0f + i * 40, 300, -780.0f + i * 40, 420 });
    std::vector<float> alphas(150, 0.0f);
    std::vector<int> turns(150, 0);
    std::vector<bool> had(150, false);
    std::vector<int> touching(150, 0);
    size_t cDrawn = 0;
    const int cFrames = 360;
    for (int iFrame = 0; iFrame < cFrames; iFrame++)
    {
      const float zoom = 1.0f + 0.8f * std::cos(iFrame * 6.2832f / cFrames);   // from 1.8 to 0.2 and back
      Boxes boxes;
      for (int i = 0; i < 150; i++)
      {
        const int rank = i == 0 ? nameOfTarget : i < 4 ? nameOfOrder : i % 5 == 0 ? nameOfAge : i % 5 == 1 ? nameOfOurs : i % 5 == 2 ? nameOfOther : nameOfRock;
        boxes.push_back(Name(i + 1, std::floor((i * 377 % 1600 - 800) * zoom), std::floor((i * 531 % 700 - 350) * zoom), rank, (100.0f + i) / zoom));
      }
      boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const MarkerNameBox& box) {
        return box.xMin < c_window.xMin || box.xMax > c_window.xMax || box.yMin < c_window.yMin || box.yMax > c_window.yMax; }), boxes.end());
      const std::vector<MarkerNameLook> looks = arranger.Arrange(boxes, panels, c_window, { 5, 20, 16, 1.0f / 60.0f, false });
      std::vector<bool> isThere(150, false);
      for (size_t i = 0; i < boxes.size(); i++)
      {
        const size_t id = boxes[i].id - 1;
        isThere[id] = true;
        CHECK(std::fabs(looks[i].alpha - alphas[id]) <= 1.0f / 12.0f + 0.001f);
        alphas[id] = looks[i].alpha;
        turns[id] += had[id] != looks[i].bPlace;
        had[id] = looks[i].bPlace;
        if (!looks[i].bPlace)
          continue;
        cDrawn++;
        CHECK_FALSE(IsOnArea(boxes[i], panels));
        bool bTouching = false;
        for (size_t j = 0; j < boxes.size(); j++)
          bTouching = bTouching || (j != i && looks[j].bPlace && IsOnArea(boxes[i], { { boxes[j].xMin, boxes[j].yMin, boxes[j].xMax, boxes[j].yMax } }));
        touching[id] = bTouching ? touching[id] + 1 : 0;
        CHECK(touching[id] <= 9);       // 0.15 seconds, as long as a name takes to its new place
      }
      for (size_t id = 0; id < 150; id++)
        if (!isThere[id])
        {
          alphas[id] = 0.0f;
          had[id] = false;
        }
    }
    CHECK(cDrawn > size_t(20 * cFrames));
    for (int count : turns)
      CHECK(count <= 8);
  }
}
