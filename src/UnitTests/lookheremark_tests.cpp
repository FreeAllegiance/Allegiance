// The two marks of "look here": that nobody takes one for the other or for something of a team, and where they go. The rules are in
// src/Inc/lookheremark.h, and the client draws them (src/WinTrek/lookhere.cpp).
#include "lookheremark.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const ShapeColor c_edge{ 0.0f, 0.0f, 0.0f, 0.6f };

  ShapeColor FromBytes(float red, float green, float blue) {
    return { red / 255.0f, green / 255.0f, blue / 255.0f, 1.0f };
  }

  float GetDifference(const ShapeColor& a, const ShapeColor& b) {
    return 255.0f * std::sqrt((a.red - b.red) * (a.red - b.red) + (a.green - b.green) * (a.green - b.green) + (a.blue - b.blue) * (a.blue - b.blue));
  }

  bool IsBright(const ShapePoint& point) {
    return point.color.alpha > 0.0f && point.color.blue > 0.5f;
  }

  // the farthest bright point in a direction
  float GetReach(const AimShape& shape, float x, float y) {
    float reach = 0.0f;
    for (const ShapePoint& point : shape.GetPoints())
      if (IsBright(point))
        reach = std::max(reach, point.x * x + point.y * y);
    return reach;
  }

  float GetNearest(const AimShape& shape) {
    float nearest = 1000.0f;
    for (const ShapePoint& point : shape.GetPoints())
      if (point.color.alpha > 0.0f)
        nearest = std::min(nearest, std::hypot(point.x, point.y));
    return nearest;
  }

  AimShape MakeMark(bool bCommander, float scale) {
    return GetLookHereMark(bCommander, scale, GetLookHereColor(bCommander), c_edge);
  }
}

TEST_SUITE("Look here, the marks") {
  TEST_CASE("The two colors are close, and far from every color that a team, a marker or cash has") {
    const ShapeColor commander = GetLookHereColor(true), player = GetLookHereColor(false);
    const float between = GetDifference(commander, player);
    CHECK(between > 30.0f);
    CHECK(between < 60.0f);

    const ShapeColor taken[] = {
      // the teams, as in CmissionIGC::SetMissionParams
      FromBytes(188, 160, 0), FromBytes(0, 138, 217), FromBytes(156, 16, 102), FromBytes(50, 140, 20), FromBytes(255, 145, 145), FromBytes(50, 200, 125),
      // friend, enemy, cash, and a thing of nobody
      FromBytes(98, 230, 226), FromBytes(255, 125, 140), FromBytes(255, 204, 51), FromBytes(255, 255, 255)
    };
    for (const ShapeColor& color : taken) {
      CHECK(GetDifference(commander, color) > 1.8f * between);
      CHECK(GetDifference(player, color) > 1.8f * between);
    }
  }

  TEST_CASE("The commander's has an arrow on each side, a player's only on top, and it is slightly smaller") {
    for (const float scale : { 1.0f, 1.875f, 2.8f }) {
      const AimShape commander = MakeMark(true, scale), player = MakeMark(false, scale);
      const float reachCommander = GetLookHereReach(true, scale), reachPlayer = GetLookHereReach(false, scale);
      const float ring = GetReach(player, 1.0f, 0.0f);
      for (const float side : { 1.0f, -1.0f }) {
        CHECK(GetReach(commander, side, 0.0f) == doctest::Approx(reachCommander).epsilon(0.03));
        CHECK(GetReach(commander, 0.0f, side) == doctest::Approx(reachCommander).epsilon(0.03));
        CHECK(GetReach(player, side, 0.0f) == doctest::Approx(ring).epsilon(0.01));
      }
      CHECK(GetReach(player, 0.0f, 1.0f) == doctest::Approx(reachPlayer).epsilon(0.03));
      CHECK(GetReach(player, 0.0f, -1.0f) == doctest::Approx(ring).epsilon(0.01));
      CHECK(ring < 0.7f * reachPlayer);

      CHECK(reachPlayer < reachCommander);
      CHECK(reachPlayer > 0.8f * reachCommander);
    }
  }

  TEST_CASE("The spot itself stays free") {
    CHECK(GetNearest(MakeMark(true, 1.875f)) > 20.0f);
    CHECK(GetNearest(MakeMark(false, 1.875f)) > 20.0f);
  }

  TEST_CASE("It fades out in the last second, in eight steps") {
    CHECK(GetLookHereAlpha(10.0f) == 1.0f);
    CHECK(GetLookHereAlpha(1.0f) == 1.0f);
    CHECK(GetLookHereAlpha(0.5f) == 0.5f);
    CHECK(GetLookHereAlpha(0.45f) == 0.5f);
    CHECK(GetLookHereAlpha(0.01f) == 0.125f);
    CHECK(GetLookHereAlpha(0.0f) == 0.0f);
    CHECK(GetLookHereAlpha(-1.0f) == 0.0f);
  }

  TEST_CASE("The spot under the mouse is where the line of sight meets the grid, and there is none past it") {
    float t = 0.0f;
    REQUIRE(FindGridSpot(1000.0f, -0.5f, t));
    CHECK(1000.0f + t * -0.5f == doctest::Approx(0.0f));
    REQUIRE(FindGridSpot(-1000.0f, 0.5f, t));     // from under it
    CHECK(t == doctest::Approx(2000.0f));
    CHECK_FALSE(FindGridSpot(1000.0f, 0.5f, t));
    CHECK_FALSE(FindGridSpot(1000.0f, 0.0f, t));
  }

  TEST_CASE("A spot on the screen has its mark there") {
    const LookHerePlace place = PlaceLookHere(100.0f, -200.0f, true, 600.0f, 300.0f);
    CHECK(place.x == 100.0f);
    CHECK(place.y == -200.0f);
  }

  TEST_CASE("Any other spot has it at the edge, on the side where the spot is") {
    LookHerePlace place = PlaceLookHere(1200.0f, 300.0f, true, 600.0f, 300.0f);
    CHECK(place.x == doctest::Approx(600.0f));
    CHECK(place.y == doctest::Approx(150.0f));

    place = PlaceLookHere(-10.0f, 400.0f, true, 600.0f, 300.0f);
    CHECK(place.x == doctest::Approx(-7.5f));
    CHECK(place.y == doctest::Approx(300.0f));

    // behind us the numbers are only a direction, however small they are
    place = PlaceLookHere(-2.0f, 0.0f, false, 600.0f, 300.0f);
    CHECK(place.x == doctest::Approx(-600.0f));
    CHECK(place.y == doctest::Approx(0.0f));
    place = PlaceLookHere(0.0f, 0.5f, false, 600.0f, 300.0f);
    CHECK(place.x == doctest::Approx(0.0f));
    CHECK(place.y == doctest::Approx(300.0f));

    // and right behind us there is none
    place = PlaceLookHere(0.0f, 0.0f, false, 600.0f, 300.0f);
    CHECK(place.x == 0.0f);
    CHECK(place.y == -300.0f);
  }
}
