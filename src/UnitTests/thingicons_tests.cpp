// The old radar names, colors and drawings on the 24 by 24 square.
#include "thingicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace {
  const ShapeColor c_tint{ 0.25f, 0.75f, 0.125f, 0.5f };
  const struct {
    std::string name;
    ThingIcon icon;
  } c_things[] = {
    { "meteoricon", ThingIcon::Rock }, { "heliumrock", ThingIcon::Helium }, { "hotrock", ThingIcon::Uranium },
    { "copperrock", ThingIcon::Silicon }, { "carbonrock", ThingIcon::Carbon }, { "Aleph", ThingIcon::Aleph },
    { "probe", ThingIcon::Probe }, { "pickupprobe", ThingIcon::Pickup }, { "pulseprobe", ThingIcon::Pulse },
    { "minefield", ThingIcon::Mine }, { "Missle", ThingIcon::Missile }, { "icontech", ThingIcon::Tech },
    { "iconpu", ThingIcon::Power }, { "articon", ThingIcon::Artifact }, { "cashicon", ThingIcon::Cash },
    { "flag", ThingIcon::Flag }, { "buoyicon", ThingIcon::Point }
  };

  void CheckColor(ThingIcon icon, const ShapeColor& expected) {
    const ShapeColor color = GetThingColor(icon, c_tint);
    CHECK(color.red == doctest::Approx(expected.red));
    CHECK(color.green == doctest::Approx(expected.green));
    CHECK(color.blue == doctest::Approx(expected.blue));
    CHECK(color.alpha == doctest::Approx(expected.alpha));
  }

  void CheckInk(ThingIcon icon, int rgb) {
    CheckColor(icon, { (rgb >> 16) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, c_tint.alpha });
  }

  struct Bounds {
    float left = 24.0f, right = 0.0f, top = 24.0f, bottom = 0.0f;

    void Add(float x, float y) {
      left = std::min(left, x);
      right = std::max(right, x);
      top = std::min(top, y);
      bottom = std::max(bottom, y);
    }

    float Width() const { return right - left; }
    float Height() const { return bottom - top; }
  };

  Bounds GetBounds(const LineArt& art) {
    Bounds b;
    for (const auto& stroke : art.strokes)
      for (const auto& p : stroke.points)
        b.Add(p.first, p.second);
    for (const auto& ring : art.rings) {
      // An arc reaches its extremes at its ends or where it crosses an axis.
      const auto addAngle = [&](float degrees) {
        const float angle = degrees * 3.14159265f / 180.0f;
        b.Add(ring.x + ring.radius * std::cos(angle), ring.y - ring.radius * std::sin(angle));
      };
      const float end = ring.start + ring.sweep;
      addAngle(ring.start);
      addAngle(end);
      const float first = std::ceil(std::min(ring.start, end) / 90.0f);
      for (int i = 0; i < 4 && (first + i) * 90.0f <= std::max(ring.start, end); ++i)
        addAngle((first + i) * 90.0f);
    }
    return b;
  }

  bool IsCircle(const LineArt::Ring& ring) {
    return ring.radius > 0.0f && std::fabs(ring.sweep) == doctest::Approx(360.0f);
  }

  int Curves(const LineArt& art) {
    int count = 0;
    for (const auto& ring : art.rings)
      if (!IsCircle(ring) && ring.radius > 0.0f && std::fabs(ring.sweep) > 0.0f)
        ++count;
    for (const auto& stroke : art.strokes) {
      if (stroke.bClosed || stroke.points.size() < 3)
        continue;
      const auto a = stroke.points.front(), b = stroke.points.back();
      for (const auto& p : stroke.points) {
        if ((p.first - a.first) * (b.second - a.second) != doctest::Approx((p.second - a.second) * (b.first - a.first))) {
          ++count;
          break;
        }
      }
    }
    return count;
  }

  struct Bar {
    float at, from, to;
  };

  bool HasPlus(const LineArt& art) {
    std::vector<Bar> horizontal, vertical;
    for (const auto& stroke : art.strokes) {
      for (size_t i = 1; i < stroke.points.size(); ++i) {
        const auto a = stroke.points[i - 1], b = stroke.points[i];
        if (a.first == doctest::Approx(b.first))
          vertical.push_back({ a.first, std::min(a.second, b.second), std::max(a.second, b.second) });
        if (a.second == doctest::Approx(b.second))
          horizontal.push_back({ a.second, std::min(a.first, b.first), std::max(a.first, b.first) });
      }
    }
    for (const Bar& h : horizontal)
      for (const Bar& v : vertical)
        if (h.from < v.at && v.at < h.to && v.from < h.at && h.at < v.to)
          return true;
    return false;
  }

  bool HasSquareAndLobes(const LineArt& art) {
    const Bounds b = GetBounds(art);
    if (b.Width() <= 0.0f || b.Width() != doctest::Approx(b.Height()))
      return false;
    bool square = false;
    std::set<std::pair<float, float>> lobes;
    for (const auto& stroke : art.strokes) {
      const auto& p = stroke.points;
      if (p.size() < 3 || (!stroke.bClosed && p.front() != p.back()))
        continue;
      const std::set<std::pair<float, float>> corners(p.begin(), p.end());
      if (corners.size() == 4 && corners.count({ b.left, b.top }) && corners.count({ b.right, b.top }) &&
          corners.count({ b.left, b.bottom }) && corners.count({ b.right, b.bottom })) {
        square = true;
      } else {
        const Bounds lobe = GetBounds({ { stroke }, {} });
        lobes.insert({ (lobe.left + lobe.right) / 2.0f, (lobe.top + lobe.bottom) / 2.0f });
      }
    }
    for (const auto& ring : art.rings)
      if (IsCircle(ring))
        lobes.insert({ ring.x, ring.y });
    return square && lobes.size() == 4;
  }

  void CheckSource(ThingIcon icon) {
    for (bool modern : { false, true }) {
      const ThingSource old = modern ? ThingSource::Current : ThingSource::Original;
      CHECK(GetThingSource(modern, false, icon, false) == old);
      CHECK(GetThingSource(modern, true, icon, false) == old);
      CHECK(GetThingSource(modern, false, icon, true) == old);
      const ThingSource sharp = icon == ThingIcon::None ? ThingSource::Original : ThingSource::Drawing;
      CHECK(GetThingSource(modern, true, icon, true) == sharp);
      CHECK(GetThingSource(modern, true, icon) == sharp);
    }
  }
}

TEST_SUITE("Thing icons") {
  TEST_CASE("The old names select all 17 drawings") {
    for (const auto& thing : c_things) {
      CAPTURE(thing.name);
      CHECK(GetThingIcon(thing.name) == thing.icon);
    }
  }

  TEST_CASE("Rock colors tell which rock can be built on") {
    CheckInk(ThingIcon::Rock, 0xA49183);
    CheckInk(ThingIcon::Helium, 0xFFFFFF);
    CheckInk(ThingIcon::Uranium, 0xF6AE7B);
    CheckInk(ThingIcon::Silicon, 0x62AA7B);
    CheckInk(ThingIcon::Carbon, 0xB4A5CD);
  }

  TEST_CASE("The Aleph spiral has at least two curved arms") {
    CHECK(Curves(GetThingArt(ThingIcon::Aleph)) >= 2);
  }

  TEST_CASE("All three probes have a dish, Pickup adds a plus and Pulse adds a ring") {
    const LineArt probe = GetThingArt(ThingIcon::Probe);
    const LineArt pickup = GetThingArt(ThingIcon::Pickup);
    const LineArt pulse = GetThingArt(ThingIcon::Pulse);
    CHECK(Curves(probe) >= 1);
    CHECK(Curves(pickup) >= 1);
    CHECK(Curves(pulse) >= 1);
    CHECK_FALSE(HasPlus(probe));
    CHECK(HasPlus(pickup));
    CHECK(std::count_if(pulse.rings.begin(), pulse.rings.end(), IsCircle) >
          std::count_if(probe.rings.begin(), probe.rings.end(), IsCircle));
  }

  TEST_CASE("A square encloses the four lobes of the minefield") {
    CHECK(HasSquareAndLobes(GetThingArt(ThingIcon::Mine)));
  }

  TEST_CASE("The missile flies horizontally") {
    const Bounds b = GetBounds(GetThingArt(ThingIcon::Missile));
    CHECK(b.Height() > 0.0f);
    CHECK(b.Width() > 1.3f * b.Height());
  }

  TEST_CASE("The T, bolt and star have different paths") {
    std::set<std::vector<LineArt::Points>> drawings;
    for (ThingIcon icon : { ThingIcon::Tech, ThingIcon::Power, ThingIcon::Artifact }) {
      std::vector<LineArt::Points> paths;
      for (const auto& stroke : GetThingArt(icon).strokes)
        paths.push_back(stroke.points);
      CHECK_FALSE(paths.empty());
      drawings.insert(paths);
    }
    CHECK(drawings.size() == 3);
  }

  TEST_CASE("Cash and Point have their old colors and Flag and Probe keep the tint") {
    CheckInk(ThingIcon::Cash, 0x20A1FF);
    CheckInk(ThingIcon::Point, 0x29C600);
    CheckColor(ThingIcon::Flag, c_tint);
    CheckColor(ThingIcon::Probe, c_tint);
  }

  TEST_CASE("The flag has its pole on the right") {
    const LineArt flag = GetThingArt(ThingIcon::Flag);
    const Bounds b = GetBounds(flag);
    bool pole = false;
    for (const auto& stroke : flag.strokes) {
      const auto& p = stroke.points;
      for (size_t i = 1; i < p.size() + (stroke.bClosed ? 1 : 0); ++i) {
        const auto a = p[i - 1], end = p[i % p.size()];
        if (a.first == doctest::Approx(b.right) && end.first == doctest::Approx(b.right) &&
            std::fabs(end.second - a.second) >= b.Height() / 2.0f)
          pole = true;
      }
    }
    CHECK(b.Width() > 0.0f);
    CHECK(pole);
  }

  TEST_CASE("All 17 drawings stay inside the margin and draw whole finite triangles") {
    for (const auto& thing : c_things) {
      CAPTURE(thing.name);
      const LineArt art = GetThingArt(thing.icon);
      const Bounds b = GetBounds(art);
      CHECK((b.left >= doctest::Approx(2.0f) && b.right <= doctest::Approx(22.0f)));
      CHECK((b.top >= doctest::Approx(2.0f) && b.bottom <= doctest::Approx(22.0f)));
      AimShape shape;
      art.AddLines(shape, 1.0f, 1.7f, c_tint);
      CHECK_FALSE(shape.GetPoints().empty());
      CHECK(shape.GetPoints().size() % 3 == 0);
      for (const ShapePoint& point : shape.GetPoints())
        CHECK((std::isfinite(point.x) && std::isfinite(point.y)));
    }
    const LineArt none = GetThingArt(ThingIcon::None);
    CHECK(none.strokes.empty());
    CHECK(none.rings.empty());
  }

  TEST_CASE("Names match in either case, in full and only with the switch on") {
    CHECK(c_bSharpThingIcons);
    CHECK(GetThingIcon("PULSEPROBE") == ThingIcon::Pulse);
    CHECK(GetThingIcon("PuLsEpRoBe") == ThingIcon::Pulse);
    for (const char* name : { "probe2", "dericon", "", "probe.bmp", "probebmp", "xprobe" })
      CHECK(GetThingIcon(name) == ThingIcon::None);
    for (const auto& thing : c_things) {
      CAPTURE(thing.name);
      CHECK(GetThingIcon(thing.name, false) == ThingIcon::None);
    }
  }

  TEST_CASE("Classic and Modern use drawings only for known things in the enabled group") {
    CheckSource(ThingIcon::None);
    for (const auto& thing : c_things) {
      CAPTURE(thing.name);
      CheckSource(thing.icon);
    }
  }
}
