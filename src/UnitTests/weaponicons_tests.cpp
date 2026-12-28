// The pictures in front of the four weapon rows, on a 24 by 24 square with y down.
#include "weaponicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  struct Bounds {
    float left = 24.0f, right = 0.0f, top = 24.0f, bottom = 0.0f;

    void Add(float x, float y) {
      left = std::min(left, x);
      right = std::max(right, x);
      top = std::min(top, y);
      bottom = std::max(bottom, y);
    }

    float Width() const { return right - left; }
    float Height() const { return bottom - top; }
  };

  Bounds GetBounds(const LineArt::Points& points) {
    Bounds box;
    for (const auto& p : points)
      box.Add(p.first, p.second);
    return box;
  }

  bool HasHorizontalEdge(const LineArt::Stroke& stroke, float length) {
    const auto& points = stroke.points;
    for (size_t i = 1; i < points.size() + (stroke.bClosed ? 1 : 0); ++i) {
      const auto& a = points[i - 1];
      const auto& b = points[i % points.size()];
      if (a.second == doctest::Approx(b.second) && std::fabs(a.first - b.first) >= length)
        return true;
    }
    return false;
  }

  // Both tips of a jaw reach farther out along the handle than the bend between them.
  bool HasJaw(const LineArt& art, float dx, float dy) {
    auto reach = [=](const std::pair<float, float>& p) {
      return dx * (p.first - 12.0f) + dy * (p.second - 12.0f);
    };
    for (const auto& stroke : art.strokes) {
      const auto& points = stroke.points;
      if (stroke.bClosed || points.size() < 3 || points.front() == points.back())
        continue;
      const Bounds box = GetBounds(points);
      if ((dx > 0 ? box.left < 12.0f : box.right > 12.0f) ||
          (dy > 0 ? box.top < 12.0f : box.bottom > 12.0f))
        continue;
      for (const auto& p : points)
        if (reach(p) < std::min(reach(points.front()), reach(points.back())))
          return true;
    }
    return false;
  }
}

TEST_SUITE("Weapon icons") {
  TEST_CASE("The pistol has a long filled barrel above a filled grip on the right") {
    const LineArt art = GetWeaponArt(1);
    bool found = false;
    for (const auto& barrel : art.strokes) {
      const Bounds b = GetBounds(barrel.points);
      if (!barrel.bFilled || b.Height() <= 0.0f || b.Width() < 2.0f * b.Height() || !HasHorizontalEdge(barrel, 10.0f))
        continue;
      for (const auto& grip : art.strokes) {
        const Bounds g = GetBounds(grip.points);
        if (grip.bFilled && grip.points.size() >= 3 && g.Width() > 0.0f &&
            g.left + g.right > b.left + b.right && g.left <= b.right &&
            g.top >= b.top && g.top <= b.bottom && g.bottom > b.bottom)
          found = true;
      }
    }
    CHECK(found);
  }

  TEST_CASE("The missile is horizontal with fins above and below its left end") {
    const LineArt art = GetWeaponArt(2);
    LineArt::Points points;
    bool horizontal = false;
    for (const auto& stroke : art.strokes) {
      points.insert(points.end(), stroke.points.begin(), stroke.points.end());
      horizontal |= HasHorizontalEdge(stroke, 6.0f);
    }
    CHECK(horizontal);
    const Bounds box = GetBounds(points);
    CHECK(box.Width() > 1.3f * box.Height());
    Bounds tail, nose;
    for (const auto& p : points) {
      if (p.first < box.left + box.Width() / 2.0f)
        tail.Add(p.first, p.second);
      else
        nose.Add(p.first, p.second);
    }
    REQUIRE(nose.Height() > 0.0f);
    CHECK(tail.top < nose.top);
    CHECK(tail.bottom > nose.bottom);
  }

  TEST_CASE("The wrench has an open jaw at each end of a diagonal handle") {
    const LineArt art = GetWeaponArt(3);
    bool found = false;
    for (const auto& stroke : art.strokes) {
      const auto& points = stroke.points;
      for (size_t i = 1; i < points.size() + (stroke.bClosed ? 1 : 0); ++i) {
        const auto& a = points[i - 1];
        const auto& b = points[i % points.size()];
        if (std::fabs(b.first - a.first) < 6.0f || std::fabs(b.second - a.second) < 6.0f ||
            (a.first - 12.0f) * (b.first - 12.0f) >= 0.0f || (a.second - 12.0f) * (b.second - 12.0f) >= 0.0f)
          continue;
        const float dy = (b.first - a.first) * (b.second - a.second) > 0.0f ? 1.0f : -1.0f;
        found |= HasJaw(art, -1.0f, -dy) && HasJaw(art, 1.0f, dy);
      }
    }
    CHECK(found);
  }

  TEST_CASE("The wide turret has separate horizontal barrels above and below the middle") {
    const LineArt art = GetWeaponArt(4);
    Bounds box;
    bool upper = false, lower = false;
    for (const auto& stroke : art.strokes) {
      const Bounds b = GetBounds(stroke.points);
      for (const auto& p : stroke.points)
        box.Add(p.first, p.second);
      if (b.Width() > b.Height() && HasHorizontalEdge(stroke, 6.0f)) {
        upper |= b.bottom < 12.0f;
        lower |= b.top > 12.0f;
      }
    }
    CHECK(box.Width() > box.Height());
    CHECK(upper);
    CHECK(lower);
  }

  TEST_CASE("None, cargo and unknown rows have no picture") {
    for (int row : { 0, 5, -1 }) {
      CAPTURE(row);
      const LineArt art = GetWeaponArt(row);
      CHECK(art.strokes.empty());
      CHECK(art.rings.empty());
    }
  }

  TEST_CASE("Each weapon has its own paths with ink inside the two unit margin") {
    std::set<std::vector<LineArt::Points>> drawings;
    for (int row : { 1, 2, 3, 4 }) {
      CAPTURE(row);
      const LineArt art = GetWeaponArt(row);
      std::vector<LineArt::Points> paths;
      bool ink = false;
      for (const auto& stroke : art.strokes) {
        paths.push_back(stroke.points);
        for (const auto& p : stroke.points) {
          CHECK((p.first >= 2.0f && p.first <= 22.0f));
          CHECK((p.second >= 2.0f && p.second <= 22.0f));
          ink |= p != stroke.points.front();
        }
      }
      for (const auto& ring : art.rings) {
        CHECK(ring.radius > 0.0f);
        CHECK((ring.x - ring.radius >= 2.0f && ring.x + ring.radius <= 22.0f));
        CHECK((ring.y - ring.radius >= 2.0f && ring.y + ring.radius <= 22.0f));
        ink |= ring.radius > 0.0f && ring.sweep != 0.0f;
      }
      CHECK(ink);
      std::sort(paths.begin(), paths.end());
      CHECK(drawings.insert(paths).second);
    }
  }

  TEST_CASE("Only the four weapon files change with sharp icons on") {
    CHECK(c_bSharpWeaponIcons);
    for (const char* name : { "weapon", "missile", "equipment", "turret" }) {
      const std::string file = std::string("part-") + name;
      const std::string sharp = std::string("sharp-") + name;
      CHECK(GetWeaponFile(file) == sharp);
      CHECK(GetWeaponFile(file, true) == sharp);
      CHECK(GetWeaponFile(file, false) == file);
    }
  }

  TEST_CASE("Cargo, partial matches and the empty name keep their files") {
    for (const char* file : { "part-cargo", "missile", "part-weapon-2", "" }) {
      CHECK(GetWeaponFile(file) == file);
      CHECK(GetWeaponFile(file, false) == file);
    }
  }
}
