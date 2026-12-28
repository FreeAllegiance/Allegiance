// The aiming marks of the Modern flying screen: which way the arrows point, and how large the marks are. The shapes are in src/Inc/aimshapes.h, and
// the client draws them (src/WinTrek/indicator.cpp).
#include "aimshapes.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const ShapeColor c_color{ 1.0f, 0.5f, 0.25f, 1.0f };

  float GetReach(const AimShape& shape) {
    float reach = 0.0f;
    for (const ShapePoint& point : shape.GetPoints())
      reach = std::max(reach, std::hypot(point.x, point.y));
    return reach;
  }
}

TEST_SUITE("Aiming marks") {
  TEST_CASE("The mouse arrow points where the ship turns, on the side of the mouse") {
    // the old arrow is at the middle minus 100 times (yaw, pitch), and points away from the middle
    MouseArrow arrow = GetMouseArrow(1.0f, 0.0f);
    CHECK(arrow.bShows);
    CHECK(arrow.directionX == doctest::Approx(-1.0f));
    CHECK(arrow.directionY == doctest::Approx(0.0f));
    arrow = GetMouseArrow(-0.3f, -0.4f);
    CHECK(arrow.directionX == doctest::Approx(0.6f));
    CHECK(arrow.directionY == doctest::Approx(0.8f));
    CHECK(arrow.strength == doctest::Approx(0.5f));
  }

  TEST_CASE("The mouse arrow works with no sideways value, and in the middle there is none") {
    const MouseArrow down = GetMouseArrow(0.0f, 0.5f);
    CHECK(down.bShows);
    CHECK(down.directionX == doctest::Approx(0.0f));
    CHECK(down.directionY == doctest::Approx(-1.0f));
    const MouseArrow up = GetMouseArrow(0.0f, -0.5f);
    CHECK(up.directionY == doctest::Approx(1.0f));
    CHECK_FALSE(GetMouseArrow(0.0f, 0.0f).bShows);
    CHECK_FALSE(GetMouseArrow(std::nanf(""), 0.0f).bShows);
  }

  TEST_CASE("The mouse arrow is never stronger than 1") {
    CHECK(GetMouseArrow(1.0f, 1.0f).strength == doctest::Approx(1.0f));
  }

  TEST_CASE("Every mark is made of whole triangles, around its middle") {
    for (const float scale : { 0.75f, 1.0f, 1.875f }) {
      for (const AimShape& shape : { GetCrosshair(scale, c_color, c_color, c_color), GetLeadMark(scale, c_color), GetMotionMark(scale, c_color),
             GetArrow(1.0f, 0.0f, 20.0f * scale, c_color, c_color) }) {
        CHECK(!shape.GetPoints().empty());
        CHECK(shape.GetPoints().size() % 3 == 0);
        for (const ShapePoint& point : shape.GetPoints())
          CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
      }
    }
  }

  TEST_CASE("The crosshair stays inside the gauges for armor and shield") {
    // gauges.lua: they are at 64.5 from the middle, 9.3 thick, times 1366 / 1024, and times 0.82 in a narrow window
    CHECK(GetReach(GetCrosshair(1.0f, c_color, c_color, c_color)) < (64.5f - 9.3f) * 1366.0f / 1024.0f);
    CHECK(GetReach(GetCrosshair(0.75f, c_color, c_color, c_color)) < (64.5f - 9.3f) * 0.82f);
  }

  TEST_CASE("The tip of an arrow is where it points") {
    const AimShape arrow = GetArrow(0.0f, 1.0f, 20.0f, c_color, c_color);
    float top = 0.0f, bottom = 0.0f;
    for (const ShapePoint& point : arrow.GetPoints()) {
      if (std::fabs(point.x) < 0.01f)
        top = std::max(top, point.y);
      if (std::fabs(point.x) > 5.0f)
        bottom = std::min(bottom, point.y);
    }
    CHECK(top == doctest::Approx(13.0f));   // the dark edge is 1.3 times as long
    CHECK(bottom < -9.0f);
  }

  TEST_CASE("The scale follows the smaller side of the window") {
    CHECK(GetAimScale(1366.0f, 768.0f) == doctest::Approx(1.0f));
    CHECK(GetAimScale(1024.0f, 768.0f) == doctest::Approx(1024.0f / 1366.0f));
    CHECK(GetAimScale(2560.0f, 1080.0f) == doctest::Approx(1080.0f / 768.0f));
  }
}
