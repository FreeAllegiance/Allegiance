#include "sectoricons.h"
#include "doctest/doctest.h"

#include <cmath>

namespace {
  const ShapeColor white{ 1.0f, 1.0f, 1.0f, 1.0f };
  const int darkRed = 0x8B0810, red = 0xFF0000, orange = 0xFF7D00, yellow = 0xFFFF00;

  struct Star {
    int id, outer, inner;
  };

  const Star stars[] = {
    { 7, darkRed, red }, { 8, red, orange }, { 9, red, red }, { 10, orange, yellow }
  };

  bool Matches(const ShapeColor* color, int rgb) {
    if (!color)
      return false;
    if (rgb == red)
      return color->red > 0.9f && color->green < 0.15f && color->blue < 0.15f;
    return std::fabs(color->red - (rgb >> 16) / 255.0f) <= 0.1f &&
           std::fabs(color->green - ((rgb >> 8) & 255) / 255.0f) <= 0.1f &&
           std::fabs(color->blue - (rgb & 255) / 255.0f) <= 0.1f;
  }

  float Side(const ShapePoint& a, const ShapePoint& b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
  }

  // Read back to front so the last triangle wins, including on shared edges.
  const ShapeColor* ColorAt(const AimShape& shape, float x, float y) {
    const auto& points = shape.GetPoints();
    const float epsilon = 0.00001f;
    for (size_t i = points.size(); i >= 3; i -= 3) {
      const auto& a = points[i - 3];
      const auto& b = points[i - 2];
      const auto& c = points[i - 1];
      if (std::fabs(Side(a, b, c.x, c.y)) <= epsilon)
        continue;
      const float ab = Side(a, b, x, y), bc = Side(b, c, x, y), ca = Side(c, a, x, y);
      if ((ab >= -epsilon && bc >= -epsilon && ca >= -epsilon) ||
          (ab <= epsilon && bc <= epsilon && ca <= epsilon))
        return &a.color;
    }
    return nullptr;
  }

  struct Ray {
    const AimShape& shape;
    float x, y;

    Ray(const AimShape& mark, float unit, int direction) : shape(mark) {
      const float angle = direction * 3.14159265f / 8.0f;
      x = unit * std::sin(angle);
      y = unit * std::cos(angle);
    }

    const ShapeColor* At(float radius) const {
      return ColorAt(shape, x * radius, y * radius);
    }

    // Search from outside the grid so a gap cannot end the search early.
    float Edge() const {
      for (int step = 120; step > 40; --step)
        if (At(step / 10.0f))
          return step / 10.0f;
      return 0.0f;
    }
  };
}

TEST_SUITE("Sector picks") {
  TEST_CASE("Danger stars leave the middle open") {
    for (const auto& star : stars)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(star.id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(star.id, unit, white);
        CHECK(ColorAt(shape, 0.0f, 0.0f) == nullptr);
      }
  }

  TEST_CASE("The outer color shows just inside all eight tips") {
    for (const auto& star : stars)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(star.id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(star.id, unit, white);
        for (int direction = 0; direction < 16; direction += 2) {
          CAPTURE(direction);
          const Ray ray(shape, unit, direction);
          const float edge = ray.Edge();
          CHECK(edge > 4.1f);
          CHECK(Matches(ray.At(edge - 0.1f), star.outer));
        }
      }
  }

  TEST_CASE("Halfway from the ring to each axis tip shows a star color") {
    for (const auto& star : stars)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(star.id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(star.id, unit, white);
        for (int direction = 0; direction < 16; direction += 4) {
          CAPTURE(direction);
          const Ray ray(shape, unit, direction);
          const ShapeColor* color = ray.At((4.0f + ray.Edge()) / 2.0f);
          CHECK((Matches(color, star.inner) || Matches(color, star.outer)));
        }
      }
  }

  TEST_CASE("The inner color starts just outside the ring") {
    for (const auto& star : stars)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(star.id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(star.id, unit, white);
        for (int direction = 0; direction < 16; direction += 2) {
          CAPTURE(direction);
          CHECK(Matches(Ray(shape, unit, direction).At(4.1f), star.inner));
        }
      }
  }

  TEST_CASE("Mark nine has a yellow ring") {
    for (float unit : { 1.0f, 3.0f }) {
      CAPTURE(unit);
      const AimShape shape = GetSectorShape(9, unit, white);
      for (int direction = 0; direction < 16; ++direction) {
        CAPTURE(direction);
        CHECK(Matches(Ray(shape, unit, direction).At(3.5f), yellow));
      }
    }
  }

  TEST_CASE("No gap from the ring to the star edge in sixteen directions") {
    for (const auto& star : stars)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(star.id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(star.id, unit, white);
        for (int direction = 0; direction < 16; ++direction) {
          CAPTURE(direction);
          const Ray ray(shape, unit, direction);
          const float edge = ray.Edge();
          CHECK(edge > 4.0f);
          for (int step = 40; step / 10.0f <= edge; ++step) {
            CAPTURE(step);
            CHECK(ray.At(step / 10.0f) != nullptr);
          }
        }
      }
  }

  TEST_CASE("Ripcord middles are dark red when steady and red when lit") {
    for (int id = 11; id <= 14; ++id)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(id);
        CAPTURE(unit);
        const AimShape shape = GetSectorShape(id, unit, white);
        const float y = id % 2 ? -6.0f : -7.0f;
        CHECK(Matches(ColorAt(shape, 0.0f, y * unit), id <= 12 ? darkRed : red));
      }
  }

  TEST_CASE("Half brightness halves every danger and ripcord color") {
    const ShapeColor half{ 0.5f, 0.5f, 0.5f, 1.0f };
    for (int id = 7; id <= 14; ++id)
      for (float unit : { 1.0f, 3.0f }) {
        CAPTURE(id);
        CAPTURE(unit);
        const AimShape full = GetSectorShape(id, unit, white);
        const AimShape dim = GetSectorShape(id, unit, half);
        REQUIRE_FALSE(full.GetPoints().empty());
        REQUIRE(dim.GetPoints().size() == full.GetPoints().size());
        for (size_t i = 0; i < full.GetPoints().size(); ++i) {
          CAPTURE(i);
          const auto& a = full.GetPoints()[i].color;
          const auto& b = dim.GetPoints()[i].color;
          CHECK(b.red == doctest::Approx(a.red * 0.5f));
          CHECK(b.green == doctest::Approx(a.green * 0.5f));
          CHECK(b.blue == doctest::Approx(a.blue * 0.5f));
        }
      }
  }
}
