// Home, outposts and research stations on the old 16 grid, redrawn on 24.
#include "staricons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const char* const names[] = {
    "dn_hsgar", "dn_hsgaradv", "dn_hsout", "dn_hssup", "dn_hssupadv", "dn_hsexp", "dn_hsexpadv",
    "dn_hstac", "dn_hstacadv", "dn_hspal", "dn_hsres", "dn_hstrn", "dn_hsgarass", "dn_hssupass",
    "dn_hsexpass", "dn_hstacass"
  };

  void CheckEmpty(int id, bool on = c_bSharpStarIcons) {
    CAPTURE(id);
    CHECK(GetStarFile(id, on).empty());
    const LineArt art = GetStarArt(id, on);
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

  // Count crossings to the right of the middle of the star.
  bool HasFilledMiddle(const LineArt& art) {
    for (const auto& stroke : art.strokes) {
      if (!stroke.bFilled)
        continue;
      bool inside = false;
      const auto& points = stroke.points;
      for (size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        if ((a.second > 14.0f) != (b.second > 14.0f)) {
          const float t = (14.0f - a.second) / (b.second - a.second);
          if (a.first + t * (b.first - a.first) > 12.0f)
            inside = !inside;
        }
      }
      if (inside)
        return true;
    }
    for (const auto& ring : art.rings)
      if (ring.bFilled && std::hypot(ring.x - 12.0f, ring.y - 14.0f) <= ring.radius)
        return true;
    return false;
  }
}

TEST_SUITE("Station stars") {
  TEST_CASE("Each old name gives its station id regardless of case") {
    CHECK(c_bSharpStarIcons);
    for (int id = 401; id <= 416; ++id) {
      CAPTURE(id);
      CHECK(GetStarId(names[id - 401]) == id);
    }
    CHECK(GetStarId("DN_HSGAR") == 401);
    CHECK(GetStarId("Dn_HsTacAss") == 416);
  }

  TEST_CASE("Unknown names and names with the switch off give zero") {
    for (const char* name : { "", "dn_hsgar2", "dn_hsgarbmp", "probe" })
      CHECK(GetStarId(name) == 0);
    for (const char* name : names) {
      CAPTURE(name);
      CHECK(GetStarId(name, false) == 0);
    }
  }

  TEST_CASE("Every station has its own fleet file") {
    std::set<std::string> files;
    for (int id = 401; id <= 416; ++id) {
      CAPTURE(id);
      const std::string file = GetStarFile(id);
      CHECK(file == std::string("fleet-") + names[id - 401]);
      files.insert(file);
    }
    CHECK(files.size() == 16);
  }

  TEST_CASE("Unknown ids and stations with the switch off have no file or drawing") {
    for (int id : { 0, -1, 400, 417 })
      CheckEmpty(id);
    for (int id = 401; id <= 416; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink and leaves a margin on all four sides") {
    for (int id = 401; id <= 416; ++id) {
      CAPTURE(id);
      const LineArt art = GetStarArt(id);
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

  TEST_CASE("All 16 silhouettes draw different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[16];
    for (int id = 401; id <= 416; ++id) {
      CAPTURE(id);
      const LineArt art = GetStarArt(id);
      AimShape& shape = shapes[id - 401];
      art.AddInsides(shape, 1.0f, color);
      art.AddLines(shape, 1.0f, 1.7f, color);
      CHECK(!shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints())
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
      if (!shape.GetPoints().empty()) {
        for (int other = 401; other < id; ++other) {
          CAPTURE(other);
          CHECK_FALSE(SameDrawing(shape, shapes[other - 401]));
        }
      }
    }
  }

  TEST_CASE("The five tips stay in place when the hollow star fills in") {
    for (int id : { 401, 402, 404, 405, 406, 407, 408, 409, 410, 413, 414, 415, 416 }) {
      CAPTURE(id);
      const LineArt art = GetStarArt(id);
      CHECK(HasLineNear(art, 12.0f, 4.5f, 2.5f));
      CHECK(HasLineNear(art, 2.5f, 11.0f, 2.5f));
      CHECK(HasLineNear(art, 21.5f, 11.0f, 2.5f));
      CHECK(HasLineNear(art, 6.0f, 21.0f, 2.5f));
      CHECK(HasLineNear(art, 18.0f, 21.0f, 2.5f));
      const bool filled = id == 402 || id == 405 || id == 407 || id == 409 || id >= 413;
      CHECK(HasFilledMiddle(art) == filled);
      if (!filled)
        CHECK_FALSE(HasLineNear(art, 12.0f, 14.0f, 1.0f));
    }
  }

  TEST_CASE("The four-point stations have an open hub") {
    for (int id : { 411, 412 }) {
      CAPTURE(id);
      const LineArt art = GetStarArt(id);
      CHECK(HasLineNear(art, 12.0f, 5.5f, 2.5f));
      CHECK(HasLineNear(art, 3.0f, 13.5f, 2.5f));
      CHECK(HasLineNear(art, 21.0f, 13.5f, 2.5f));
      CHECK(HasLineNear(art, 12.0f, 21.0f, 2.5f));
      CHECK_FALSE(HasLineNear(art, 12.0f, 14.0f, 1.0f));
      CHECK_FALSE(HasFilledMiddle(art));
    }
  }

  TEST_CASE("The arrow is at upper right and the assault stars add a plus below it") {
    for (int id = 401; id <= 416; ++id) {
      CAPTURE(id);
      const LineArt art = GetStarArt(id);
      CHECK(HasLineNear(art, 21.5f, 2.0f, 2.0f) == (id >= 412));
      if (id >= 412)
        CHECK(HasLineNear(art, 18.5f, 5.0f, 2.0f));
      if (id >= 413) {
        CHECK(HasLineNear(art, 21.0f, 15.0f, 1.5f));
        CHECK(HasLineNear(art, 21.0f, 19.0f, 1.5f));
        CHECK(HasLineNear(art, 19.0f, 17.0f, 1.5f));
        CHECK(HasLineNear(art, 23.0f, 17.0f, 1.5f));
      }
    }
  }
}
