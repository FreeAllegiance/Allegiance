// The marks around ships on the Modern flying screen: how far out they are, and that marks that are on together can be told apart. The shapes are in
// src/Inc/radarmarks.h, and the client draws them (src/WinTrek/radarimage.cpp).
#include "radarmarks.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
  const ShapeColor c_color{ 1.0f, 0.5f, 0.25f, 1.0f };
  struct MarkAndSize { RadarMark mark; float size; };
  // the sizes of the old pictures
  const std::vector<MarkAndSize> c_marks = {
    { RadarMark::NearestEnemy, 32 }, { RadarMark::Target, 32 }, { RadarMark::LockBuilding, 64 }, { RadarMark::Locked, 64 }, { RadarMark::Hit, 64 },
    { RadarMark::Me, 32 }, { RadarMark::Picked, 64 }, { RadarMark::Flag, 64 }, { RadarMark::Artifact, 64 }, { RadarMark::Ripcord, 24 }
  };

  // the farthest solid point to the right
  float GetRight(const AimShape& shape) {
    float right = 0.0f;
    for (const ShapePoint& point : shape.GetPoints())
      if (point.color.alpha > 0.0f)
        right = std::max(right, point.x);
    return right;
  }
}

TEST_SUITE("Radar marks") {
  TEST_CASE("A mark is as far out as the old picture's quarters") {
    CHECK(GetMarkDistance(5.0f, 32.0f, 1.0f) == doctest::Approx(8.0f));     // never less than a quarter of the picture
    CHECK(GetMarkDistance(5.0f, 64.0f, 1.0f) == doctest::Approx(16.0f));
    CHECK(GetMarkDistance(100.0f, 32.0f, 1.0f) == doctest::Approx(100.0f / std::sqrt(2.0f)));
    CHECK(GetMarkDistance(100.0f, 32.0f, 1.875f) == doctest::Approx(100.0f / std::sqrt(2.0f)));
  }

  TEST_CASE("In a small window the least distance is not smaller, and in a large one it grows with the lines") {
    CHECK(GetMarkDistance(0.0f, 32.0f, 0.75f) == doctest::Approx(8.0f));
    CHECK(GetMarkDistance(0.0f, 32.0f, 2.0f) == doctest::Approx(13.6f));
  }

  TEST_CASE("Every mark is made of whole triangles, with numbers that can be drawn") {
    for (const float scale : { 0.75f, 1.0f, 1.875f, 2.8f }) {
      for (const float radius : { 0.0f, 12.0f, 118.0f }) {
        for (const MarkAndSize& each : c_marks) {
          const AimShape shape = GetRadarMark(each.mark, radius, each.size, scale, c_color);
          CHECK(!shape.GetPoints().empty());
          CHECK(shape.GetPoints().size() % 3 == 0);
          for (const ShapePoint& point : shape.GetPoints())
            CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
        }
      }
    }
  }

  TEST_CASE("Dots, corners and the triangles of a flag never touch each other") {
    for (const float scale : { 0.75f, 1.0f, 1.406f, 1.875f }) {
      for (float radius = 0.0f; radius < 119.0f; radius += 3.5f) {
        const float dots = GetRight(GetRadarMark(RadarMark::NearestEnemy, radius, 32.0f, scale, c_color));
        const float corners = GetRight(GetRadarMark(RadarMark::Target, radius, 32.0f, scale, c_color));
        const float width = 1.7f * std::max(scale, 0.8f);
        CHECK(dots < corners - width - 0.5f);
        // the inner end of a triangle, on the diagonal where both have their corners
        const float triangles = GetMarkDistance(radius, 64.0f, scale) + 9.0f * std::max(1.0f, 0.85f * scale);
        CHECK(triangles > corners);
      }
    }
  }

  TEST_CASE("The diamond of a locked missile is outside the chevrons") {
    for (const float scale : { 0.75f, 1.0f, 1.875f }) {
      const float diamond = GetRight(GetRadarMark(RadarMark::Locked, 20.0f, 64.0f, scale, c_color));
      const float chevrons = GetRight(GetRadarMark(RadarMark::Hit, 20.0f, 64.0f, scale, c_color));
      CHECK(diamond > chevrons + 3.0f);
    }
  }

  TEST_CASE("A lock closes in on its target") {
    const float open = GetRight(GetRadarMark(RadarMark::LockBuilding, 20.0f + 40.0f, 64.0f, 1.0f, c_color));
    const float closed = GetRight(GetRadarMark(RadarMark::LockBuilding, 20.0f + 4.0f, 64.0f, 1.0f, c_color));
    CHECK(open > closed);
  }
}
