#include "skyrocks.h"
#include "skyfirst.h"
#include "doctest/doctest.h"

namespace {
  const char* const models[] = {
    "bgrnd03", "bgrnd05", "bgrnd55", "bgrnd56", "bgrnd51", "bgrnd52", "bgrnd53"
  };

  void CheckRock(const std::string& model, bool modern, const std::string& file) {
    CAPTURE(model);
    CHECK(ExtraRockFile(model, modern) == file);
    CHECK(SkyRockFile(model, modern) == file);
  }
}

TEST_SUITE("Sky rocks") {
  TEST_CASE("Both plain rocks use the first picture and only bgrnd05 is new") {
    CheckRock("bgrnd05", true, "environmentfirst/plain.png");
    CHECK(ExtraRockFile("bgrnd03", true).empty());
    CHECK(SkyRockFile("bgrnd03", true) == "environmentfirst/plain.png");
  }

  TEST_CASE("Both helium rocks use the helium picture") {
    CheckRock("bgrnd55", true, "environmentrocks/helium.png");
    CheckRock("bgrnd56", true, "environmentrocks/helium.png");
  }

  TEST_CASE("Uranium has its own picture") {
    CheckRock("bgrnd51", true, "environmentrocks/uranium.png");
  }

  TEST_CASE("Silicon and carbon have different pictures") {
    CheckRock("bgrnd52", true, "environmentrocks/silicon.png");
    CheckRock("bgrnd53", true, "environmentrocks/carbon.png");
  }

  TEST_CASE("Other names have no replacement") {
    for (const char* model : {"bgrnd54", "bgrnd50", "bgrnd03bmp", "heliumrock", ""})
      CheckRock(model, true, "");
  }

  TEST_CASE("Classic keeps the old pictures for all seven models") {
    for (const char* model : models)
      CheckRock(model, false, "");
  }

  TEST_CASE("Turning relief off keeps the first Modern plain rock") {
    for (const char* model : models) {
      CAPTURE(model);
      CHECK(ExtraRockFile(model, true, false).empty());
    }
    CHECK(FirstRock("bgrnd03", true) == "environmentfirst/plain.png");
  }
}
