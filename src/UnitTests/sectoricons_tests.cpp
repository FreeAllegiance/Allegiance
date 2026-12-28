// Marks on the sector map. On the 24 grid y grows down from the top.
#include "sectoricons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  using Point = std::pair<float, float>;
  const ShapeColor white{ 1.0f, 1.0f, 1.0f, 1.0f };
  const ShapeColor tint{ 0.25f, 0.75f, 0.6f, 0.5f };

  bool SameColor(const ShapeColor& a, const ShapeColor& b) {
    return a.red == doctest::Approx(b.red) && a.green == doctest::Approx(b.green) &&
           a.blue == doctest::Approx(b.blue) && a.alpha == doctest::Approx(b.alpha);
  }

  void CheckCircle(int id, float radius, bool filled) {
    const LineArt art = GetSectorArt(id);
    REQUIRE(art.rings.size() == 1);
    const auto& ring = art.rings.front();
    CHECK(ring.x == doctest::Approx(12.0f));
    CHECK(ring.y == doctest::Approx(12.0f));
    CHECK(ring.radius == doctest::Approx(radius));
    CHECK(std::fabs(ring.sweep) == doctest::Approx(360.0f));
    CHECK(ring.bFilled == filled);
  }

  size_t InsideCount(const LineArt& art) {
    AimShape shape;
    art.AddInsides(shape, 1.0f, white);
    return shape.GetPoints().size();
  }

  // Look for two sides meeting at the forward end, one from each side.
  void CheckPointer(int id) {
    const LineArt art = GetSectorArt(id);
    const bool down = id <= 3;
    LineArt::Points points;
    for (const auto& stroke : art.strokes)
      for (const auto& p : stroke.points)
        points.push_back(down ? Point{ p.second, p.first } : p);
    REQUIRE(!points.empty());
    const Point tip = *std::max_element(points.begin(), points.end());
    CHECK(tip.first < 12.0f);
    if (down) {
      CHECK(points.size() == 3);
      CHECK(art.strokes.front().bClosed);
    }
    bool left = false, right = false;
    for (const auto& stroke : art.strokes) {
      const auto& line = stroke.points;
      for (size_t i = 1; i < line.size() + stroke.bClosed; ++i) {
        Point a = line[i - 1], b = line[i % line.size()];
        if (down) {
          std::swap(a.first, a.second);
          std::swap(b.first, b.second);
        }
        if (b == tip)
          std::swap(a, b);
        if (a == tip && b.first < tip.first) {
          left |= b.second < tip.second;
          right |= b.second > tip.second;
        }
      }
    }
    CHECK(left);
    CHECK(right);
  }

  float Radius(const Point& p) {
    return std::hypot(p.first - 12.0f, p.second - 12.0f);
  }

  // A tip sticks out farther than its neighbours. An open ray can end at a tip too.
  void CheckWarning(int id) {
    const LineArt art = GetSectorArt(id);
    CHECK(InsideCount(art) == 0);
    std::set<Point> tips;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      const size_t n = p.size();
      for (size_t i = 0; i < n; ++i) {
        const Point& next = p[(i + 1) % n];
        const float r = Radius(p[i]);
        CHECK(r > 0.0f);
        if (i + 1 < n || stroke.bClosed)
          CHECK(r + Radius(next) != doctest::Approx(std::hypot(next.first - p[i].first, next.second - p[i].second)));
        if ((!stroke.bClosed && i == 0 || r > Radius(p[(i + n - 1) % n])) &&
            (!stroke.bClosed && i + 1 == n || r > Radius(next)))
          tips.insert(p[i]);
      }
    }
    CHECK(tips.size() == 8);
  }
}

TEST_SUITE("Sector marks") {
  TEST_CASE("Warnings show only on the flash") {
    for (int kind = -1; kind <= 6; ++kind) {
      CAPTURE(kind);
      CHECK(GetSectorWarningId(kind, false) == 0);
      CHECK(GetSectorWarningId(kind, true) == (kind >= 1 && kind <= 5 ? kind + 5 : 0));
    }
  }

  TEST_CASE("Only the last two ripcords flash solid") {
    const int steady[] = { 0, 0, 11, 12, 11, 12, 0 };
    const int flash[] = { 0, 0, 11, 12, 13, 14, 0 };
    for (int kind = -1; kind <= 5; ++kind) {
      CAPTURE(kind);
      CHECK(GetSectorRipId(kind, false) == steady[kind + 1]);
      CHECK(GetSectorRipId(kind, true) == flash[kind + 1]);
    }
  }

  TEST_CASE("Triangles point down from above the disc and arrows point right from its left") {
    CheckCircle(1, 3.5f, false);
    for (int id = 2; id <= 5; ++id) {
      CAPTURE(id);
      CheckPointer(id);
    }
  }

  TEST_CASE("Combat is a ring and the four danger marks have eight tips and open middles") {
    CheckCircle(6, 4.0f, false);
    for (int id = 7; id <= 10; ++id) {
      CAPTURE(id);
      CheckWarning(id);
    }
  }

  TEST_CASE("Ink takes the tint and only capital and station have a different rim") {
    const int colors[] = { 0, 0x7B7D7B, 0xFFFF00, 0x7B7D00, 0x00FF00, 0x007D00,
      0xFF0000, 0xFF0000, 0xFF7D00, 0xFFFF00, 0xFFFF00, 0xFF0000, 0xFF0000,
      0xFF0000, 0xFF0000, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF };
    for (const ShapeColor& color : { white, tint }) {
      for (int id = 1; id <= 17; ++id) {
        CAPTURE(id);
        const int rgb = colors[id];
        const ShapeColor ink{ (rgb >> 16) / 255.0f * color.red, ((rgb >> 8) & 255) / 255.0f * color.green,
                              (rgb & 255) / 255.0f * color.blue, color.alpha };
        const ShapeColor detail{ color.red, id == 10 ? 125.0f / 255.0f * color.green : 0.0f, 0.0f, color.alpha };
        CHECK(SameColor(GetSectorInk(id, color), ink));
        CHECK(SameColor(GetSectorRim(id, color), id == 9 || id == 10 ? detail : ink));
      }
    }
    CHECK_FALSE(SameColor(GetSectorInk(7, white), GetSectorInk(9, white)));
    CHECK_FALSE(SameColor(GetSectorRim(9, white), GetSectorRim(10, white)));
    for (int id : { 9, 10 }) {
      const AimShape shape = GetSectorShape(id, 1.0f, white);
      for (const ShapeColor& color : { GetSectorInk(id, white), GetSectorRim(id, white) })
        CHECK(std::any_of(shape.GetPoints().begin(), shape.GetPoints().end(),
          [&](const ShapePoint& p) { return SameColor(p.color, color); }));
    }
  }

  TEST_CASE("Ripcord triangles and diamonds sit below the middle") {
    for (int id = 11; id <= 14; ++id) {
      CAPTURE(id);
      const LineArt art = GetSectorArt(id);
      const size_t corners = id % 2 ? 3 : 4;
      CHECK(InsideCount(art) == (id >= 13 ? corners * 9 : 0));
      REQUIRE(art.strokes.size() == 1);
      const auto& stroke = art.strokes.front();
      CHECK(stroke.bClosed);
      REQUIRE(stroke.points.size() == corners);
      for (const auto& p : stroke.points)
        CHECK(p.second > 12.0f);
      if (corners == 4) {
        for (int i : { 0, 1 }) {
          const Point& a = stroke.points[i];
          const Point& b = stroke.points[i + 2];
          CHECK((a.first == doctest::Approx(b.first)) != (a.second == doctest::Approx(b.second)));
        }
      }
    }
  }

  TEST_CASE("The first owner has a filled circle and the second a plus") {
    CheckCircle(15, 2.5f, true);
    const LineArt art = GetSectorArt(16);
    bool across = false, down = false;
    for (const auto& stroke : art.strokes) {
      for (size_t i = 1; i < stroke.points.size(); ++i) {
        const Point& a = stroke.points[i - 1];
        const Point& b = stroke.points[i];
        across |= a.second == doctest::Approx(12) && b.second == doctest::Approx(12) && (a.first - 12) * (b.first - 12) < 0;
        down |= a.first == doctest::Approx(12) && b.first == doctest::Approx(12) && (a.second - 12) * (b.second - 12) < 0;
      }
    }
    CHECK(across);
    CHECK(down);
    for (int id : { 15, 16 }) {
      const AimShape shape = GetSectorShape(id, 1.0f, tint);
      CHECK(std::any_of(shape.GetPoints().begin(), shape.GetPoints().end(),
        [](const ShapePoint& p) { return SameColor(p.color, tint); }));
    }
  }

  TEST_CASE("The question mark bends and has one filled dot") {
    const LineArt art = GetSectorArt(17);
    bool bent = false;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      for (size_t i = 2; i < p.size(); ++i) {
        const Point& a = p[i - 2], b = p[i - 1], c = p[i];
        bent |= (b.first - a.first) * (c.second - b.second) != doctest::Approx((b.second - a.second) * (c.first - b.first));
      }
    }
    CHECK(bent);
    REQUIRE(art.rings.size() == 1);
    CHECK(art.rings.front().bFilled);
    CHECK(art.rings.front().radius > 0.0f);
  }

  TEST_CASE("All marks have whole finite triangles inside the grid at both sizes") {
    for (int id = 1; id <= 17; ++id) {
      CAPTURE(id);
      for (float unit : { 1.0f, 2.0f }) {
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(id, unit, tint);
        CHECK_FALSE(shape.GetPoints().empty());
        CHECK(shape.GetPoints().size() % 3 == 0);
        for (const auto& p : shape.GetPoints()) {
          CHECK((std::isfinite(p.x) && std::isfinite(p.y)));
          CHECK(std::fabs(p.x) <= 12.0f * unit);
          CHECK(std::fabs(p.y) <= 12.0f * unit);
        }
      }
    }
  }

  TEST_CASE("Unknown marks and nonpositive sizes give no points") {
    for (int id : { 0, 18 })
      CHECK(GetSectorShape(id, 1.0f, tint).GetPoints().empty());
    for (int id = 1; id <= 17; ++id)
      for (float unit : { 0.0f, -1.0f })
        CHECK(GetSectorShape(id, unit, tint).GetPoints().empty());
  }

  TEST_CASE("Switching off sector marks gives no selections or drawings") {
    CHECK(c_bSharpSectorIcons);
    for (int kind = 1; kind <= 5; ++kind)
      for (bool flash : { false, true }) {
        CHECK(GetSectorWarningId(kind, flash, false) == 0);
        CHECK(GetSectorRipId(kind, flash, false) == 0);
      }
    for (int id = 1; id <= 17; ++id) {
      const LineArt art = GetSectorArt(id, false);
      CHECK(art.strokes.empty());
      CHECK(art.rings.empty());
      CHECK(GetSectorShape(id, 1.0f, tint, false).GetPoints().empty());
    }
  }
}
