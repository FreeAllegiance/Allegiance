// The cargo box and the two gauges, on a 24 by 24 square with y down.
#include "cargoicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <set>

namespace {
  struct Bounds {
    float left = 24.0f, right = 0.0f, top = 24.0f, bottom = 0.0f;

    Bounds(const LineArt::Stroke& stroke) {
      for (const auto& p : stroke.points) {
        left = std::min(left, p.first);
        right = std::max(right, p.first);
        top = std::min(top, p.second);
        bottom = std::max(bottom, p.second);
      }
    }

    float Width() const { return right - left; }
    float Height() const { return bottom - top; }
  };

  bool IsOutline(const LineArt::Stroke& stroke) {
    return stroke.points.size() >= 4 && (stroke.bClosed || stroke.points.front() == stroke.points.back());
  }

  bool HasSides(const LineArt& art, const Bounds& front) {
    bool top = false;
    float farEdge = front.right;
    std::set<float> seams;
    for (const auto& stroke : art.strokes) {
      const auto& points = stroke.points;
      for (size_t i = 1; i < points.size() + (stroke.bClosed ? 1 : 0); ++i) {
        auto a = points[i - 1], b = points[i % points.size()];
        if (a.first > b.first)
          std::swap(a, b);
        if (a.first == doctest::Approx(b.first)) {
          if (a.first > front.right && a.second != doctest::Approx(b.second) &&
              std::min(a.second, b.second) < front.bottom && std::max(a.second, b.second) > front.top)
            seams.insert(a.first);
        } else if (b.second < a.second) {
          top |= a.second == doctest::Approx(front.top) && a.first >= front.left && a.first <= front.right;
          if (a.first == doctest::Approx(front.right) && a.second == doctest::Approx(front.bottom))
            farEdge = b.first;
        }
      }
    }
    // The far edge of the right face is not a seam.
    return top && seams.count(farEdge) && std::count_if(seams.begin(), seams.end(), [=](float x) { return x < farEdge; }) >= 2;
  }
}

TEST_SUITE("Cargo icons") {
  TEST_CASE("The box has a front, a slanting top and two or more seams on the right face") {
    const LineArt art = GetCargoArt("part-cargo");
    bool found = false;
    for (const auto& stroke : art.strokes) {
      const Bounds front(stroke);
      if (IsOutline(stroke) && front.Width() > 0.0f && front.Height() > 0.0f && HasSides(art, front))
        found = true;
    }
    CHECK(found);
  }

  TEST_CASE("The fuel pump has a window inside and a hose on the right") {
    const LineArt art = GetCargoArt("gauge-fuel");
    CHECK(art.strokes.size() >= 3);
    bool found = false;
    for (const auto& pump : art.strokes) {
      const Bounds body(pump);
      if (!IsOutline(pump) || body.Height() <= body.Width())
        continue;
      bool window = false, hose = false;
      for (const auto& stroke : art.strokes) {
        const Bounds b(stroke);
        window |= IsOutline(stroke) && b.Width() > 0.0f && b.Height() > 0.0f &&
                  b.left > body.left && b.right < body.right && b.top > body.top && b.bottom < body.bottom;
        hose |= stroke.points.size() >= 3 && b.left >= (body.left + body.right) / 2.0f &&
                b.right > body.right && b.Height() > 0.0f && b.top < body.bottom && b.bottom > body.top;
      }
      found |= window && hose;
    }
    CHECK(found);
  }

  TEST_CASE("Three rounds lie one above another with their tips pointing right past the middle") {
    const LineArt art = GetCargoArt("gauge-ammo");
    std::vector<Bounds> rounds;
    for (const auto& stroke : art.strokes) {
      const Bounds b(stroke);
      if (!IsOutline(stroke) || b.Width() <= b.Height() || b.Height() <= 0.0f)
        continue;
      rounds.push_back(b);
      CHECK(b.right > 12.0f);
      for (const auto& p : stroke.points) {
        if (p.first == doctest::Approx(b.right))
          CHECK((p.second > b.top && p.second < b.bottom));
      }
    }
    REQUIRE(rounds.size() == 3);
    std::sort(rounds.begin(), rounds.end(), [](const Bounds& a, const Bounds& b) { return a.top < b.top; });
    CHECK(rounds[0].bottom <= rounds[1].top);
    CHECK(rounds[1].bottom <= rounds[2].top);
  }

  TEST_CASE("All three pictures differ and stay inside the two unit margin") {
    std::set<std::vector<LineArt::Points>> drawings;
    for (const char* file : { "part-cargo", "gauge-fuel", "gauge-ammo" }) {
      CAPTURE(file);
      const LineArt art = GetCargoArt(file);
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
      }
      CHECK(ink);
      std::sort(paths.begin(), paths.end());
      CHECK(drawings.insert(paths).second);
    }
  }

  TEST_CASE("Equipment and the empty name have no picture") {
    for (const char* file : { "part-equipment", "" }) {
      const LineArt art = GetCargoArt(file);
      CHECK(art.strokes.empty());
      CHECK(art.rings.empty());
    }
  }

  TEST_CASE("Cargo, fuel and ammo change files only with sharp icons on") {
    CHECK(c_bSharpCargoIcons);
    for (const char* name : { "cargo", "fuel", "ammo" }) {
      const std::string file = std::string(name) == "cargo" ? "part-cargo" : std::string("gauge-") + name;
      const std::string sharp = std::string("sharp-") + name;
      CHECK(GetCargoFile(file) == sharp);
      CHECK(GetCargoFile(file, true) == sharp);
      CHECK(GetCargoFile(file, false) == file);
    }
  }

  TEST_CASE("The other four parts, sharp cargo and the energy gauge keep their files") {
    for (const char* file : { "part-weapon", "part-missile", "part-equipment", "part-turret", "sharp-cargo", "gauge-energy" }) {
      CAPTURE(file);
      CHECK(GetCargoFile(file) == file);
      CHECK(GetCargoFile(file, false) == file);
    }
  }
}
