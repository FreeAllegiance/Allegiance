// The marks around ships in both styles of the flying screen.
#include "shipmarks.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const ShapeColor c_color{ 0.9f, 0.5f, 0.25f, 0.7f };

  bool SamePoints(const AimShape& a, const AimShape& b) {
    if (a.GetPoints().size() != b.GetPoints().size())
      return false;
    return std::equal(a.GetPoints().begin(), a.GetPoints().end(), b.GetPoints().begin(), [](const ShapePoint& p, const ShapePoint& q) {
      return p.x == q.x && p.y == q.y && p.color.red == q.color.red && p.color.green == q.color.green &&
        p.color.blue == q.color.blue && p.color.alpha == q.color.alpha;
    });
  }

  float GetReach(const AimShape& shape) {
    float reach = 0.0f;
    for (const ShapePoint& point : shape.GetPoints())
      reach = std::max(reach, std::hypot(point.x, point.y));
    return reach;
  }

  AimShape Ripcord(float radius, float scale) {
    return GetShipMark(RadarMark::Ripcord, radius, 24.0f, scale, c_color);
  }
}

TEST_SUITE("Ship marks") {
  TEST_CASE("Both styles draw shapes when on, only Modern when off") {
    CHECK(UseShipMarks(false, true));
    CHECK(UseShipMarks(true, true));
    CHECK_FALSE(UseShipMarks(false, false));
    CHECK(UseShipMarks(true, false));
    CHECK(UseShipMarks(false));
  }

  TEST_CASE("The 32 pixel marks keep every point of the Modern marks") {
    for (const RadarMark mark : { RadarMark::NearestEnemy, RadarMark::Target, RadarMark::Me }) {
      CAPTURE(static_cast<int>(mark));
      CHECK(SamePoints(GetShipMark(mark, 5.0f, 32.0f, 1.0f, c_color), GetRadarMark(mark, 5.0f, 32.0f, 1.0f, c_color)));
    }
  }

  TEST_CASE("The 64 pixel marks keep every point of the Modern marks") {
    for (const RadarMark mark : { RadarMark::LockBuilding, RadarMark::Locked, RadarMark::Hit, RadarMark::Picked, RadarMark::Flag, RadarMark::Artifact }) {
      CAPTURE(static_cast<int>(mark));
      CHECK(SamePoints(GetShipMark(mark, 5.0f, 64.0f, 1.0f, c_color), GetRadarMark(mark, 5.0f, 64.0f, 1.0f, c_color)));
    }
    const float open = GetReach(GetShipMark(RadarMark::LockBuilding, 60.0f, 64.0f, 1.0f, c_color));
    const float closed = GetReach(GetShipMark(RadarMark::LockBuilding, 24.0f, 64.0f, 1.0f, c_color));
    CHECK(open > closed);
  }

  TEST_CASE("Ripcord has ink in all four quarters and leaves the middle clear") {
    const AimShape shape = Ripcord(0.0f, 1.0f);
    CHECK_FALSE(SamePoints(shape, GetRadarMark(RadarMark::Ripcord, 0.0f, 24.0f, 1.0f, c_color)));
    bool ink[2][2] = {};
    for (const ShapePoint& point : shape.GetPoints()) {
      if (point.color.alpha > 0.0f) {
        CHECK((std::fabs(point.x) > 1.0f || std::fabs(point.y) > 1.0f));
        if (point.x != 0.0f && point.y != 0.0f)
          ink[point.x > 0.0f][point.y > 0.0f] = true;
      }
    }
    for (const auto& row : ink)
      for (bool solid : row)
        CHECK(solid);
  }

  TEST_CASE("Each Ripcord quarter moves from 6 to 100 divided by the square root of 2 on both axes") {
    const AimShape small = Ripcord(0.0f, 1.0f);
    const AimShape large = Ripcord(100.0f, 1.0f);
    REQUIRE(!small.GetPoints().empty());
    REQUIRE(small.GetPoints().size() == large.GetPoints().size());
    const float shift = 100.0f / std::sqrt(2.0f) - 6.0f;
    bool moved[2][2] = {};
    for (size_t i = 0; i < small.GetPoints().size(); ++i) {
      const ShapePoint& p = small.GetPoints()[i];
      const ShapePoint& q = large.GetPoints()[i];
      CHECK(q.x - p.x == doctest::Approx(q.x > 0.0f ? shift : -shift));
      CHECK(q.y - p.y == doctest::Approx(q.y > 0.0f ? shift : -shift));
      moved[q.x > 0.0f][q.y > 0.0f] = true;
    }
    for (const auto& row : moved)
      for (bool found : row)
        CHECK(found);
  }

  TEST_CASE("Ripcord grows with the window and keeps whole triangles in the supplied color") {
    CHECK(GetReach(Ripcord(0.0f, 2.0f)) > GetReach(Ripcord(0.0f, 1.0f)));
    for (const float scale : { 0.75f, 1.0f, 2.0f }) {
      const AimShape shape = Ripcord(0.0f, scale);
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints()) {
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
        CHECK(point.color.red == doctest::Approx(c_color.red));
        CHECK(point.color.green == doctest::Approx(c_color.green));
        CHECK(point.color.blue == doctest::Approx(c_color.blue));
        CHECK(point.color.alpha >= 0.0f);
        CHECK(point.color.alpha <= c_color.alpha);
      }
    }
  }

  TEST_CASE("With the switch off Ripcord keeps every point of the Modern mark") {
    CHECK(SamePoints(GetShipMark(RadarMark::Ripcord, 0.0f, 24.0f, 1.0f, c_color, false),
      GetRadarMark(RadarMark::Ripcord, 0.0f, 24.0f, 1.0f, c_color)));
  }
}
