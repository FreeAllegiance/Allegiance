// The nine orders beside a name and on the mouse pointer.
#include "ordericons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace {
  const ShapeColor ink{ 1.0f, 0.5f, 0.25f, 1.0f };
  const ShapeColor edge{ 0.0f, 0.0f, 0.25f, 1.0f };

  bool HasColor(const AimShape& shape, const ShapeColor& color) {
    for (const ShapePoint& p : shape.GetPoints())
      if (p.color.red == color.red && p.color.green == color.green && p.color.blue == color.blue && p.color.alpha == color.alpha)
        return true;
    return false;
  }

  struct Bounds {
    float left = 1000.0f, right = -1000.0f, low = 1000.0f, high = -1000.0f;

    void Add(float x, float y) {
      left = std::min(left, x);
      right = std::max(right, x);
      low = std::min(low, y);
      high = std::max(high, y);
    }
  };

  Bounds GetBounds(const AimShape& shape) {
    Bounds b;
    for (const ShapePoint& p : shape.GetPoints())
      b.Add(p.x, p.y);
    return b;
  }

  Bounds GetBounds(const LineArt::Stroke& stroke) {
    Bounds b;
    for (const auto& p : stroke.points)
      b.Add(p.first, p.second);
    return b;
  }

  // Compare the actual lines regardless of their order or which end came first.
  using Point = std::pair<float, float>;
  struct Segment {
    Point a, b;
    float dx() const { return b.first - a.first; }
    float dy() const { return b.second - a.second; }
    float Side(Point p) const { return dx() * (p.second - a.second) - dy() * (p.first - a.first); }
    bool operator<(const Segment& s) const { return std::tie(a, b) < std::tie(s.a, s.b); }
    bool operator==(const Segment& s) const { return a == s.a && b == s.b; }
  };

  std::set<Segment> Lines(const LineArt& art) {
    std::set<Segment> lines;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      for (size_t i = 1; i < p.size() + (stroke.bClosed && !p.empty()); ++i) {
        Point a = p[i - 1], b = p[i % p.size()];
        if (a != b)
          lines.insert({ std::min(a, b), std::max(a, b) });
      }
    }
    return lines;
  }

  bool SameDrawing(const LineArt& a, const LineArt& b) {
    auto rings = [](const LineArt& art) {
      std::set<std::tuple<float, float, float, float, float>> result;
      for (const auto& r : art.rings)
        result.emplace(r.x, r.y, r.radius, r.start, r.sweep);
      return result;
    };
    return Lines(a) == Lines(b) && rings(a) == rings(b);
  }

  bool Rectangle(const LineArt::Stroke& stroke) {
    if (!stroke.bClosed || stroke.points.size() != 4)
      return false;
    const Bounds b = GetBounds(stroke);
    const auto lines = Lines({ { stroke } });
    if (lines.size() != 4 || b.left >= b.right || b.low >= b.high)
      return false;
    for (const auto& s : lines)
      if (s.dx() && s.dy())
        return false;
    return true;
  }

  AimShape Draw(const LineArt& art) {
    AimShape shape;
    const float unit = 16.0f / 24.0f;
    art.AddLines(shape, unit, 2.5f, edge);
    art.AddInsides(shape, unit, ink);
    art.AddLines(shape, unit, 1.25f, ink);
    return shape;
  }

  void CheckEmpty(int id, bool on = c_bSharpOrderIcons) {
    CAPTURE(id);
    const LineArt art = GetOrderArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetOrderPointer(id, ink, edge, on).GetPoints().empty());
    CHECK(GetOrderFile(id, on).empty());
  }
}

TEST_SUITE("Order icons") {
  TEST_CASE("The cursor names and files follow the command table") {
    CHECK(c_bSharpOrderIcons);
    int id = 0;
    for (const std::string name : { "attack", "capture", "defend", "pickup", "goto", "repair", "join", "mine", "build" }) {
      ++id;
      CAPTURE(name);
      CHECK(GetOrderIconId(name) == id);
      CHECK(GetOrderFile(id) == "order-" + name);
    }
  }

  TEST_CASE("Other cursors have no order id") {
    for (const char* name : { "default", "drop", "drag", "" }) {
      CAPTURE(name);
      CHECK(GetOrderIconId(name) == -1);
    }
  }

  TEST_CASE("Only the radar treats zero as Go to") {
    for (int id : { -1, 0, 10 })
      CheckEmpty(id);
  }

  TEST_CASE("Each drawing has ink and stays two units inside the square") {
    for (int id = 1; id <= 9; ++id) {
      CAPTURE(id);
      const LineArt art = GetOrderArt(id);
      for (const auto& stroke : art.strokes) {
        REQUIRE(stroke.points.size() >= 2);
        for (const auto& p : stroke.points) {
          CHECK((p.first >= 2.0f && p.first <= 22.0f));
          CHECK((p.second >= 2.0f && p.second <= 22.0f));
        }
      }
      for (const auto& r : art.rings) {
        CHECK(r.radius > 0.0f);
        CHECK((r.x - r.radius >= 2.0f && r.x + r.radius <= 22.0f));
        CHECK((r.y - r.radius >= 2.0f && r.y + r.radius <= 22.0f));
      }
      CHECK(HasColor(Draw(art), ink));
    }
  }

  TEST_CASE("All nine drawings differ") {
    for (int id = 2; id <= 9; ++id) {
      CAPTURE(id);
      for (int other = 1; other < id; ++other) {
        CAPTURE(other);
        CHECK_FALSE(SameDrawing(GetOrderArt(id), GetOrderArt(other)));
      }
    }
  }

  TEST_CASE("Attack has a ring with four arms and a dot in the middle") {
    const LineArt art = GetOrderArt(1);
    REQUIRE(art.rings.size() == 2);
    const bool dotFirst = art.rings.front().bFilled;
    const auto& r = dotFirst ? art.rings.back() : art.rings.front();
    const auto& dot = dotFirst ? art.rings.front() : art.rings.back();
    CHECK_FALSE(r.bFilled);
    CHECK(std::fabs(r.sweep) == doctest::Approx(360.0f));
    CHECK(dot.bFilled);
    CHECK(dot.x == r.x);
    CHECK(dot.y == r.y);
    CHECK((dot.radius >= 0.75f && dot.radius <= r.radius / 3.0f));
    bool left = false, right = false, top = false, bottom = false;
    const auto lines = Lines(art);
    CHECK(lines.size() == 4);
    for (const auto& s : lines) {
      if (!s.dy() && s.a.second == r.y) {
        left |= s.b.first < r.x;
        right |= s.a.first > r.x;
      }
      if (!s.dx() && s.a.first == r.x) {
        top |= s.b.second < r.y;
        bottom |= s.a.second > r.y;
      }
    }
    CHECK((left && right && top && bottom));
  }

  TEST_CASE("Capture has a rectangular flag on a straight pole") {
    const LineArt art = GetOrderArt(2);
    bool flag = false;
    for (const auto& stroke : art.strokes) {
      if (!Rectangle(stroke))
        continue;
      const Bounds b = GetBounds(stroke);
      for (const auto& s : Lines(art))
        if (!s.dx() && (s.a.first == b.left || s.a.first == b.right) && s.a.second <= b.high && s.b.second > b.high)
          flag = true;
    }
    CHECK(flag);
  }

  TEST_CASE("Defend has a diagonal across the shield") {
    const LineArt art = GetOrderArt(3);
    bool shield = false, diagonal = false;
    for (const auto& stroke : art.strokes) {
      if (stroke.bClosed && stroke.points.size() >= 5)
        shield = true;
      if (!stroke.bClosed)
        for (const auto& s : Lines({ { stroke } }))
          diagonal |= s.dx() >= 6.0f && std::fabs(s.dy()) >= 6.0f;
    }
    CHECK(shield);
    CHECK(diagonal);
  }

  TEST_CASE("Pickup has a claw above a box") {
    const LineArt art = GetOrderArt(4);
    bool claw = false;
    for (const auto& stroke : art.strokes) {
      if (!Rectangle(stroke))
        continue;
      const Bounds box = GetBounds(stroke);
      const float middle = (box.left + box.right) / 2.0f;
      bool left = false, right = false;
      for (const auto& s : Lines(art)) {
        if (std::min(s.a.second, s.b.second) >= box.low || !s.dy())
          continue;
        left |= s.a.first < middle && s.b.first <= middle;
        right |= s.a.first >= middle && s.b.first > middle;
      }
      claw |= left && right;
    }
    CHECK(claw);
  }

  TEST_CASE("Go to ends in an X beyond the arrow at the upper right") {
    const auto lines = Lines(GetOrderArt(5));
    bool found = false;
    for (const auto& a : lines) {
      if (a.a.first <= 12.0f || std::max(a.a.second, a.b.second) >= 12.0f || a.dy() <= 0.0f)
        continue;
      for (const auto& b : lines) {
        if (b.a.first <= 12.0f || b.a.second >= 12.0f || b.dy() >= 0.0f)
          continue;
        if (a.Side(b.a) * a.Side(b.b) >= 0.0f || b.Side(a.a) * b.Side(a.b) >= 0.0f)
          continue;
        for (const auto& shaft : lines)
          if (shaft.a.first < 12.0f && shaft.a.second > 12.0f && shaft.dx() > 0.0f && shaft.dy() < 0.0f &&
              shaft.b.first < a.b.first && shaft.b.second > a.a.second)
            found = true;
      }
    }
    CHECK(found);
  }

  TEST_CASE("Repair has a diagonal handle and wrench jaws") {
    const LineArt art = GetOrderArt(6);
    bool wrench = false;
    for (const auto& s : Lines(art)) {
      if (s.dx() < 6.0f || std::fabs(s.dy()) < 6.0f)
        continue;
      const Point head = s.dy() < 0.0f ? s.b : s.a;
      bool left = false, right = false;
      for (const auto& stroke : art.strokes)
        for (const auto& p : stroke.points)
          if (p.second < head.second) {
            left |= s.Side(p) < 0.0f;
            right |= s.Side(p) > 0.0f;
          }
      wrench |= left && right;
    }
    CHECK(wrench);
  }

  TEST_CASE("Join has two stacked forms") {
    const LineArt art = GetOrderArt(7);
    bool stacked = false;
    for (const auto& upper : art.strokes)
      for (const auto& lower : art.strokes) {
        const Bounds a = GetBounds(upper), b = GetBounds(lower);
        if (a.left < a.right && b.left < b.right && a.low < b.low && a.high < b.high &&
            a.left < b.right && b.left < a.right && upper.points.size() >= 3 && lower.points.size() >= 3)
          stacked = true;
      }
    CHECK(stacked);
  }

  TEST_CASE("Mine and Build have different heads and handles and neither is Attack") {
    std::set<Segment> heads[2], handles[2];
    for (int i = 0; i < 2; ++i) {
      const LineArt art = GetOrderArt(8 + i);
      CHECK_FALSE(SameDrawing(art, GetOrderArt(1)));
      for (const auto& s : Lines(art)) {
        if (std::max(s.a.second, s.b.second) <= 12.0f)
          heads[i].insert(s);
        if (std::max(s.a.second, s.b.second) > 12.0f && std::fabs(s.dy()) >= 5.0f)
          handles[i].insert(s);
      }
      CHECK_FALSE(heads[i].empty());
      CHECK_FALSE(handles[i].empty());
    }
    CHECK(heads[0] != heads[1]);
    CHECK(handles[0] != handles[1]);
  }

  TEST_CASE("Each pointer has whole triangles in ink and edge colors") {
    for (int id = 1; id <= 9; ++id) {
      CAPTURE(id);
      const AimShape shape = GetOrderPointer(id, ink, edge);
      CHECK_FALSE(shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& p : shape.GetPoints())
        CHECK((std::isfinite(p.x) && std::isfinite(p.y)));
      CHECK(HasColor(shape, ink));
      CHECK(HasColor(shape, edge));
    }
  }

  TEST_CASE("The pointer shifts the 16 pixel drawing to its hot spot") {
    const Point shift[] = {
      { 1.0f, 1.0f }, { 3.0f, 6.0f }, { 1.0f, 1.0f }, { 1.0f, 5.0f }, { -3.0f, -2.0f },
      { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f }
    };
    for (int id = 1; id <= 9; ++id) {
      CAPTURE(id);
      const AimShape drawing = Draw(GetOrderArt(id));
      const AimShape pointer = GetOrderPointer(id, ink, edge);
      REQUIRE_FALSE(drawing.GetPoints().empty());
      REQUIRE_FALSE(pointer.GetPoints().empty());
      const Bounds a = GetBounds(drawing), b = GetBounds(pointer);
      const Point offset = shift[id - 1];
      CHECK(b.left == doctest::Approx(a.left + offset.first));
      CHECK(b.right == doctest::Approx(a.right + offset.first));
      CHECK(b.low == doctest::Approx(a.low + offset.second));
      CHECK(b.high == doctest::Approx(a.high + offset.second));
    }
  }

  TEST_CASE("Switching off the sharp icons leaves all nine empty") {
    for (int id = 1; id <= 9; ++id)
      CheckEmpty(id, false);
  }
}
