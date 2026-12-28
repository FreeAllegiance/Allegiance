#include "skyfirst.h"
#include "doctest/doctest.h"

#include <limits>

namespace {
  const SkyVector front = {0, 0, 1};
}

TEST_SUITE("First sky pictures") {
  TEST_CASE("All three switches must be on") {
    CHECK(UseSkyPictures(true, true));
    CHECK_FALSE(UseSkyPictures(false, true, true));
    CHECK_FALSE(UseSkyPictures(true, false, true));
    CHECK_FALSE(UseSkyPictures(true, true, false));
  }

  TEST_CASE("The four sides follow the sector light with Y reversed") {
    CHECK(SkyTurn(front, {1, 0, 0}) == 0);
    CHECK(SkyTurn(front, {0, -1, 0}) == 2);
    CHECK(SkyTurn(front, {-1, 0, 0}) == 4);
    CHECK(SkyTurn(front, {0, 1, 0}) == 6);
  }

  TEST_CASE("Diagonal turns round back to zero near the right edge") {
    CHECK(SkyTurn(front, {1, -1, 0}) == 1);
    CHECK(SkyTurn(front, {-1, -1, 0}) == 3);
    CHECK(SkyTurn(front, {-1, 1, 0}) == 5);
    CHECK(SkyTurn(front, {1, 1, 0}) == 7);
    CHECK(SkyTurn(front, {1, 0.1f, 0}) == 0);
  }

  TEST_CASE("The turn follows the poster") {
    const SkyVector side = {1, 0, 0};
    CHECK(SkyTurn(side, {0, 0, -1}) == 0);
    CHECK(SkyTurn(side, {0, 0, 1}) == 4);
    CHECK(SkyTurn({0, 3, 4}, {1, -7, 1}) == 2);
  }

  TEST_CASE("Zero vectors, poles and light along the poster give turn three") {
    const SkyVector zero = {0, 0, 0};
    CHECK(SkyTurn(zero, front) == 3);
    CHECK(SkyTurn(front, zero) == 3);
    CHECK(SkyTurn({0, 1, 0}, front) == 3);
    CHECK(SkyTurn({0, -1, 0}, front) == 3);
    CHECK(SkyTurn(front, front) == 3);
  }

  TEST_CASE("Short vectors and nonfinite inputs give turn three") {
    const float tiny = 0.000001f;
    const float inf = std::numeric_limits<float>::infinity();
    const float nanValue = std::numeric_limits<float>::quiet_NaN();
    CHECK(SkyTurn({0, 0, tiny}, {1, 0, 0}) == 3);
    CHECK(SkyTurn({0, 1, tiny}, {1, 0, 0}) == 3);
    CHECK(SkyTurn(front, {tiny, 0, 1}) == 3);
    CHECK(SkyTurn({inf, 0, 1}, front) == 3);
    CHECK(SkyTurn(front, {1, nanValue, 0}) == 3);
  }

  TEST_CASE("Only the first world gets a sea picture for a valid turn") {
    CHECK(FirstWorld("nebplnt01bmp", 7, true) == "environmentfirst/sea7.png");
    CHECK(FirstWorld("nebplnt01bmp", -1, true).empty());
    CHECK(FirstWorld("nebplnt01bmp", 8, true).empty());
    CHECK(FirstWorld("nebplnt06bmp", 7, true).empty());
    CHECK(FirstWorld("", 7, true).empty());
  }

  TEST_CASE("Only globe6 gets the blue cloud") {
    CHECK(FirstCloud("globe6", true) == "environmentfirst/cloud6.png");
    CHECK(FirstCloud("globe60", true).empty());
    CHECK(FirstCloud("globe5", true).empty());
  }

  TEST_CASE("Both rock lookups give the plain tile for bgrnd03") {
    CHECK(FirstRock("bgrnd03", true) == "environmentfirst/plain.png");
    CHECK(FirstRock("bgrnd05", true).empty());
    CHECK(FirstRock("bgrnd03bmp", true).empty());
    CHECK(SkyRockFile("bgrnd03", true) == "environmentfirst/plain.png");
  }

  TEST_CASE("Classic keeps all three pictures") {
    CHECK(FirstWorld("nebplnt01bmp", 7, false).empty());
    CHECK(FirstCloud("globe6", false).empty());
    CHECK(FirstRock("bgrnd03", false).empty());
    CHECK(SkyRockFile("bgrnd03", false).empty());
  }

  TEST_CASE("Names must be lower case") {
    CHECK(FirstWorld("Nebplnt01bmp", 7, true).empty());
    CHECK(FirstCloud("Globe6", true).empty());
    CHECK(FirstRock("Bgrnd03", true).empty());
    CHECK(SkyRockFile("Bgrnd03", true).empty());
  }
}
