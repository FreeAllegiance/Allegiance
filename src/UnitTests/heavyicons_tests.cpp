// The old carrier, assault ship and capital ship marks, redrawn on the 24 grid.
#include "heavyicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const char* const names[] = {
    "dn_hicardrn", "dn_hicardrl", "dn_hicardre", "dn_hicaratk", "dn_hiass",
    "dn_hicrv", "dn_hifrg", "dn_hides", "dn_hidev", "dn_hicrs", "dn_hibtl", "dn_hibtc",
    "dn_hifrgatk", "dn_hidesatk", "dn_hidevatk", "dn_hiatk", "dn_hicrslt", "dn_hicrsatk", "dn_hicrsass"
  };

  void CheckEmpty(int id, bool on = c_bSharpHeavyIcons) {
    CAPTURE(id);
    CHECK(GetHeavyFile(id, on).empty());
    const LineArt art = GetHeavyArt(id, on);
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
}

TEST_SUITE("Heavy ship icons") {
  TEST_CASE("The old names give their ids regardless of case") {
    CHECK(c_bSharpHeavyIcons);
    for (int id = 301; id <= 319; ++id) {
      CAPTURE(id);
      CHECK(GetHeavyId(names[id - 301]) == id);
    }
    CHECK(GetHeavyId("DN_HICARDRN") == 301);
    CHECK(GetHeavyId("Dn_HiCrSaSs") == 319);
  }

  TEST_CASE("Only whole names count and the switch turns all of them off") {
    for (const char* name : { "", "dn_hicardrn2", "dn_hicardrnbmp", "probe" })
      CHECK(GetHeavyId(name) == 0);
    for (const char* name : names)
      CHECK(GetHeavyId(name, false) == 0);
  }

  TEST_CASE("Each ship has its own fleet file") {
    std::set<std::string> files;
    for (int id = 301; id <= 319; ++id) {
      CAPTURE(id);
      const std::string file = GetHeavyFile(id);
      CHECK(file == std::string("fleet-") + names[id - 301]);
      files.insert(file);
    }
    CHECK(files.size() == 19);
  }

  TEST_CASE("Unknown ids and the off switch give no file or drawing") {
    for (int id : { 0, -1, 300, 320 })
      CheckEmpty(id);
    for (int id = 301; id <= 319; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink and leaves a margin on all four sides") {
    for (int id = 301; id <= 319; ++id) {
      CAPTURE(id);
      const LineArt art = GetHeavyArt(id);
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
    for (int id = 301; id <= 319; ++id) {
      CAPTURE(id);
      const LineArt art = GetHeavyArt(id);
      AimShape& shape = shapes[id - 301];
      art.AddInsides(shape, 1.0f, color);
      art.AddLines(shape, 1.0f, 1.7f, color);
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints())
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
      if (!shape.GetPoints().empty()) {
        for (int other = 301; other < id; ++other) {
          CAPTURE(other);
          CHECK_FALSE(SameDrawing(shape, shapes[other - 301]));
        }
      }
    }
  }

  TEST_CASE("The carriers have four arms around an open center and an arrow at top right") {
    // On the old 16 grid the center is at pixel (8, 9), with tips six pixels away.
    for (int id = 301; id <= 304; ++id) {
      CAPTURE(id);
      const LineArt art = GetHeavyArt(id);
      CHECK_FALSE(HasLineNear(art, 12.5f, 14.0f, 1.0f));
      CHECK(HasLineNear(art, 4.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(art, 21.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(art, 12.5f, 5.5f, 2.0f));
      CHECK(HasLineNear(art, 12.5f, 22.5f, 2.0f));
      CHECK(HasLineNear(art, 21.0f, 3.0f, 2.0f));
      CHECK(HasLineNear(art, 2.5f, 4.5f, 2.0f) == (id != 301));
    }
  }

  TEST_CASE("The cruisers keep the open C and the attack and assault marks") {
    for (int id : { 310, 317, 318, 319 }) {
      CAPTURE(id);
      const LineArt art = GetHeavyArt(id);
      CHECK(HasLineNear(art, 2.5f, 5.0f, 1.5f));
      CHECK(HasLineNear(art, 5.0f, 2.5f, 1.5f));
      CHECK(HasLineNear(art, 5.0f, 8.0f, 1.5f));
      CHECK_FALSE(HasLineNear(art, 5.0f, 5.0f, 0.75f));
      CHECK(HasLineNear(art, 21.0f, 3.0f, 2.0f) == (id >= 318));
    }
  }

  TEST_CASE("The assault ship and assault cruiser have a plus below the arrow") {
    for (int id : { 305, 319 }) {
      CAPTURE(id);
      const LineArt art = GetHeavyArt(id);
      CHECK(HasLineNear(art, 21.0f, 3.0f, 2.0f));
      CHECK(HasLineNear(art, 21.5f, 8.0f, 1.0f));
      CHECK(HasLineNear(art, 21.5f, 11.0f, 1.0f));
      CHECK(HasLineNear(art, 20.0f, 9.5f, 1.0f));
      CHECK(HasLineNear(art, 23.0f, 9.5f, 1.0f));
    }
    CHECK_FALSE(HasLineNear(GetHeavyArt(318), 21.5f, 9.5f, 1.0f));
  }
}
