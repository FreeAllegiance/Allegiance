// Where the player puts the parts of the HUD: dragging, sizing, and what config.json keeps (job 10a). The rules are in src/Inc/hudplaces.h and the
// client calls them. The bar, the corner and the pin themselves are a script, which src/EngineTests runs.
#include "hudplaces.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("HUD places")
{
  struct Window { float x, y; };
  const Window c_windows[] = { { 1024, 768 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1440 }, { 3440, 1440 }, { 3840, 2160 } };

  TEST_CASE("a part never leaves the screen, wherever it is dragged")
  {
    for (const Window& window : c_windows) {
      for (float offset : { -5000.0f, -1.0f, 0.0f, 300.0f, 767.0f, 9000.0f }) {
        const float kept = KeepHudInside(offset, window.y, 200);
        CHECK(kept >= 0);
        CHECK(kept + 200 <= window.y);
      }
      // larger than the window: it starts at the edge
      CHECK(KeepHudInside(50, window.y, window.y + 10) == 0);
      CHECK(KeepHudInside(-50, window.y, window.y + 10) == 0);
    }
  }

  TEST_CASE("it is where it was left, to the pixel, after it was kept and read again")
  {
    for (const Window& window : c_windows) {
      for (int offset = 0; offset <= (int)window.x - 460; offset += 7) {
        HudPlace place;
        place.bMoved = true;
        place.x = GetHudShare((float)offset, window.x, 460);
        const HudPlace read = ReadHudPlaceText(GetHudPlaceText(place));
        CHECK(GetHudOffset(read.x, window.x, 460) == offset);
      }
    }
  }

  TEST_CASE("the part that was moved last lies on top, also after it was kept and read again")
  {
    const std::vector<std::string> parts = { "chat", "map", "cargo" };
    CHECK(GetHudOrderText(ReadHudOrder("", parts)) == "chat map cargo");
    CHECK(GetHudOrderText(ReadHudOrder("map chat", parts)) == "cargo map chat");
    CHECK(GetHudOrderText(ReadHudOrder("cargo map chat", parts)) == "cargo map chat");
    // whatever the file says, each part is there once and nothing else is
    CHECK(GetHudOrderText(ReadHudOrder("  map radar map\n chat map ", parts)) == "cargo chat map");
    CHECK(GetHudOrderText(ReadHudOrder("0 -1 ,,, MAP", parts)) == "chat map cargo");
  }

  TEST_CASE("a part in a corner stays in it when the window changes")
  {
    const float right = GetHudShare(1366 - 460, 1366, 460);
    const float bottom = GetHudShare(768 - 125, 768, 125);
    for (const Window& window : c_windows) {
      CHECK(GetHudOffset(right, window.x, 700) == window.x - 700);
      CHECK(GetHudOffset(bottom, window.y, 300) == window.y - 300);
      CHECK(GetHudOffset(GetHudShare(0, 1366, 460), window.x, 700) == 0);
    }
    // no free room at all
    CHECK(GetHudShare(10, 500, 500) == 0);
    CHECK(GetHudOffset(1, 500, 600) == 0);
  }

  TEST_CASE("the corner makes a part larger and smaller, within limits and the screen")
  {
    CHECK(GetHudSize(1, 200, 100, 0, 0, 1000, 1000) == doctest::Approx(1));
    CHECK(GetHudSize(1, 200, 100, 100, 0, 1000, 1000) == doctest::Approx(1.5));
    CHECK(GetHudSize(1, 200, 100, 0, 50, 1000, 1000) == doctest::Approx(1.5));
    CHECK(GetHudSize(1, 200, 100, -40, -20, 1000, 1000) == doctest::Approx(0.8));
    CHECK(GetHudSize(1, 200, 100, -190, -95, 1000, 1000) == doctest::Approx(c_hudSizeMin));
    CHECK(GetHudSize(1, 200, 100, 5000, 0, 5000, 5000) == doctest::Approx(c_hudSizeMax));
    CHECK(GetHudSize(1, 200, 100, 5000, 0, 260, 1000) == doctest::Approx(1.3)); // the edge of the screen
    CHECK(GetHudSize(1, 200, 100, 5000, 0, 1000, 130) == doctest::Approx(1.3));
    CHECK(GetHudSize(1.5f, 0, 0, 10, 10, 100, 100) == 1.5f);

    CHECK(GetHudWidth(1, 400, 100, 1000) == doctest::Approx(1.25));
    CHECK(GetHudWidth(1, 400, 900, 500) == doctest::Approx(1.25));
    CHECK(GetHudWidth(1, 400, -390, 1000) == doctest::Approx(c_hudSizeMin));
    CHECK(GetHudWidth(1, 400, 9000, 9000) == doctest::Approx(c_hudSizeMax));
  }

  TEST_CASE("the corner of the chat goes through 1 to 20 lines, and no further than the screen")
  {
    CHECK(GetHudLines(7, 125, 0, 17, 700) == 7);
    CHECK(GetHudLines(7, 125, 8, 17, 700) == 7);
    CHECK(GetHudLines(7, 125, 9, 17, 700) == 8);
    CHECK(GetHudLines(7, 125, 17 * 13, 17, 700) == 20);
    CHECK(GetHudLines(7, 125, 900, 17, 2000) == 20);
    CHECK(GetHudLines(7, 125, -17 * 6, 17, 700) == 1);
    CHECK(GetHudLines(7, 125, -900, 17, 700) == 1);
    CHECK(GetHudLines(7, 125, 900, 17, 125 + 17 * 2) == 9);
    CHECK(GetHudLines(7, 125, 900, 17, 100) == 7);  // it fits no more as it is, and doesn't jump
    CHECK(GetHudLines(7, 125, 40, 0, 700) == 7);
  }

  TEST_CASE("a part that is too large for a new window gets smaller until it fits")
  {
    CHECK(GetHudSizeThatFits(2.0f, 800, 300, 1024, 768) == 2.0f);
    CHECK(GetHudSizeThatFits(2.0f, 1024, 768, 1024, 768) == 2.0f);
    CHECK(GetHudSizeThatFits(2.0f, 1200, 300, 1024, 768) == doctest::Approx(1.69f));
    CHECK(GetHudSizeThatFits(2.0f, 800, 1536, 1024, 768) == doctest::Approx(0.99f));
    CHECK(GetHudSizeThatFits(1.0f, 9000, 300, 1024, 768) == c_hudSizeMin);
  }

  TEST_CASE("the sizes of the round bars and the aiming mark go in steps of 5 percent, and the slider stands where they are")
  {
    CHECK(GetHudPercent(0, c_hudBarsMin, c_hudBarsMax) == 70);
    CHECK(GetHudPercent(0.5f, c_hudBarsMin, c_hudBarsMax) == 100);
    CHECK(GetHudPercent(1, c_hudBarsMin, c_hudBarsMax) == 130);
    CHECK(GetHudPercent(0.51f, c_hudBarsMin, c_hudBarsMax) == 100);
    CHECK(GetHudPercent(-1, c_hudAimMin, c_hudAimMax) == 50);
    CHECK(GetHudPercent(9, c_hudAimMin, c_hudAimMax) == 200);
    for (int percent = c_hudAimMin; percent <= c_hudAimMax; percent += 5)
      CHECK(GetHudPercent(GetHudSlider(percent, c_hudAimMin, c_hudAimMax), c_hudAimMin, c_hudAimMax) == percent);
    CHECK(GetHudSlider(999, c_hudBarsMin, c_hudBarsMax) == 1);
  }

  TEST_CASE("what is kept comes back the same")
  {
    CHECK(GetHudPlaceText(HudPlace()) == "");
    CHECK(ReadHudPlaceText("") == HudPlace());

    HudPlace loose;     // unpinned and not moved yet
    loose.bPinned = false;
    CHECK(ReadHudPlaceText(GetHudPlaceText(loose)) == loose);

    HudPlace place;
    place.bMoved = true;
    place.x = 0.5f;
    place.y = 1.0f;
    place.size = 1.25f;
    CHECK(GetHudPlaceText(place) == "1 50000 100000 1250 1");
    CHECK(ReadHudPlaceText(GetHudPlaceText(place)) == place);
  }

  TEST_CASE("a text that someone changed by hand can't put a part off the screen")
  {
    for (const char* sz : { "x", "1", "1 2 3 4", "nan nan nan nan nan", "one 0 0 0 0" })
      CHECK(ReadHudPlaceText(sz) == HudPlace());

    const HudPlace place = ReadHudPlaceText("1 900000 -5 99999 0");
    CHECK(place.x == 1);
    CHECK(place.y == 0);
    CHECK(place.size == c_hudSizeMax);
    CHECK_FALSE(place.bPinned);
    CHECK(ReadHudPlaceText("1 0 0 0 1").size == c_hudSizeMin);
  }
}
