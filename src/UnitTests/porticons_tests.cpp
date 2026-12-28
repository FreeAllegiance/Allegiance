// The old port signs on the 16 grid, redrawn on 24.
#include "porticons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const char* const names[] = {
    "ripstation", "refinery", "cc_sitelref", "iconspref", "iconsy", "iconddk", "iconshipyd",
    "Station", "iconpal", "iconres", "iconop", "icongarr", "iconstar", "iconsup", "iconadvsup",
    "iconexp", "iconadvexp", "icontac", "iconadvtac"
  };

  void CheckEmpty(int id, bool on = c_bSharpPortIcons) {
    CAPTURE(id);
    CHECK(GetPortFile(id, on).empty());
    const LineArt art = GetPortArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
  }

  bool SameDrawing(const AimShape& a, const AimShape& b) {
    const auto& left = a.GetPoints();
    const auto& right = b.GetPoints();
    if (left.size() != right.size())
      return false;
    for (size_t i = 0; i < left.size(); ++i)
      if (left[i].x != doctest::Approx(right[i].x) || left[i].y != doctest::Approx(right[i].y))
        return false;
    return true;
  }

  // Look along the segments so a bend or an extra point doesn't change the test.
  bool HasLineNear(const LineArt& art, float x, float y, float reach) {
    for (const auto& stroke : art.strokes) {
      const auto& points = stroke.points;
      for (size_t i = 1; i < points.size() + stroke.bClosed; ++i) {
        const auto& a = points[i - 1];
        const auto& b = points[i % points.size()];
        const float dx = b.first - a.first, dy = b.second - a.second;
        const float length2 = dx * dx + dy * dy;
        if (length2 == 0.0f)
          continue;
        const float along = ((x - a.first) * dx + (y - a.second) * dy) / length2;
        const float t = std::max(0.0f, std::min(1.0f, along));
        if (std::hypot(x - a.first - t * dx, y - a.second - t * dy) <= reach)
          return true;
      }
    }
    return false;
  }

  // Count crossings to the right of the point.
  bool IsFilled(const LineArt& art, float x, float y) {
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
          if (a.first + t * (b.first - a.first) > x)
            inside = !inside;
        }
      }
      if (inside)
        return true;
    }
    for (const auto& ring : art.rings)
      if (ring.bFilled && std::hypot(ring.x - x, ring.y - y) <= ring.radius)
        return true;
    return false;
  }
}

TEST_SUITE("Port signs") {
  TEST_CASE("Each old name gives its station id regardless of case") {
    CHECK(c_bSharpPortIcons);
    for (int id = 501; id <= 519; ++id) {
      CAPTURE(id);
      CHECK(GetPortId(names[id - 501]) == id);
    }
    CHECK(GetPortId("RIPSTATION") == 501);
    CHECK(GetPortId("IconAdvTac") == 519);
  }

  TEST_CASE("Unknown names and names with the switch off give zero") {
    for (const char* name : { "", "ripstation2", "ripstationbmp", "probe" })
      CHECK(GetPortId(name) == 0);
    for (const char* name : names) {
      CAPTURE(name);
      CHECK(GetPortId(name, false) == 0);
    }
  }

  TEST_CASE("Every station has its own fleet file") {
    std::set<std::string> files;
    for (int id = 501; id <= 519; ++id) {
      CAPTURE(id);
      const std::string file = GetPortFile(id);
      const char* stem = id == 508 ? "station" : names[id - 501];
      CHECK(file == std::string("fleet-") + stem);
      files.insert(file);
    }
    CHECK(files.size() == 19);
  }

  TEST_CASE("Unknown ids and stations with the switch off have no file or drawing") {
    for (int id : { 0, -1, 500, 520 })
      CheckEmpty(id);
    for (int id = 501; id <= 519; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink and leaves a margin on all four sides") {
    for (int id = 501; id <= 519; ++id) {
      CAPTURE(id);
      const LineArt art = GetPortArt(id);
      CHECK((!art.strokes.empty() || !art.rings.empty()));
      for (const auto& stroke : art.strokes) {
        CHECK(stroke.points.size() >= 2);
        for (const auto& point : stroke.points) {
          CHECK((point.first >= 1.0f && point.first <= 23.0f));
          CHECK((point.second >= 1.0f && point.second <= 23.0f));
        }
      }
      for (const auto& ring : art.rings) {
        CHECK(ring.radius > 0.0f);
        CHECK((ring.x - ring.radius >= 1.0f && ring.x + ring.radius <= 23.0f));
        CHECK((ring.y - ring.radius >= 1.0f && ring.y + ring.radius <= 23.0f));
      }
    }
  }

  TEST_CASE("All 19 silhouettes draw different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[19];
    for (int id = 501; id <= 519; ++id) {
      CAPTURE(id);
      const LineArt art = GetPortArt(id);
      AimShape& shape = shapes[id - 501];
      art.AddInsides(shape, 1.0f, color);
      art.AddLines(shape, 1.0f, 1.7f, color);
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints())
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
      if (!shape.GetPoints().empty()) {
        for (int other = 501; other < id; ++other) {
          CAPTURE(other);
          CHECK_FALSE(SameDrawing(shape, shapes[other - 501]));
        }
      }
    }
  }

  TEST_CASE("The teleporter arrow points down and left to a dot") {
    const LineArt art = GetPortArt(501);
    CHECK(HasLineNear(art, 21.0f, 2.5f, 2.5f));
    CHECK(HasLineNear(art, 17.0f, 7.0f, 2.0f));
    CHECK(HasLineNear(art, 11.0f, 12.5f, 2.0f));
    // Both sides of the arrowhead spread away from the shaft.
    CHECK(HasLineNear(art, 11.5f, 7.5f, 2.0f));
    CHECK(HasLineNear(art, 16.0f, 12.5f, 2.0f));
    CHECK(IsFilled(art, 5.5f, 18.5f));
    CHECK_FALSE(IsFilled(art, 5.5f, 12.0f));
  }

  TEST_CASE("The five tips surround a hollow or filled star") {
    for (int id = 508; id <= 519; ++id) {
      CAPTURE(id);
      const LineArt art = GetPortArt(id);
      CHECK(HasLineNear(art, 12.0f, 4.5f, 2.5f));
      CHECK(HasLineNear(art, 2.5f, 11.0f, 2.5f));
      CHECK(HasLineNear(art, 21.5f, 11.0f, 2.5f));
      CHECK(HasLineNear(art, 6.0f, 21.0f, 2.5f));
      CHECK(HasLineNear(art, 18.0f, 21.0f, 2.5f));
      const bool filled = id < 512 || id % 2 == 1;
      CHECK(IsFilled(art, 12.0f, 14.0f) == filled);
    }
  }

  TEST_CASE("Both tactical stars have a T at upper right") {
    for (int id : { 518, 519 }) {
      CAPTURE(id);
      const LineArt art = GetPortArt(id);
      CHECK(HasLineNear(art, 16.0f, 2.5f, 1.5f));
      CHECK(HasLineNear(art, 22.0f, 2.5f, 1.5f));
      CHECK(HasLineNear(art, 19.0f, 2.5f, 1.5f));
      CHECK(HasLineNear(art, 19.0f, 5.0f, 1.5f));
      CHECK(HasLineNear(art, 19.0f, 7.5f, 1.5f));
      CHECK_FALSE(HasLineNear(art, 22.0f, 7.0f, 1.0f));
    }
  }
}
