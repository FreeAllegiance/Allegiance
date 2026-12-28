#include "cursoricons.h"
#include "pointershapes.h"
#include "thingicons.h"
#include "porticons.h"
#include "strikeicons.h"
#include "ordericons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const PointerColors colors{
    { 0.25f, 0.5f, 1.0f, 1.0f }, { 0.2f, 1.0f, 0.4f, 1.0f },
    { 1.0f, 0.3f, 0.1f, 1.0f }, { 0.1f, 0.05f, 0.2f, 1.0f }
  };

  bool SameColor(const ShapeColor& a, const ShapeColor& b) {
    return std::fabs(a.red - b.red) <= 0.01f && std::fabs(a.green - b.green) <= 0.01f &&
           std::fabs(a.blue - b.blue) <= 0.01f && std::fabs(a.alpha - b.alpha) <= 0.01f;
  }

  void CheckPoints(const AimShape& actual, const AimShape& expected, bool prefix = false) {
    const auto& points = actual.GetPoints();
    const auto& wanted = expected.GetPoints();
    REQUIRE_FALSE(wanted.empty());
    REQUIRE(points.size() >= wanted.size());
    if (!prefix)
      CHECK(points.size() == wanted.size());
    for (size_t i = 0; i < wanted.size(); ++i) {
      CAPTURE(i);
      CHECK(points[i].x == wanted[i].x);
      CHECK(points[i].y == wanted[i].y);
      CHECK(SameColor(points[i].color, wanted[i].color));
    }
  }

  struct Span {
    float low = 100.0f, high = -100.0f;

    void Add(float value) {
      low = std::min(low, value);
      high = std::max(high, value);
    }

    float Width() const { return high - low; }
    float Middle() const { return (low + high) / 2.0f; }

    void AddCrossing(const ShapePoint& a, const ShapePoint& b, float y) {
      if (a.y == doctest::Approx(y))
        Add(a.x);
      if (b.y == doctest::Approx(y))
        Add(b.x);
      if ((a.y - y) * (b.y - y) < 0.0f)
        Add(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
    }
  };

  struct Bounds {
    Span x, y;

    void Add(const LineArt::Stroke& stroke) {
      for (const auto& p : stroke.points) {
        x.Add(p.first);
        y.Add(p.second);
      }
    }
  };

  bool Covers(const LineArt::Ring& arc, float degrees) {
    const float start = std::min(arc.start, arc.start + arc.sweep);
    float offset = std::fmod(degrees - start, 360.0f);
    if (offset < 0.0f)
      offset += 360.0f;
    return offset <= std::fabs(arc.sweep);
  }

  // Count crossings to the right of the gunship's middle line in each filled area.
  bool FilledAtMiddle(const LineArt& art, float y) {
    for (const auto& stroke : art.strokes) {
      if (!stroke.bFilled)
        continue;
      bool inside = false;
      const auto& points = stroke.points;
      for (size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        if ((a.second > y) != (b.second > y)) {
          const float t = (y - a.second) / (b.second - a.second);
          if (a.first + t * (b.first - a.first) > 12.0f)
            inside = !inside;
        }
      }
      if (inside)
        return true;
    }
    for (const auto& ring : art.rings)
      if (ring.bFilled && std::hypot(ring.x - 12.0f, ring.y - y) <= ring.radius)
        return true;
    return false;
  }
}

TEST_SUITE("Icon picks") {
  TEST_CASE("Loading keeps the normal arrow and its tip by default") {
    CHECK(c_bWaitArrow);
    const AimShape arrow = GetPointerShape("default", colors);
    const AimShape wait = GetWaitPointer(colors);
    CheckPoints(wait, GetWaitPointer(colors, true));
    CheckPoints(wait, arrow, true);
    bool tip = false;
    for (const auto& p : arrow.GetPoints())
      if (SameColor(p.color, colors.arrow) && p.x == 0.0f && p.y == 0.0f)
        tip = true;
    CHECK(tip);
  }

  TEST_CASE("A small hourglass in the arrow color sits clear of the loading arrow") {
    const AimShape arrow = GetPointerShape("default", colors);
    const AimShape wait = GetWaitPointer(colors, true);
    const auto& points = wait.GetPoints();
    const size_t first = arrow.GetPoints().size();
    REQUIRE(points.size() > first);
    REQUIRE((points.size() - first) % 3 == 0);
    Span arrowX, glassX, inkX, inkY, above, waist, below;
    for (const auto& p : arrow.GetPoints())
      arrowX.Add(p.x);
    for (size_t i = first; i < points.size(); i += 3) {
      for (size_t j = 0; j < 3; ++j) {
        const auto& a = points[i + j];
        const auto& b = points[i + (j + 1) % 3];
        glassX.Add(a.x);
        if (!SameColor(a.color, colors.arrow))
          continue;
        inkX.Add(a.x);
        inkY.Add(a.y);
        if (SameColor(b.color, colors.arrow)) {
          above.AddCrossing(a, b, -13.0f);
          waist.AddCrossing(a, b, -14.0f);
          below.AddCrossing(a, b, -15.0f);
        }
      }
    }
    CHECK(glassX.low - arrowX.high >= doctest::Approx(1.0f));
    CHECK(inkX.low == doctest::Approx(12.0f));
    CHECK(inkX.high == doctest::Approx(18.0f));
    CHECK(inkY.low == doctest::Approx(-18.0f));
    CHECK(inkY.high == doctest::Approx(-10.0f));
    REQUIRE(waist.Width() >= 0.0f);
    CHECK(waist.Middle() == doctest::Approx(15.0f));
    CHECK(waist.Width() < inkX.Width());
    CHECK(waist.Width() <= doctest::Approx(above.Width()));
    CHECK(waist.Width() <= doctest::Approx(below.Width()));
  }

  TEST_CASE("Turning off the loading arrow leaves just the original hourglass") {
    CheckPoints(GetWaitPointer(colors, false), GetCursorArt(CursorIcon::Glass, colors.arrow, colors.edge));
  }

  TEST_CASE("All five rocks have a single wide filled silhouette") {
    for (ThingIcon icon : { ThingIcon::Rock, ThingIcon::Helium, ThingIcon::Uranium, ThingIcon::Silicon, ThingIcon::Carbon }) {
      CAPTURE(icon);
      const LineArt art = GetThingArt(icon);
      Bounds outside;
      for (const auto& stroke : art.strokes)
        outside.Add(stroke);
      size_t shells = 0;
      for (const auto& stroke : art.strokes) {
        if (!stroke.bClosed || !stroke.bFilled || stroke.points.size() < 3)
          continue;
        Bounds b;
        b.Add(stroke);
        if (b.x.low == outside.x.low && b.x.high == outside.x.high &&
            b.y.low == outside.y.low && b.y.high == outside.y.high)
          ++shells;
      }
      CHECK(shells == 1);
      CHECK(outside.x.Width() >= 18.0f);
      CHECK(outside.y.Width() >= 12.0f);
      CHECK(outside.y.Width() <= 16.0f);
    }
  }

  TEST_CASE("Tech and Power are blue at the original opacity") {
    for (ThingIcon icon : { ThingIcon::Tech, ThingIcon::Power }) {
      CAPTURE(icon);
      for (float alpha : { 0.25f, 0.8f }) {
        const ShapeColor color = GetThingColor(icon, { 1.0f, 0.5f, 0.1f, alpha });
        CHECK(color.blue > color.red);
        CHECK(color.blue > color.green);
        CHECK(color.blue >= 0.95f);
        CHECK(color.red <= 0.75f);
        CHECK(std::fabs(color.alpha - alpha) <= 0.01f);
      }
    }
  }

  TEST_CASE("Artifact, Probe, Flag and Missile keep their tint") {
    const ShapeColor tint{ 0.9f, 0.65f, 0.2f, 0.4f };
    for (ThingIcon icon : { ThingIcon::Artifact, ThingIcon::Probe, ThingIcon::Flag, ThingIcon::Missile }) {
      CAPTURE(icon);
      CHECK(SameColor(GetThingColor(icon, tint), tint));
    }
  }

  TEST_CASE("The filled parts of the Aleph line up after a half turn") {
    const LineArt art = GetThingArt(ThingIcon::Aleph);
    LineArt::Points centers;
    for (const auto& stroke : art.strokes) {
      if (stroke.bFilled) {
        REQUIRE(stroke.points.size() >= 3);
        Bounds b;
        b.Add(stroke);
        centers.emplace_back(b.x.Middle(), b.y.Middle());
      }
    }
    for (const auto& ring : art.rings)
      if (ring.bFilled)
        centers.emplace_back(ring.x, ring.y);
    int offCenter = 0;
    for (const auto& a : centers) {
      if (std::hypot(a.first - 12.0f, a.second - 12.0f) <= 0.75f)
        continue;
      ++offCenter;
      bool matched = false;
      for (const auto& b : centers)
        if (&a != &b && std::hypot(24.0f - a.first - b.first, 24.0f - a.second - b.second) <= 1.5f)
          matched = true;
      CHECK(matched);
    }
    REQUIRE(offCenter >= 2);
  }

  TEST_CASE("A mine on a special rock shows a circle inside an arc open at the bottom") {
    const LineArt art = GetPortArt(504);
    CHECK(art.strokes.empty());
    bool found = false;
    for (const auto& circle : art.rings) {
      if (circle.radius <= 0.0f || std::fabs(circle.sweep) != doctest::Approx(360.0f))
        continue;
      for (const auto& arc : art.rings) {
        const float distance = std::hypot(circle.x - arc.x, circle.y - arc.y);
        if (arc.radius > circle.radius && distance + circle.radius <= arc.radius &&
            Covers(arc, 90.0f) && !Covers(arc, 270.0f))
          found = true;
      }
    }
    CHECK(found);
  }

  TEST_CASE("The tall gunship has three openings down the middle") {
    const LineArt art = GetStrikeArt(107);
    Bounds b;
    for (const auto& stroke : art.strokes)
      b.Add(stroke);
    for (const auto& ring : art.rings) {
      for (float angle : { ring.start, ring.start + ring.sweep })
        b.y.Add(ring.y - ring.radius * std::sin(angle * 3.14159265f / 180.0f));
      if (Covers(ring, 90.0f))
        b.y.Add(ring.y - ring.radius);
      if (Covers(ring, 270.0f))
        b.y.Add(ring.y + ring.radius);
    }
    CHECK(b.y.Width() >= 18.0f);
    int openings = 0;
    bool filled = FilledAtMiddle(art, 5.0f);
    for (int step = 51; step <= 180; ++step) {
      const bool next = FilledAtMiddle(art, static_cast<float>(step) / 10.0f);
      if (filled && !next)
        ++openings;
      filled = next;
    }
    CHECK(openings == 3);
  }

  TEST_CASE("The Defend shield and Repair wrench are mostly filled") {
    for (int id : { 3, 6 }) {
      CAPTURE(id);
      const LineArt art = GetOrderArt(id);
      size_t solid = 0;
      for (const auto& stroke : art.strokes)
        if (stroke.bClosed && stroke.bFilled)
          ++solid;
      CHECK(solid > art.strokes.size() / 2);
    }
  }
}
