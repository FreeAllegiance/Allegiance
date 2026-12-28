// The name of what the pointer is over, even when there is no order to give.
#include "pointname.h"
#include "doctest/doctest.h"

TEST_SUITE("Names at the pointer")
{
  TEST_CASE("nothing is picked in empty space or over a hidden object")
  {
    CHECK(PointNameIndex({}, 0, 0, 0) == -1);
    CHECK(PointNameIndex({ { 0, 0, 10, false } }, 0, 0, 0) == -1);
    CHECK(PointNameIndex({ { 0, 0, 10, false }, { 3, 4, 10, true } }, 0, 0, 0) == 1);
  }

  TEST_CASE("the square includes its corners and ends at the radius")
  {
    const std::vector<PointCandidate> items = { { 10, 10, 4, true } };
    CHECK(PointNameIndex(items, 14, 14, 0) == 0);
    CHECK(PointNameIndex(items, 14.1f, 10, 0) == -1);
  }

  TEST_CASE("the minimum gives a small symbol a larger square")
  {
    const std::vector<PointCandidate> items = { { 10, 10, 1, true } };
    CHECK(PointNameIndex(items, 18, 10, 8) == 0);
    CHECK(PointNameIndex(items, 19, 10, 8) == -1);
  }

  TEST_CASE("the nearest center wins and the later one wins a tie")
  {
    std::vector<PointCandidate> items = { { 3, 4, 10, true }, { 0, 4, 10, true }, { 4, 0, 10, true } };
    CHECK(PointNameIndex(items, 0, 0, 0) == 2);
    items.push_back({ 3, 3, 10, true });
    CHECK(PointNameIndex(items, 0, 0, 0) == 2);
  }

  TEST_CASE("the material follows the name and never appears alone")
  {
    CHECK(PointNameText("C2385", "carbon") == "C2385, carbon");
    CHECK(PointNameText("Miner8", "") == "Miner8");
    CHECK(PointNameText("", "carbon").empty());
  }

  // Window pixels from the top left.

  TEST_CASE("the name is centered under the pointer")
  {
    float left = -1, top = -1;
    REQUIRE(PointNamePlace(100, 60, 80, 20, 200, 120, {}, 2, left, top));
    CHECK(left == 60);
    CHECK(top == 68);
  }

  TEST_CASE("a panel below the pointer puts the name above it")
  {
    float left = -1, top = -1;
    REQUIRE(PointNamePlace(100, 60, 80, 20, 200, 120, { { 0, 66, 200, 120 } }, 2, left, top));
    CHECK(left == 60);
    CHECK(top == 32);
  }

  TEST_CASE("the name stays inside the left and right edges")
  {
    float left = -1, top = -1;
    CHECK(PointNamePlace(1, 60, 80, 20, 200, 120, {}, 2, left, top));
    CHECK(left == 0);
    CHECK(PointNamePlace(199, 60, 80, 20, 200, 120, {}, 2, left, top));
    CHECK(left == 120);
  }

  TEST_CASE("the name goes above the pointer near the bottom")
  {
    float left = -1, top = -1;
    REQUIRE(PointNamePlace(100, 115, 80, 20, 200, 120, {}, 2, left, top));
    CHECK(top == 87);
  }

  TEST_CASE("there is no place in a covered window or for a name wider than the window")
  {
    float left = -1, top = -1;
    CHECK_FALSE(PointNamePlace(100, 60, 80, 20, 200, 120, { { 0, 0, 200, 120 } }, 2, left, top));
    CHECK_FALSE(PointNamePlace(100, 60, 201, 20, 200, 120, {}, 2, left, top));
  }

  TEST_CASE("the ring has a radius of 24 pixels at design size")
  {
    CHECK(c_pointRing == 24.0f);
  }

  TEST_CASE("the name fades in at its place and fades out there when a panel covers the window")
  {
    float left = -1, top = -1;
    const float seconds = c_secondsNameFade / 2;
    bool wanted = PointNamePlace(100, 60, 80, 20, 200, 120, {}, 2, left, top);
    NameMotion name = StepName({}, left, top, 20, c_secondsNameFade, wanted);
    CHECK(name.alpha == 1.0f);
    wanted = PointNamePlace(100, 60, 80, 20, 200, 120, { { 0, 0, 200, 120 } }, 2, left, top);
    name = StepName(name, left, top, 20, seconds, wanted);
    CHECK(name.alpha == NameAlpha(1.0f, false, seconds));
    CHECK(name.x == 60);
    CHECK(name.y == 68);
  }

  TEST_CASE("the mouse outside the picture never shows names")
  {
    CHECK_FALSE(PointerNames(false, false, false));
    CHECK_FALSE(PointerNames(false, false, true));
    CHECK_FALSE(PointerNames(false, true, false));
    CHECK_FALSE(PointerNames(false, true, true));
  }

  TEST_CASE("inside the picture only flying requires a visible pointer for names")
  {
    CHECK(PointerNames(true, false, false));
    CHECK(PointerNames(true, false, true));
    CHECK_FALSE(PointerNames(true, true, false));
    CHECK(PointerNames(true, true, true));
  }
}
