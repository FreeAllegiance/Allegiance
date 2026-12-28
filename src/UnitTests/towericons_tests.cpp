// The old tower, plasma and nova marks, redrawn on the 24 by 24 grid.
#include "towericons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const char* const c_names[] = {
    "dn_hipdcm", "dn_hipdch", "dn_hipdst", "dn_hipdsh", "dn_hipdta",
    "dn_hipdts", "dn_hipdtg", "dn_hipdex", "dn_hipdeh", "dn_hipdnb"
  };

  bool IsEmpty(const LineArt& art) {
    return art.strokes.empty() && art.rings.empty();
  }

  AimShape DrawTower(int id) {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    const LineArt art = GetTowerArt(id);
    AimShape shape;
    art.AddInsides(shape, 1.0f, color);
    art.AddLines(shape, 1.0f, 1.7f, color);
    return shape;
  }

  bool SameDrawing(const AimShape& a, const AimShape& b) {
    const auto& left = a.GetPoints();
    const auto& right = b.GetPoints();
    if (left.size() != right.size())
      return false;
    for (size_t i = 0; i < left.size(); ++i) {
      if (left[i].x != doctest::Approx(right[i].x) || left[i].y != doctest::Approx(right[i].y))
        return false;
    }
    return true;
  }

  // The middle of the drawing is (0, 0). It must be on the same side of all three edges.
  bool HasInkAtMiddle(const AimShape& shape) {
    const auto& points = shape.GetPoints();
    for (size_t i = 0; i + 2 < points.size(); i += 3) {
      const ShapePoint& a = points[i];
      const ShapePoint& b = points[i + 1];
      const ShapePoint& c = points[i + 2];
      const float ab = a.x * b.y - a.y * b.x;
      const float bc = b.x * c.y - b.y * c.x;
      const float ca = c.x * a.y - c.y * a.x;
      if (ab + bc + ca != 0.0f && ((ab >= 0.0f && bc >= 0.0f && ca >= 0.0f) ||
                                  (ab <= 0.0f && bc <= 0.0f && ca <= 0.0f)))
        return true;
    }
    return false;
  }
}

TEST_SUITE("Tower icons") {
  TEST_CASE("The ten old names keep their ids regardless of ASCII case") {
    CHECK(c_bSharpTowerIcons);
    for (int id = 601; id <= 610; ++id) {
      CAPTURE(id);
      CHECK(GetTowerId(c_names[id - 601]) == id);
    }
    CHECK(GetTowerId("DN_HIPDCM") == 601);
    CHECK(GetTowerId("Dn_HipDnB") == 610);
  }

  TEST_CASE("Only whole names match and the switch turns off all ten") {
    for (const char* name : { "", "dn_hipdcm2", "dn_hipdcmbmp", "probe" })
      CHECK(GetTowerId(name) == 0);
    for (const char* name : c_names)
      CHECK(GetTowerId(name, false) == 0);
  }

  TEST_CASE("Each fleet file keeps the lower-case stem without an extension") {
    std::set<std::string> files;
    for (int id = 601; id <= 610; ++id) {
      CAPTURE(id);
      const std::string file = GetTowerFile(id);
      CHECK(file == std::string("fleet-") + c_names[id - 601]);
      files.insert(file);
    }
    CHECK(files.size() == 10);
  }

  TEST_CASE("Unknown ids and switched off icons have no file or drawing") {
    for (int id : { 0, -1, 600, 611 }) {
      CHECK(GetTowerFile(id).empty());
      CHECK(IsEmpty(GetTowerArt(id)));
    }
    for (int id = 601; id <= 610; ++id) {
      CHECK(GetTowerFile(id, false).empty());
      CHECK(IsEmpty(GetTowerArt(id, false)));
    }
  }

  TEST_CASE("Every mark has ink and leaves room for the line at the edges") {
    for (int id = 601; id <= 610; ++id) {
      CAPTURE(id);
      const LineArt art = GetTowerArt(id);
      CHECK_FALSE(IsEmpty(art));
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

  TEST_CASE("The ten drawings give different sequences of whole finite triangles") {
    AimShape drawings[10];
    for (int id = 601; id <= 610; ++id) {
      CAPTURE(id);
      AimShape& shape = drawings[id - 601];
      shape = DrawTower(id);
      CHECK_FALSE(shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints())
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
      for (int other = 601; other < id; ++other) {
        CAPTURE(other);
        CHECK_FALSE(SameDrawing(shape, drawings[other - 601]));
      }
    }
  }

  TEST_CASE("The plain tower has a wide flat head above the shaft") {
    const LineArt art = GetTowerArt(601);
    bool flatHead = false;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      for (size_t i = 1; i < p.size() + (stroke.bClosed ? 1 : 0); ++i) {
        const auto& a = p[i - 1];
        const auto& b = p[i % p.size()];
        if (a.second < 9.0f && a.second == doctest::Approx(b.second) &&
            std::min(a.first, b.first) <= 7.0f && std::max(a.first, b.first) >= 17.0f)
          flatHead = true;
      }
    }
    CHECK(flatHead);
  }

  TEST_CASE("The first plasma core is solid and the second is pierced") {
    CHECK(HasInkAtMiddle(DrawTower(608)));
    CHECK_FALSE(HasInkAtMiddle(DrawTower(609)));
  }

  TEST_CASE("The nova has a diagonal across the inside, apart from its outer rays") {
    const LineArt art = GetTowerArt(610);
    bool diagonal = false;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      for (size_t i = 1; i < p.size() + (stroke.bClosed ? 1 : 0); ++i) {
        const auto& a = p[i - 1];
        const auto& b = p[i % p.size()];
        const float dx = b.first - a.first;
        const float dy = b.second - a.second;
        if (dx * dy > 0.0f && std::fabs(dx) >= 3.0f && std::fabs(dy) >= 3.0f &&
            std::fabs((a.first + b.first) / 2.0f - 12.0f) <= 2.0f &&
            std::fabs((a.second + b.second) / 2.0f - 12.0f) <= 2.0f)
          diagonal = true;
      }
    }
    CHECK(diagonal);
  }
}
