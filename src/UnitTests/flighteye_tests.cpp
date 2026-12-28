// The amber eye in the cockpit (17).
#include "flighteye.h"
#include "doctest/doctest.h"

TEST_SUITE("Flight eye")
{
  TEST_CASE("the eye starts on")
  {
    CHECK(c_bFlightEye);
  }

  TEST_CASE("the eye sits beside the center at 1920 by 1080")
  {
    const FlightBox eye = GetEyeBox(1920, 1080);
    CHECK(eye.x == 998);
    CHECK(eye.y == 568);
    CHECK(eye.width == 36);
    CHECK(eye.height == 32);
    CHECK(eye.x + eye.width / 2 == 1016);
    CHECK(eye.y + eye.height / 2 == 584);
  }

  TEST_CASE("the eye follows the center at 2560 by 1080")
  {
    const FlightBox eye = GetEyeBox(2560, 1080);
    CHECK(eye.x == 1318);
    CHECK(eye.y == 568);
    CHECK(eye.width == 36);
    CHECK(eye.height == 32);
  }

  TEST_CASE("the eye and its gaps halve at 960 by 540")
  {
    const FlightBox eye = GetEyeBox(960, 540);
    CHECK(eye.x == 499);
    CHECK(eye.y == 284);
    CHECK(eye.width == 18);
    CHECK(eye.height == 16);
  }

  TEST_CASE("a narrow screen uses its width and rounds halves up")
  {
    const FlightBox eye = GetEyeBox(1200, 900);
    CHECK(eye.x == 624);
    CHECK(eye.y == 468);
    CHECK(eye.width == 23);
    CHECK(eye.height == 20);
  }

  TEST_CASE("the eye disappears the next frame when nobody sees you")
  {
    CHECK(ShowFlightEye(true, true));
    CHECK_FALSE(ShowFlightEye(true, false));
  }

  TEST_CASE("the eye stays hidden out of space even when seen")
  {
    CHECK_FALSE(ShowFlightEye(false, true));
  }

  TEST_CASE("only Seen loses its words in the look window")
  {
    CHECK_FALSE(KeepLookWords(1));
    CHECK(KeepLookWords(0));
    CHECK(KeepLookWords(2));
  }

  TEST_CASE("switching off the eye leaves the Seen words and no box")
  {
    CHECK_FALSE(ShowFlightEye(true, true, false));
    const FlightBox eye = GetEyeBox(1920, 1080, false);
    CHECK(eye.x == 0);
    CHECK(eye.y == 0);
    CHECK(eye.width == 0);
    CHECK(eye.height == 0);
    CHECK(KeepLookWords(1, false));
  }
}
