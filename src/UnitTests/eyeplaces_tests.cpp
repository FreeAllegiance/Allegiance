// The amber eye in the ship picture and the cockpit (6 and 17).
#include "eyeplaces.h"
#include "doctest/doctest.h"

TEST_SUITE("Eye places")
{
  TEST_CASE("the lower right picture at 1024 by 768 keeps the full eye")
  {
    const FlightBox eye = GetPictureEyeBox(1024, 768, 717, 538, 307, 230);
    CHECK(eye.x == 874);
    CHECK(eye.y == 657);
    CHECK(eye.width == 19);
    CHECK(eye.height == 17);
  }

  TEST_CASE("the lower right picture at 1366 by 768 keeps the full eye")
  {
    const FlightBox eye = GetPictureEyeBox(1366, 768, 956, 538, 410, 230);
    CHECK(eye.x == 1165);
    CHECK(eye.y == 657);
    CHECK(eye.width == 26);
    CHECK(eye.height == 23);
  }

  TEST_CASE("the lower right picture at 1920 by 1080 leaves four pixels clear")
  {
    const FlightBox eye = GetPictureEyeBox(1920, 1080, 1344, 756, 576, 324);
    CHECK(eye.x == 1636);
    CHECK(eye.y == 922);
    CHECK(eye.width == 36);
    CHECK(eye.height == 32);
  }

  TEST_CASE("the lower right picture at 3840 by 2160 still leaves four pixels clear")
  {
    const FlightBox eye = GetPictureEyeBox(3840, 2160, 2688, 1512, 1152, 648);
    CHECK(eye.x == 3268);
    CHECK(eye.y == 1840);
    CHECK(eye.width == 72);
    CHECK(eye.height == 64);
  }

  TEST_CASE("half the screen width halves both offsets from the middle")
  {
    const FlightBox eye = GetPictureEyeBox(1920, 1080, 960, 720, 960, 360);
    CHECK(eye.x + eye.width / 2 == 1468);
    CHECK(eye.y + eye.height / 2 == 922);
    CHECK(eye.width == 36);
    CHECK(eye.height == 32);
  }

  TEST_CASE("the eye goes to the lower right corner when the gap will not fit")
  {
    const FlightBox eye = GetPictureEyeBox(1920, 1080, 100, 200, 60, 50);
    CHECK(eye.x == 124);
    CHECK(eye.y == 218);
    CHECK(eye.width == 36);
    CHECK(eye.height == 32);
  }

  TEST_CASE("a picture without width or height has no eye")
  {
    const FlightBox flat = GetPictureEyeBox(1920, 1080, 100, 200, 576, 0);
    CHECK(flat.x == 0);
    CHECK(flat.y == 0);
    CHECK(flat.width == 0);
    CHECK(flat.height == 0);
    const FlightBox thin = GetPictureEyeBox(1920, 1080, 100, 200, 0, 324);
    CHECK(thin.x == 0);
    CHECK(thin.y == 0);
    CHECK(thin.width == 0);
    CHECK(thin.height == 0);
  }

  TEST_CASE("switching off the eye leaves no picture box")
  {
    const FlightBox eye = GetPictureEyeBox(1920, 1080, 1344, 756, 576, 324, false);
    CHECK(eye.x == 0);
    CHECK(eye.y == 0);
    CHECK(eye.width == 0);
    CHECK(eye.height == 0);
  }

  TEST_CASE("either modern gauges or the status bar gives the eye a cockpit")
  {
    CHECK(EyeHasCockpit(true, false));
    CHECK(EyeHasCockpit(false, true));
    CHECK(EyeHasCockpit(true, true));
    CHECK_FALSE(EyeHasCockpit(false, false));
  }

  TEST_CASE("arranging in space shows the eye even when nobody sees you")
  {
    CHECK(ShowEyeHere(true, false, true));
    CHECK(ShowEyeHere(true, true, false));
    CHECK(ShowEyeHere(true, true, true));
    CHECK_FALSE(ShowEyeHere(true, false, false));
  }

  TEST_CASE("arranging cannot show the eye out of space or with the eye off")
  {
    CHECK_FALSE(ShowEyeHere(false, false, true));
    CHECK_FALSE(ShowEyeHere(false, true, true));
    CHECK_FALSE(ShowEyeHere(false, true, false));
    CHECK_FALSE(ShowEyeHere(true, false, true, false));
    CHECK_FALSE(ShowEyeHere(true, true, true, false));
    CHECK_FALSE(ShowEyeHere(true, true, false, false));
  }
}
