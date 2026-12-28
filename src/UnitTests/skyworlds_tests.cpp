#include "skyworlds.h"
#include "doctest/doctest.h"

#include <initializer_list>

namespace {
  void CheckWorlds(std::initializer_list<const char*> numbers, int turn, const std::string& file) {
    for (const char* number : numbers) {
      const std::string name = std::string("nebplnt") + number + "bmp";
      CAPTURE(name);
      CHECK(SkyWorldFile(name, turn, true) == file);
    }
  }
}

TEST_SUITE("Sky worlds") {
  TEST_CASE("Both oceans share the first sea picture") {
    CheckWorlds({"01", "06"}, 3, "environmentfirst/sea3.png");
  }

  TEST_CASE("Five worlds have rings") {
    CheckWorlds({"16", "19", "30", "37", "57"}, 0, "environmentworlds/rings0.png");
  }

  TEST_CASE("Five worlds have bands") {
    CheckWorlds({"02", "25", "29", "31", "33"}, 7, "environmentworlds/bands7.png");
  }

  TEST_CASE("Volcanic worlds through 45 use ember") {
    CheckWorlds({"03", "04", "05", "07", "08", "09", "12", "24", "35", "36", "40", "45"},
                2, "environmentworlds/ember2.png");
  }

  TEST_CASE("Volcanic worlds from 51 through 63 skip 57") {
    CheckWorlds({"51", "52", "53", "54", "55", "56", "58", "59", "60", "61", "62", "63"},
                4, "environmentworlds/ember4.png");
  }

  TEST_CASE("Unlisted worlds and a single digit keep the old pictures") {
    CheckWorlds({"10", "11", "23", "41", "42", "43", "44", "00", "64", "1"}, 3, "");
  }

  TEST_CASE("Turns outside the eight pictures give no file") {
    CHECK(c_skyTurns == 8);
    CHECK(SkyWorldFile("nebplnt06bmp", -1, true).empty());
    CHECK(SkyWorldFile("nebplnt06bmp", c_skyTurns, true).empty());
  }

  TEST_CASE("Classic keeps the old pictures for all four families") {
    for (const char* name : {"nebplnt01bmp", "nebplnt06bmp", "nebplnt16bmp", "nebplnt02bmp", "nebplnt03bmp"}) {
      CAPTURE(name);
      CHECK(SkyWorldFile(name, 3, false).empty());
    }
  }

  TEST_CASE("Turning off sky worlds keeps only the first ocean") {
    CHECK(FirstWorld("nebplnt01bmp", 5, true) == "environmentfirst/sea5.png");
    CHECK(SkyWorldFile("nebplnt01bmp", 5, true, false) == FirstWorld("nebplnt01bmp", 5, true));
    CHECK(SkyWorldFile("nebplnt06bmp", 5, true, false).empty());
    CHECK(SkyWorldFile("nebplnt16bmp", 5, true, false).empty());
  }
}
