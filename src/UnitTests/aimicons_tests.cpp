#include "aimicons.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>

namespace {
  const std::pair<float, float> corner[] = {
    { 1.0f, 1.0f }, { 6.0f, 1.0f }, { 2.0f, 6.0f }, { 1.0f, 6.0f }
  };
}

TEST_SUITE("Sharp aiming marks") {
  TEST_CASE("At scale 1 the ring has radius 17 and the ticks run from 12 to 21") {
    const AimIconRing ring = GetAimIconRing(1.0f);
    CHECK(ring.radius == doctest::Approx(17.0f));
    CHECK(ring.inner == doctest::Approx(12.0f));
    CHECK(ring.outer == doctest::Approx(21.0f));
    CHECK(ring.width == doctest::Approx(2.0f));
  }

  TEST_CASE("The ring and ticks scale together and the width stays at least 1.3") {
    const AimIconRing large = GetAimIconRing(2.0f);
    CHECK(large.radius == doctest::Approx(34.0f));
    CHECK(large.inner == doctest::Approx(24.0f));
    CHECK(large.outer == doctest::Approx(42.0f));
    CHECK(large.width == doctest::Approx(4.0f));
    const AimIconRing small = GetAimIconRing(0.5f);
    CHECK(small.radius == doctest::Approx(8.5f));
    CHECK(small.inner == doctest::Approx(6.0f));
    CHECK(small.outer == doctest::Approx(10.5f));
    CHECK(small.width == doctest::Approx(1.3f));
  }

  TEST_CASE("The upper right wing of the lead mark has four points in order") {
    const auto points = GetLeadCorner(1.0f);
    REQUIRE(points.size() == 4);
    for (size_t i = 0; i < points.size(); ++i) {
      CHECK(points[i].first == doctest::Approx(corner[i].first));
      CHECK(points[i].second == doctest::Approx(corner[i].second));
    }
  }

  TEST_CASE("At scale 2 the lead mark doubles and reaches 12 on both axes") {
    const auto points = GetLeadCorner(2.0f);
    REQUIRE(points.size() == 4);
    float maxX = 0.0f, maxY = 0.0f;
    for (size_t i = 0; i < points.size(); ++i) {
      CHECK(points[i].first == doctest::Approx(2.0f * corner[i].first));
      CHECK(points[i].second == doctest::Approx(2.0f * corner[i].second));
      maxX = std::max(maxX, std::fabs(points[i].first));
      maxY = std::max(maxY, std::fabs(points[i].second));
    }
    CHECK(maxX == doctest::Approx(12.0f));
    CHECK(maxY == doctest::Approx(12.0f));
  }

  TEST_CASE("Zero and negative scales give no ring or lead mark") {
    for (const float scale : { 0.0f, -1.0f }) {
      const AimIconRing ring = GetAimIconRing(scale);
      CHECK(ring.radius == doctest::Approx(0.0f));
      CHECK(ring.inner == doctest::Approx(0.0f));
      CHECK(ring.outer == doctest::Approx(0.0f));
      CHECK(ring.width == doctest::Approx(0.0f));
      CHECK(GetLeadCorner(scale).empty());
    }
  }

  TEST_CASE("Both styles use shapes by default and only Modern does with the switch off") {
    CHECK(UseAimIcons(false));
    CHECK(UseAimIcons(true));
    CHECK(UseAimIcons(false, true));
    CHECK(UseAimIcons(true, true));
    CHECK_FALSE(UseAimIcons(false, false));
    CHECK(UseAimIcons(true, false));
  }
}
