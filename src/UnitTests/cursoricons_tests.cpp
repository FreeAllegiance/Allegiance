#include "cursoricons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const ShapeColor c_ink{ 0.25f, 0.5f, 1.0f, 1.0f };
  const ShapeColor c_edge{ 0.0f, 0.0f, 0.0f, 1.0f };
  const ShapeColor c_yellow{ 1.0f, 1.0f, 0.0f, 1.0f };
  const CursorIcon c_icons[] = { CursorIcon::Cross, CursorIcon::Rings, CursorIcon::Glass };
  const float c_middle = 1.0f;  // cursor.mdl moves the 16 square by (-7, -7)

  bool IsColor(const ShapePoint& point, const ShapeColor& color) {
    return point.color.red == doctest::Approx(color.red) && point.color.green == doctest::Approx(color.green)
        && point.color.blue == doctest::Approx(color.blue) && point.color.alpha == doctest::Approx(color.alpha);
  }

  struct Span {
    float low = 100.0f, high = -100.0f;

    void Add(float value) {
      low = std::min(low, value);
      high = std::max(high, value);
    }

    float Width() const { return high - low; }
  };

  // Include the solid lines of thin strokes, even when the triangles have zero width.
  template<class F>
  void ForInkEdges(const AimShape& shape, F visit) {
    const auto& points = shape.GetPoints();
    for (size_t i = 0; i + 2 < points.size(); i += 3) {
      for (int j = 0; j < 3; ++j) {
        const ShapePoint& a = points[i + j];
        const ShapePoint& b = points[i + (j + 1) % 3];
        if (IsColor(a, c_ink) && IsColor(b, c_ink))
          visit(a.x - c_middle, a.y - c_middle, b.x - c_middle, b.y - c_middle);
      }
    }
  }

  // Where a solid edge meets the middle row (swap x and y for the middle column).
  void AtMiddle(Span& span, float x, float y, float u, float v) {
    if (y == doctest::Approx(0.0f))
      span.Add(x);
    if (v == doctest::Approx(0.0f))
      span.Add(u);
    if (y * v < 0.0f)
      span.Add(x + (u - x) * y / (y - v));
  }
}

TEST_SUITE("Cursor icons") {
  TEST_CASE("Normal, choose a target and loading use the sharp pointers") {
    CHECK(c_bSharpCursorIcons);
    CHECK(GetCursorIcon("default") == CursorIcon::Cross);
    CHECK(GetCursorIcon("select") == CursorIcon::Rings);
    CHECK(GetCursorIcon("wait") == CursorIcon::Glass);
    for (const char* name : { "default", "select", "wait" })
      CHECK(GetCursorIcon(name, false) == CursorIcon::Previous);
  }

  TEST_CASE("Move the map, drop and not allowed use the Modern pointers") {
    for (const char* name : { "drag", "drop", "illegal" }) {
      CHECK(GetCursorIcon(name) == CursorIcon::Modern);
      CHECK(GetCursorIcon(name, false) == CursorIcon::Previous);
    }
  }

  TEST_CASE("Orders and unrecognized names keep the previous pointer") {
    for (const char* name : { "attack", "capture", "defend", "pickup", "goto", "repair", "join", "mine", "build", "", "unknown" }) {
      CHECK(GetCursorIcon(name) == CursorIcon::Previous);
      CHECK(GetCursorIcon(name, false) == CursorIcon::Previous);
    }
  }

  TEST_CASE("Previous and Modern have no triangles here") {
    for (CursorIcon icon : { CursorIcon::Previous, CursorIcon::Modern })
      CHECK(GetCursorArt(icon, c_ink, c_edge).GetPoints().empty());
  }

  TEST_CASE("Each sharp pointer has finite triangles in its foreground and edge colors") {
    for (CursorIcon icon : c_icons) {
      const AimShape shape = GetCursorArt(icon, c_ink, c_edge);
      const ShapeColor foreground = icon == CursorIcon::Rings ? c_yellow : c_ink;
      bool hasInk = false, hasEdge = false;
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints()) {
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
        CHECK((std::isfinite(point.color.red) && std::isfinite(point.color.green)
            && std::isfinite(point.color.blue) && std::isfinite(point.color.alpha)));
        if (point.color.alpha == doctest::Approx(1.0f)) {
          CHECK((IsColor(point, foreground) || IsColor(point, c_edge)));
          hasInk |= IsColor(point, foreground);
          hasEdge |= IsColor(point, c_edge);
        }
      }
      CHECK(hasInk);
      CHECK(hasEdge);
    }
  }

  TEST_CASE("The four arms of the cross leave a pixel clear around the middle") {
    const AimShape shape = GetCursorArt(CursorIcon::Cross, c_ink, c_edge);
    Span horizontal, vertical;
    for (const ShapePoint& point : shape.GetPoints()) {
      if (IsColor(point, c_ink))
        CHECK(std::hypot(point.x - c_middle, point.y - c_middle) >= doctest::Approx(1.0f));
    }
    ForInkEdges(shape, [&](float x, float y, float u, float v) {
      AtMiddle(horizontal, x, y, u, v);
      AtMiddle(vertical, y, x, v, u);
      // Check the closest point of the segment as well as its ends.
      const float dx = u - x, dy = v - y;
      const float lengthSquared = dx * dx + dy * dy;
      if (lengthSquared > 0.0f) {
        const float t = -(x * dx + y * dy) / lengthSquared;
        if (t > 0.0f && t < 1.0f)
          CHECK(std::hypot(x + t * dx, y + t * dy) >= doctest::Approx(1.0f));
      }
    });
    for (Span arm : { horizontal, vertical }) {
      CHECK(arm.low <= doctest::Approx(-1.0f));
      CHECK(arm.high >= doctest::Approx(1.0f));
    }
  }

  TEST_CASE("Three separate yellow rings go all the way around the middle") {
    const AimShape shape = GetCursorArt(CursorIcon::Rings, c_ink, c_edge);
    const float radii[] = { 1.5f, 4.0f, 7.0f };
    bool seen[3][8] = {};
    for (const ShapePoint& point : shape.GetPoints()) {
      if (!IsColor(point, c_yellow))
        continue;
      const float x = point.x - c_middle, y = point.y - c_middle;
      const float distance = std::hypot(x, y);
      const int sector = (x < 0.0f ? 4 : 0) + (y < 0.0f ? 2 : 0) + (std::fabs(x) < std::fabs(y) ? 1 : 0);
      bool inBand = false;
      for (int i = 0; i < 3; ++i) {
        if (std::fabs(distance - radii[i]) <= doctest::Approx(0.75f)) {
          seen[i][sector] = true;
          inBand = true;
        }
      }
      CHECK(inBand);
    }
    for (const auto& ring : seen)
      for (bool present : ring)
        CHECK(present);
  }

  TEST_CASE("The hourglass has wide ends, a narrow waist and no arrow beside it") {
    const AimShape shape = GetCursorArt(CursorIcon::Glass, c_ink, c_edge);
    Span width, height, top, bottom, waist;
    for (const ShapePoint& point : shape.GetPoints()) {
      if (IsColor(point, c_ink)) {
        width.Add(point.x - c_middle);
        height.Add(point.y - c_middle);
      }
    }
    REQUIRE(height.Width() > 0.0f);
    CHECK(width.Width() < doctest::Approx(height.Width()));
    for (const ShapePoint& point : shape.GetPoints()) {
      if (!IsColor(point, c_ink))
        continue;
      if (point.y - c_middle == doctest::Approx(height.high))
        top.Add(point.x - c_middle);
      if (point.y - c_middle == doctest::Approx(height.low))
        bottom.Add(point.x - c_middle);
    }
    ForInkEdges(shape, [&](float x, float y, float u, float v) { AtMiddle(waist, x, y, u, v); });
    CHECK(top.Width() >= doctest::Approx(7.0f));
    CHECK(bottom.Width() >= doctest::Approx(7.0f));
    CHECK(waist.Width() >= doctest::Approx(0.0f));
    CHECK(waist.Width() <= doctest::Approx(3.0f));
    CHECK(width.low >= doctest::Approx(std::min(top.low, bottom.low)));
    CHECK(width.high <= doctest::Approx(std::max(top.high, bottom.high)));
  }

  TEST_CASE("At 1080 and 2160 only the fade can extend outside the 16 pixel square") {
    // The drawing is in pixels at either height. There is no window scale to pass in.
    for (CursorIcon icon : c_icons) {
      const AimShape shape = GetCursorArt(icon, c_ink, c_edge);
      CHECK(!shape.GetPoints().empty());
      for (const ShapePoint& point : shape.GetPoints()) {
        const float limit = point.color.alpha == doctest::Approx(1.0f) ? 8.0f : 8.5f;
        CHECK(std::fabs(point.x - c_middle) <= doctest::Approx(limit));
        CHECK(std::fabs(point.y - c_middle) <= doctest::Approx(limit));
      }
    }
  }
}
