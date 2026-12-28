#include "strikeicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const std::string names[] = {
    "dn_hibmb", "dn_hibmbhvy", "dn_hibmbstl", "dn_hibmbstg", "dn_hibmbtrp", "dn_hibmbfig",
    "dn_higns", "dn_hitrn", "dn_hitrnhvy", "dn_hifrt", "dn_hipat", "dn_hitrnhva",
    "dn_hisctads", "dn_hiscthvs", "dn_hisctlxy", "dn_hisctsmr"
  };

  void CheckEmpty(int id, bool on) {
    const LineArt art = GetStrikeArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetStrikeFile(id, on).empty());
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

TEST_SUITE("Strike ship icons") {
  TEST_CASE("The sixteen old names keep their ids regardless of case") {
    for (int id = 101; id <= 116; ++id) {
      CAPTURE(id);
      CHECK(GetStrikeId(names[id - 101]) == id);
    }
    CHECK(GetStrikeId("DN_HIBMB") == 101);
  }

  TEST_CASE("Only whole names match and the switch turns them all off") {
    for (const char* name : { "", "dn_hibmb2", "dn_hibmbbmp", "probe" })
      CHECK(GetStrikeId(name) == 0);
    for (const auto& name : names)
      CHECK(GetStrikeId(name, false) == 0);
  }

  TEST_CASE("Each file starts with fleet- and keeps the old stem") {
    std::set<std::string> files;
    for (int id = 101; id <= 116; ++id) {
      CAPTURE(id);
      const std::string file = GetStrikeFile(id);
      CHECK(file == "fleet-" + names[id - 101]);
      files.insert(file);
    }
    CHECK(files.size() == 16);
  }

  TEST_CASE("Unknown and switched off icons have no drawing or file") {
    for (int id : { 0, -1, 100, 117 })
      CheckEmpty(id, true);
    for (int id = 101; id <= 116; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink inside the one unit margin") {
    for (int id = 101; id <= 116; ++id) {
      CAPTURE(id);
      const LineArt art = GetStrikeArt(id);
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

  TEST_CASE("All sixteen drawings give different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[16];
    for (int i = 0; i < 16; ++i) {
      CAPTURE(i);
      const LineArt art = GetStrikeArt(i + 101);
      AimShape& shape = shapes[i];
      for (const auto& stroke : art.strokes)
        REQUIRE(stroke.points.size() >= 2);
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

  TEST_CASE("The bomber crossbar reaches past both sides of the body") {
    for (int id : { 101, 102 }) {
      CAPTURE(id);
      const LineArt bomber = GetStrikeArt(id);
      for (float x : { 5.5f, 18.5f }) {
        CHECK(HasLineNear(bomber, x, 10.0f, 1.5f));
        CHECK_FALSE(HasLineNear(bomber, x, 14.0f, 1.0f));
      }
    }
  }

  TEST_CASE("The transports have a rail and rungs on each side") {
    for (int id : { 108, 109, 112 }) {
      CAPTURE(id);
      const LineArt transport = GetStrikeArt(id);
      for (float x : { 4.0f, 20.0f }) {
        CHECK(HasLineNear(transport, x, 11.0f, 1.5f));
        CHECK(HasLineNear(transport, x, 18.0f, 1.5f));
      }
      for (float x : { 6.5f, 17.5f }) {
        CHECK(HasLineNear(transport, x, 12.5f, 1.5f));
        CHECK(HasLineNear(transport, x, 18.0f, 1.5f));
      }
    }
  }

  TEST_CASE("The scouts keep the open dish and the extra signs in the upper corners") {
    for (int id = 113; id <= 116; ++id) {
      CAPTURE(id);
      const LineArt scout = GetStrikeArt(id);
      CHECK(HasLineNear(scout, 4.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(scout, 20.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(scout, 12.0f, 21.0f, 2.0f));
      CHECK_FALSE(HasLineNear(scout, 12.0f, 15.0f, 1.5f));
      CHECK(HasLineNear(scout, 4.0f, 4.0f, 2.5f) == (id != 116));
      CHECK(HasLineNear(scout, 20.5f, 3.5f, 2.5f) == (id != 115));
    }
  }
}
