#include "variantsicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const std::string names[] = {
    "dn_hifigadn", "dn_hifigenn", "dn_hifiglxy", "dn_hifigmus", "dn_hifignan", "dn_hifigomn", "dn_hifigvng",
    "dn_hifigwar", "dn_hiinthvn", "dn_hiintlxy", "dn_histladn", "dn_histllxm", "dn_histllxy", "dn_histlnan"
  };

  void CheckEmpty(int id, bool on) {
    CAPTURE(id);
    const LineArt art = GetVariantArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetVariantFile(id, on).empty());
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
    for (const auto& ring : art.rings) {
      if (std::fabs(ring.sweep) >= 360.0f && std::fabs(std::hypot(x - ring.x, y - ring.y) - ring.radius) <= reach)
        return true;
    }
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
  void CheckMark(const LineArt& art, const LineArt::Points& points) {
    for (const auto& p : points) {
      CAPTURE(p.first);
      CAPTURE(p.second);
      CHECK(HasLineNear(art, p.first, p.second, 1.2f));
    }
  }
}

TEST_SUITE("Variant ship icons") {
  TEST_CASE("The fourteen old names keep their ids regardless of case") {
    CHECK(c_bSharpVariantIcons);
    for (int id = 801; id <= 814; ++id) {
      CAPTURE(id);
      CHECK(GetVariantId(names[id - 801]) == id);
    }
    CHECK(GetVariantId("DN_HIFIGADN") == 801);
  }

  TEST_CASE("Only whole names match and the switch turns them all off") {
    for (const char* name : { "", "dn_hifigadn2", "dn_hifigadnbmp", "probe" })
      CHECK(GetVariantId(name) == 0);
    for (const auto& name : names)
      CHECK(GetVariantId(name, false) == 0);
  }

  TEST_CASE("Each file starts with fleet- and keeps the old stem") {
    std::set<std::string> files;
    for (int id = 801; id <= 814; ++id) {
      CAPTURE(id);
      const std::string file = GetVariantFile(id);
      CHECK(file == "fleet-" + names[id - 801]);
      files.insert(file);
    }
    CHECK(files.size() == 14);
  }

  TEST_CASE("Unknown and switched off icons have no drawing or file") {
    for (int id : { 0, -1, 800, 815 })
      CheckEmpty(id, true);
    for (int id = 801; id <= 814; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink inside the one unit margin") {
    for (int id = 801; id <= 814; ++id) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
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

  TEST_CASE("All fourteen drawings give different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[14];
    for (int i = 0; i < 14; ++i) {
      CAPTURE(i);
      const LineArt art = GetVariantArt(i + 801);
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

  TEST_CASE("The left marks are A, E, X, M, blank, O, V and W on the fighters") {
    for (int id : { 801, 811 }) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
      CheckMark(art, { { 2.0f, 7.0f }, { 2.0f, 2.0f }, { 4.0f, 2.0f }, { 6.0f, 2.0f }, { 6.0f, 7.0f }, { 4.0f, 5.0f } });
      CHECK_FALSE(HasLineNear(art, 4.0f, 7.0f, 0.7f));
    }

    const LineArt e = GetVariantArt(802);
    CheckMark(e, { { 6.0f, 2.0f }, { 2.0f, 2.0f }, { 2.0f, 5.0f }, { 4.0f, 5.0f }, { 2.0f, 8.0f }, { 6.0f, 8.0f } });
    CHECK_FALSE(HasLineNear(e, 6.0f, 5.0f, 0.7f));

    for (int id : { 803, 810, 812, 813 }) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
      CheckMark(art, { { 2.0f, 2.0f }, { 6.0f, 2.0f }, { 4.0f, 4.5f }, { 2.0f, 7.0f }, { 6.0f, 7.0f } });
      CHECK_FALSE(HasLineNear(art, 2.0f, 4.5f, 0.8f));
    }

    CheckMark(GetVariantArt(804), { { 1.0f, 5.5f }, { 1.0f, 2.0f }, { 2.5f, 2.0f }, { 4.0f, 4.0f }, { 7.0f, 2.0f }, { 7.0f, 5.5f } });
    CHECK_FALSE(HasLineNear(GetVariantArt(804), 4.0f, 6.0f, 0.8f));
    for (int id : { 805, 814 })
      CHECK_FALSE(HasLineNear(GetVariantArt(id), 4.0f, 4.0f, 3.8f));

    const LineArt o = GetVariantArt(806);
    CheckMark(o, { { 4.0f, 2.0f }, { 2.0f, 4.5f }, { 6.0f, 4.5f }, { 4.0f, 7.0f } });
    CHECK_FALSE(HasLineNear(o, 4.0f, 4.5f, 1.0f));

    const LineArt v = GetVariantArt(807);
    CheckMark(v, { { 2.0f, 2.0f }, { 4.0f, 7.0f }, { 6.0f, 2.0f } });
    CHECK_FALSE(HasLineNear(v, 4.0f, 2.0f, 0.9f));
    CHECK_FALSE(HasLineNear(v, 2.0f, 7.0f, 0.9f));
    CHECK_FALSE(HasLineNear(GetVariantArt(808), 4.0f, 2.0f, 0.8f));
    CheckMark(GetVariantArt(808), { { 1.0f, 2.0f }, { 1.5f, 5.5f }, { 2.5f, 5.5f }, { 4.0f, 4.0f }, { 6.5f, 5.5f }, { 7.0f, 2.0f } });
  }

  TEST_CASE("The right mark is N, M or blank") {
    for (int id : { 801, 802, 805, 806, 809, 811, 814 }) {
      CAPTURE(id);
      CheckMark(GetVariantArt(id), { { 17.0f, 5.5f }, { 17.0f, 2.0f }, { 19.5f, 3.8f }, { 21.5f, 5.5f }, { 21.5f, 2.0f } });
    }
    CheckMark(GetVariantArt(812), { { 16.0f, 7.0f }, { 16.0f, 2.0f }, { 19.0f, 5.0f }, { 22.0f, 2.0f }, { 22.0f, 7.0f } });
    for (int id : { 803, 804, 807, 808, 810, 813 }) {
      CAPTURE(id);
      CHECK_FALSE(HasLineNear(GetVariantArt(id), 20.0f, 4.0f, 3.5f));
    }
  }

  TEST_CASE("The fighters have broad low wings except for the high wings of the V") {
    for (int id = 801; id <= 808; ++id) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
      for (float x : { 2.5f, 21.5f }) {
        CHECK(HasLineNear(art, x, id == 807 ? 14.0f : 20.0f, 1.7f));
        CHECK_FALSE(HasLineNear(art, x, id == 807 ? 20.0f : 12.0f, 1.5f));
      }
    }
  }

  TEST_CASE("The interceptors have upright tips on both wings and the first has an H") {
    CheckMark(GetVariantArt(809), { { 2.0f, 2.0f }, { 2.0f, 7.0f }, { 4.0f, 4.0f }, { 6.0f, 2.0f }, { 6.0f, 7.0f } });
    for (int id : { 809, 810 }) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
      for (float x : { 2.5f, 21.5f })
        for (float y : { 12.5f, 15.5f, 18.5f })
          CHECK(HasLineNear(art, x, y, 1.3f));
    }
  }

  TEST_CASE("The stealth fighters have a narrow nose, open middle and short outer tips") {
    for (int id = 811; id <= 814; ++id) {
      CAPTURE(id);
      const LineArt art = GetVariantArt(id);
      CHECK(HasLineNear(art, 12.0f, 5.0f, 1.5f));
      CHECK(HasLineNear(art, 8.0f, 13.0f, 1.8f));
      CHECK(HasLineNear(art, 15.5f, 13.0f, 1.8f));
      CHECK_FALSE(HasLineNear(art, 11.5f, 13.0f, 1.0f));
      CHECK(HasLineNear(art, 4.0f, 15.5f, 1.5f));
      CHECK(HasLineNear(art, 19.0f, 15.5f, 1.5f));
    }
  }
}
