#include "skyclouds.h"
#include "doctest/doctest.h"

TEST_SUITE("Sky clouds") {
  TEST_CASE("Modern uses sharp clouds for globe1 through globe5") {
    for (int i = 1; i <= 5; ++i) {
      const std::string number = std::to_string(i);
      CAPTURE(number);
      CHECK(SharpCloudFile("globe" + number, true) == "environmentclouds/cloud" + number + ".png");
    }
  }

  TEST_CASE("Modern keeps the first cloud for globe6") {
    CHECK(SharpCloudFile("globe6", true) == "environmentfirst/cloud6.png");
  }

  TEST_CASE("Modern gives globe7 and globe8 their own clouds") {
    CHECK(SharpCloudFile("globe7", true) == "environmentclouds/cloud7.png");
    CHECK(SharpCloudFile("globe8", true) == "environmentclouds/cloud8.png");
  }

  TEST_CASE("Only exact globe names get a cloud") {
    for (const char* name : {"globe", "globe0", "globe9", "globe10", "Globe1", "globe01"}) {
      CAPTURE(name);
      CHECK(SharpCloudFile(name, true).empty());
    }
  }

  TEST_CASE("Classic keeps all eight old pictures") {
    for (int i = 1; i <= 8; ++i) {
      const std::string name = "globe" + std::to_string(i);
      CAPTURE(name);
      CHECK(SharpCloudFile(name, false).empty());
    }
  }

  TEST_CASE("With sharp clouds off only globe6 changes in Modern") {
    for (int i = 1; i <= 8; ++i) {
      const std::string name = "globe" + std::to_string(i);
      CAPTURE(name);
      const std::string expected = i == 6 ? "environmentfirst/cloud6.png" : "";
      CHECK(SharpCloudFile(name, true, false) == expected);
    }
  }
}
