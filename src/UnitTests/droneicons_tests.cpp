#include "droneicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const std::string names[] = {
    "ejectpod", "irpdrone", "dn_hiobs", "dn_hircn", "dn_hismrdrn", "dn_hismrdre", "dn_hismratk", "dericon"
  };

  void CheckEmpty(int id, bool on) {
    const LineArt art = GetDroneArt(id, on);
    CHECK(art.strokes.empty());
    CHECK(art.rings.empty());
    CHECK(GetDroneFile(id, on).empty());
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

  bool SolidAt(const LineArt& art, float x, float y) {
    for (const auto& ring : art.rings)
      if (ring.bFilled && std::hypot(x - ring.x, y - ring.y) < ring.radius)
        return true;
    for (const auto& stroke : art.strokes) {
      if (!stroke.bFilled)
        continue;
      // Count crossings to the right of the point.
      bool inside = false;
      const auto& points = stroke.points;
      for (size_t i = 0; i < points.size(); ++i) {
        const auto& a = points[i ? i - 1 : points.size() - 1];
        const auto& b = points[i];
        if ((a.second > y) != (b.second > y) &&
            x < a.first + (y - a.second) * (b.first - a.first) / (b.second - a.second))
          inside = !inside;
      }
      if (inside)
        return true;
    }
    return false;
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

TEST_SUITE("Pods, rescue probes, drones and wrecks") {
  TEST_CASE("The eight old names keep their ids regardless of case") {
    for (int id = 701; id <= 708; ++id) {
      CAPTURE(id);
      CHECK(GetDroneId(names[id - 701]) == id);
    }
    CHECK(GetDroneId("EJECTPOD") == 701);
  }

  TEST_CASE("Only whole names match and the switch turns them all off") {
    for (const char* name : { "", "ejectpod2", "ejectpodbmp", "probe" })
      CHECK(GetDroneId(name) == 0);
    for (const auto& name : names)
      CHECK(GetDroneId(name, false) == 0);
  }

  TEST_CASE("Each redrawn file starts with fleet- and keeps the old stem") {
    std::set<std::string> files;
    for (int id = 701; id <= 707; ++id) {
      CAPTURE(id);
      const std::string file = GetDroneFile(id);
      CHECK(file == "fleet-" + names[id - 701]);
      files.insert(file);
    }
    CHECK(files.size() == 7);
  }

  TEST_CASE("Unknown and switched off icons have no drawing or file") {
    for (int id : { 0, -1, 700, 709 })
      CheckEmpty(id, true);
    for (int id = 701; id <= 708; ++id)
      CheckEmpty(id, false);
  }

  TEST_CASE("Every drawing has ink inside the one unit margin") {
    for (int id = 701; id <= 707; ++id) {
      CAPTURE(id);
      const LineArt art = GetDroneArt(id);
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

  TEST_CASE("All seven drawings give different sets of whole finite triangles") {
    const ShapeColor color{ 1.0f, 1.0f, 1.0f, 1.0f };
    AimShape shapes[7];
    for (int i = 0; i < 7; ++i) {
      CAPTURE(i);
      const LineArt art = GetDroneArt(i + 701);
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

  TEST_CASE("The pod has a tall figure on the left and three bars of an E on the right") {
    const LineArt pod = GetDroneArt(701);
    for (float y : { 3.0f, 9.0f, 19.0f })
      CHECK(HasLineNear(pod, 5.0f, y, 2.0f));
    CHECK(HasLineNear(pod, 2.5f, 9.5f, 1.5f));
    CHECK(HasLineNear(pod, 10.5f, 16.5f, 2.0f));
    for (float y : { 9.0f, 14.0f, 19.0f }) {
      CHECK(HasLineNear(pod, 15.0f, y, 1.75f));
      CHECK(HasLineNear(pod, 18.0f, y, 1.75f));
    }
    CHECK_FALSE(HasLineNear(pod, 17.0f, 16.5f, 0.75f));
  }

  TEST_CASE("The rescue probe is a plain cross") {
    const LineArt cross = GetDroneArt(702);
    for (float p : { 2.0f, 7.0f, 17.0f, 22.0f }) {
      CHECK(HasLineNear(cross, p, 12.0f, 2.0f));
      CHECK(HasLineNear(cross, 12.0f, p, 2.0f));
    }
    CHECK_FALSE(HasLineNear(cross, 20.0f, 4.0f, 2.0f));
  }

  TEST_CASE("The camera has a raised top and a lens low in the body") {
    const LineArt camera = GetDroneArt(703);
    CHECK(HasLineNear(camera, 12.0f, 4.0f, 2.0f));
    CHECK(HasLineNear(camera, 3.0f, 16.0f, 2.0f));
    CHECK(HasLineNear(camera, 21.0f, 16.0f, 2.0f));
    CHECK(HasLineNear(camera, 9.5f, 16.5f, 1.5f));
    CHECK(HasLineNear(camera, 14.5f, 16.5f, 1.5f));
  }

  TEST_CASE("The R sits to the left of the tall curved dish") {
    const LineArt dish = GetDroneArt(704);
    CHECK(HasLineNear(dish, 2.5f, 3.0f, 1.5f));
    CHECK(HasLineNear(dish, 5.5f, 8.0f, 1.5f));
    CHECK(HasLineNear(dish, 10.0f, 2.0f, 2.0f));
    CHECK(HasLineNear(dish, 15.0f, 12.0f, 2.0f));
    CHECK(HasLineNear(dish, 10.0f, 22.0f, 2.0f));
  }

  TEST_CASE("The ripcord crosses have solid centers, four arms and a separate diagonal arrow") {
    for (int id = 705; id <= 707; ++id) {
      CAPTURE(id);
      const LineArt cross = GetDroneArt(id);
      CHECK(SolidAt(cross, 12.0f, 14.0f));
      CHECK(HasLineNear(cross, 5.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(cross, 20.0f, 14.0f, 2.0f));
      CHECK(HasLineNear(cross, 12.5f, 6.5f, 2.0f));
      CHECK(HasLineNear(cross, 12.5f, 22.0f, 2.0f));
      CHECK(HasLineNear(cross, 22.0f, 2.0f, 1.5f));
      CHECK(HasLineNear(cross, 18.5f, 5.5f, 1.5f));
      CHECK(HasLineNear(cross, 18.5f, 2.5f, 1.5f));
    }
  }

  TEST_CASE("The upper left is blank, an E or an A with two legs and a bar") {
    CHECK_FALSE(HasLineNear(GetDroneArt(705), 4.0f, 5.0f, 3.0f));
    const LineArt e = GetDroneArt(706);
    for (float y : { 2.5f, 5.0f, 8.0f })
      CHECK(HasLineNear(e, 4.5f, y, 1.5f));
    const LineArt a = GetDroneArt(707);
    CHECK(HasLineNear(a, 2.0f, 7.0f, 1.5f));
    CHECK(HasLineNear(a, 6.0f, 7.0f, 1.5f));
    CHECK(HasLineNear(a, 4.0f, 5.0f, 1.25f));
    CHECK(HasLineNear(a, 4.0f, 2.0f, 1.5f));
    CHECK_FALSE(HasLineNear(a, 4.0f, 7.5f, 0.75f));
  }

  TEST_CASE("The wreck keeps the Modern derelict picture without a redrawn icon") {
    CHECK(GetDroneId("DERICON", true) == 708);
    CHECK(GetDroneId("DERICON", false) == 0);
    CHECK(GetDroneFile(708) == "derelict");
    const LineArt wreck = GetDroneArt(708);
    CHECK(wreck.strokes.empty());
    CHECK(wreck.rings.empty());
  }
}
