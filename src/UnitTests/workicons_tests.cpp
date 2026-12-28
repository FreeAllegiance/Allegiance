#include "workicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const std::string names[] = {
    "dn_himnr", "dn_himnrenh", "dn_himnradv", "dn_hicon", "dn_hiconenh", "dn_hiconadv",
    "dn_hicsm", "dn_hicsmenh", "dn_hicsmadv", "dn_hicsmtwr", "dn_hicsmmnl", "dn_himnrrip",
    "dn_himnradr", "dn_himnrads", "dn_himnrenr", "dn_himnrens", "dn_himnrsmr"
  };

  void CheckEmpty(int id, bool on) {
    const LineArt art = GetWorkArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetWorkFile(id, on).empty());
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

  // Check circles and strokes, including the closing edge of an outline.
  bool HasLineNear(const LineArt& art, float x, float y, float reach) {
    for (const auto& ring : art.rings) {
      const float distance = std::hypot(x - ring.x, y - ring.y);
      if (std::fabs(distance - ring.radius) <= reach || (ring.bFilled && distance < ring.radius))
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
}

TEST_SUITE("Miner and builder icons") {
  TEST_CASE("The seventeen old names keep their ids regardless of case") {
    for (int id = 201; id <= 217; ++id) {
      CAPTURE(id);
      CHECK(GetWorkId(names[id - 201]) == id);
    }
    CHECK(GetWorkId("DN_HIMNR") == 201);
  }

  TEST_CASE("Only whole names match and the switch turns them all off") {
    for (const char* name : { "", "dn_himnr2", "dn_himnrbmp", "probe" })
      CHECK(GetWorkId(name) == 0);
    for (const auto& name : names)
      CHECK(GetWorkId(name, false) == 0);
  }

  TEST_CASE("Each file starts with fleet- and keeps the old stem") {
    std::set<std::string> files;
    for (int id = 201; id <= 217; ++id) {
      CAPTURE(id);
      const std::string file = GetWorkFile(id);
      CHECK(file == "fleet-" + names[id - 201]);
      files.insert(file);
    }
    CHECK(files.size() == 17);
  }

  TEST_CASE("Unknown and switched off icons have no drawing or file") {
    for (int id : { 0, -1, 200, 218 })
      CheckEmpty(id, true);
    for (int id = 201; id <= 217; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink inside the one unit margin") {
    for (int id = 201; id <= 217; ++id) {
      CAPTURE(id);
      const LineArt art = GetWorkArt(id);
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

  TEST_CASE("All seventeen drawings give different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[17];
    for (int i = 0; i < 17; ++i) {
      CAPTURE(i);
      const LineArt art = GetWorkArt(i + 201);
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

  TEST_CASE("The shovel has an open grip, a straight shaft and a wide blade") {
    for (int id : { 201, 202, 203, 212, 213, 214, 215, 216, 217 }) {
      CAPTURE(id);
      const LineArt shovel = GetWorkArt(id);
      CHECK(HasLineNear(shovel, 12.0f, 2.0f, 1.5f));
      CHECK(HasLineNear(shovel, 9.5f, 4.0f, 1.5f));
      CHECK(HasLineNear(shovel, 14.5f, 4.0f, 1.5f));
      CHECK_FALSE(HasLineNear(shovel, 12.0f, 4.0f, 0.75f));
      CHECK(HasLineNear(shovel, 12.0f, 10.0f, 1.5f));
      CHECK(HasLineNear(shovel, 6.5f, 16.0f, 2.0f));
      CHECK(HasLineNear(shovel, 17.5f, 16.0f, 2.0f));
      CHECK(HasLineNear(shovel, 12.0f, 21.5f, 1.5f));
    }
  }

  TEST_CASE("The small builder has shorter prongs set closer together") {
    for (int id = 204; id <= 211; ++id) {
      CAPTURE(id);
      const LineArt fork = GetWorkArt(id);
      const bool small = id >= 207;
      for (float side : { -1.0f, 1.0f }) {
        const float x = 12.0f + side * (small ? 7.0f : 9.5f);
        CHECK(HasLineNear(fork, x, small ? 5.5f : 2.5f, 1.75f));
        CHECK(HasLineNear(fork, x, 12.0f, 1.75f));
        if (small)
          CHECK_FALSE(HasLineNear(fork, 12.0f + side * 10.0f, 2.0f, 1.5f));
      }
      CHECK(HasLineNear(fork, 12.0f, small ? 19.0f : 21.0f, 2.0f));
    }
  }

  TEST_CASE("The shovel upgrades put the letter on the left and the arrow on the right") {
    for (int id : { 201, 202, 203, 212, 213, 214, 215, 216, 217 }) {
      CAPTURE(id);
      const LineArt shovel = GetWorkArt(id);
      const bool letter = id == 202 || id == 203 || (id >= 213 && id <= 216);
      CHECK(HasLineNear(shovel, 3.5f, 4.5f, 2.0f) == letter);
      CHECK(HasLineNear(shovel, 20.5f, 3.5f, 1.5f) == (id >= 212));
      if (id >= 212) {
        // The arrowhead is at the top right for ripcord and bottom left for the reverse arrow.
        const bool reverse = id == 214 || id == 216 || id == 217;
        CHECK(HasLineNear(shovel, 18.5f, reverse ? 3.5f : 1.5f, 1.25f));
        CHECK(HasLineNear(shovel, 22.5f, reverse ? 5.5f : 3.5f, 1.25f));
      }
    }
  }
}
