#include "skynight.h"
#include "doctest/doctest.h"

TEST_SUITE("Night skies") {
  TEST_CASE("Modern globe1 starts with teal and skips the next two sectors") {
    CHECK(NightSkyFile("globe1", 0, true) == "environmentnight/teal.png");
    CHECK(NightSkyFile("globe1", 1, true).empty());
    CHECK(NightSkyFile("globe1", 2, true).empty());
  }

  TEST_CASE("Globe1 gets red, blue and violet every third sector") {
    CHECK(NightSkyFile("globe1", 3, true) == "environmentnight/red.png");
    CHECK(NightSkyFile("globe1", 6, true) == "environmentnight/blue.png");
    CHECK(NightSkyFile("globe1", 9, true) == "environmentnight/violet.png");
  }

  TEST_CASE("Globe1 repeats after twelve sectors and keeps its colors on return") {
    CHECK(NightSkyFile("globe1", 0, true) == "environmentnight/teal.png");
    CHECK(NightSkyFile("globe1", 12, true) == "environmentnight/teal.png");
    CHECK(NightSkyFile("globe1", 9, true) == "environmentnight/violet.png");
    CHECK(NightSkyFile("globe1", 0, true) == "environmentnight/teal.png");
  }

  TEST_CASE("The globe number shifts the colors and wraps past twelve") {
    CHECK(NightSkyFile("globe2", 2, true) == "environmentnight/red.png");
    CHECK(NightSkyFile("globe6", 0, true).empty());
    CHECK(NightSkyFile("globe6", 1, true) == "environmentnight/blue.png");
    CHECK(NightSkyFile("globe8", 8, true) == "environmentnight/red.png");
  }

  TEST_CASE("Negative sectors and unknown names have no night sky") {
    CHECK(NightSkyFile("globe1", -1, true).empty());
    CHECK(NightSkyFile("globe2", -1, true).empty());
    CHECK(NightSkyFile("globe9", 0, true).empty());
    CHECK(NightSkyFile("globe10", 0, true).empty());
    CHECK(NightSkyFile("globe01", 0, true).empty());
    CHECK(NightSkyFile("", 0, true).empty());
    CHECK(NightSkyFile("skybox1", 0, true).empty());
  }

  TEST_CASE("Classic and disabled night skies leave the clouds alone") {
    CHECK(NightSkyFile("globe1", 0, false).empty());
    CHECK(NightSkyFile("globe1", 0, true, false).empty());
    CHECK(SharpCloudFile("globe1", true) == "environmentclouds/cloud1.png");
  }
}
