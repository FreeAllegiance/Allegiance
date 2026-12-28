#include "lighticons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const std::string names[] = {
    "dn_hisct", "dn_hisctadv", "dn_hiscthvy", "dn_hifig", "dn_hifigenh", "dn_hifigadv",
    "dn_hiintlt", "dn_hiint", "dn_hiinthvy", "dn_histllt", "dn_histl", "dn_histladv"
  };

  void CheckEmpty(int id, bool on) {
    const LineArt art = GetLightArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetLightFile(id, on).empty());
  }

  bool SameDrawing(const AimShape& a, const AimShape& b) {
    if (a.GetPoints().size() != b.GetPoints().size())
      return false;
    for (size_t i = 0; i < a.GetPoints().size(); ++i) {
      const ShapePoint& p = a.GetPoints()[i];
      const ShapePoint& q = b.GetPoints()[i];
      if (p.x != doctest::Approx(q.x) || p.y != doctest::Approx(q.y))
        return false;
    }
    return true;
  }

  // Distance to a stroke, including the closing edge of an outline.
  bool HasLineNear(const LineArt& art, float x, float y, float reach) {
    for (const auto& stroke : art.strokes) {
      const auto& points = stroke.points;
      for (size_t i = stroke.bClosed ? 0 : 1; i < points.size(); ++i) {
        const auto& a = points[i ? i - 1 : points.size() - 1];
        const auto& b = points[i];
        const float dx = b.first - a.first, dy = b.second - a.second;
        const float lengthSquared = dx * dx + dy * dy;
        float t = 0.0f;
        if (lengthSquared > 0.0f)
          t = std::min(1.0f, std::max(0.0f, ((x - a.first) * dx + (y - a.second) * dy) / lengthSquared));
        if (std::hypot(x - a.first - t * dx, y - a.second - t * dy) <= reach)
          return true;
      }
    }
    return false;
  }
}

TEST_SUITE("Light ship icons") {
  TEST_CASE("The twelve old names keep their ids regardless of case") {
    for (int id = 1; id <= 12; ++id) {
      CAPTURE(id);
      CHECK(GetLightId(names[id - 1]) == id);
    }
    CHECK(GetLightId("DN_HISCT") == 1);
  }

  TEST_CASE("Only whole names match and the switch turns them all off") {
    for (const char* name : { "", "dn_hisct2", "dn_hisctbmp", "probe" })
      CHECK(GetLightId(name) == 0);
    for (const auto& name : names)
      CHECK(GetLightId(name, false) == 0);
  }

  TEST_CASE("Each file starts with fleet- and keeps the old stem") {
    std::set<std::string> files;
    for (int id = 1; id <= 12; ++id) {
      const std::string file = GetLightFile(id);
      CHECK(file == "fleet-" + names[id - 1]);
      files.insert(file);
    }
    CHECK(files.size() == 12);
  }

  TEST_CASE("Unknown and switched off icons have no drawing or file") {
    for (int id : { 0, -1, 99, 13 })
      CheckEmpty(id, true);
    for (int id = 1; id <= 12; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink inside the one unit margin") {
    for (int id = 1; id <= 12; ++id) {
      CAPTURE(id);
      const LineArt art = GetLightArt(id);
      CHECK((!art.strokes.empty() || !art.rings.empty()));
      for (const auto& stroke : art.strokes) {
        CHECK(stroke.points.size() >= 2);
        for (const auto& p : stroke.points) {
          CHECK((p.first >= 1.0f && p.first <= 23.0f));
          CHECK((p.second >= 1.0f && p.second <= 23.0f));
        }
      }
      for (const auto& ring : art.rings) {
        CHECK(ring.radius > 0.0f);
        CHECK((ring.x - ring.radius >= 1.0f && ring.x + ring.radius <= 23.0f));
        CHECK((ring.y - ring.radius >= 1.0f && ring.y + ring.radius <= 23.0f));
      }
    }
  }

  TEST_CASE("All twelve drawings give different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[12];
    for (int i = 0; i < 12; ++i) {
      CAPTURE(i);
      const LineArt art = GetLightArt(i + 1);
      AimShape& shape = shapes[i];
      art.AddInsides(shape, 1.0f, color);
      art.AddLines(shape, 1.0f, 1.7f, color);
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& p : shape.GetPoints())
        CHECK((std::isfinite(p.x) && std::isfinite(p.y)));
      for (int j = 0; j < i; ++j) {
        CAPTURE(j);
        CHECK_FALSE(SameDrawing(shape, shapes[j]));
      }
    }
  }

  TEST_CASE("The scout has a dish with a small sign above it") {
    const LineArt scout = GetLightArt(1);
    CHECK(HasLineNear(scout, 4.0f, 12.0f, 2.5f));
    CHECK(HasLineNear(scout, 20.0f, 12.0f, 2.5f));
    CHECK(HasLineNear(scout, 12.0f, 21.0f, 2.5f));
    CHECK(HasLineNear(scout, 10.0f, 3.0f, 2.0f));
    CHECK(HasLineNear(scout, 14.0f, 3.0f, 2.0f));
  }

  TEST_CASE("The advanced stealth fighter has an open middle and an A on the left") {
    const LineArt fighter = GetLightArt(12);
    CHECK(HasLineNear(fighter, 8.0f, 13.0f, 2.0f));
    CHECK(HasLineNear(fighter, 15.0f, 13.0f, 2.0f));
    CHECK_FALSE(HasLineNear(fighter, 11.5f, 13.0f, 1.0f));
    CHECK(HasLineNear(fighter, 4.0f, 2.0f, 1.8f));
    CHECK(HasLineNear(fighter, 2.0f, 6.0f, 1.8f));
    CHECK(HasLineNear(fighter, 6.0f, 6.0f, 1.8f));
    CHECK(HasLineNear(fighter, 4.0f, 5.0f, 1.0f));
  }
}
