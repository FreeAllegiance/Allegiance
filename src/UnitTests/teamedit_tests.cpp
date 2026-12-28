#include "teamedit.h"
#include "doctest/doctest.h"
#include <limits>

TEST_SUITE("Custom team colors")
{
  const TeamPaint starting = {{
    VividColor(0), VividColor(2), VividColor(1), VividColor(3), VividColor(4), VividColor(5)
  }};

  TEST_CASE("the starting colors fit and the custom set comes after the ready set")
  {
    CHECK(StartTeamPaint() == starting);
    CHECK(PaintFits(StartTeamPaint()));
    CHECK(NextPaintSet(0) == 1);
    CHECK(NextPaintSet(1) == 2);
    CHECK(NextPaintSet(2) == 0);
    CHECK(NextPaintSet(0, false) == NextTeamSet(0));
    CHECK(NextPaintSet(1, false) == NextTeamSet(1));
  }

  TEST_CASE("round fractions and clamp each channel before mixing")
  {
    CHECK(PaintByte(-1.0f) == 0);
    CHECK(PaintByte(2.0f) == 255);
    CHECK(PaintByte(0.5f) == 128);
    CHECK(PaintByte(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(MixPaint(256, -1, 128) == 0xff0080);
  }

  TEST_CASE("only the custom set uses the new color in slot 1")
  {
    TeamPaint expected = starting;
    expected[1] = 0x123456;
    const TeamPaint paint = PickPaint(starting, 1, 0x123456);
    CHECK(paint == expected);
    CHECK(EditedColor(paint, 2, 0, 2) == 0x123456);
    CHECK(EditedColor(paint, 0, 0, 2) == ReadyTeamColor(0, 0, 2));
    CHECK(EditedColor(paint, 1, 0, 2) == ReadyTeamColor(1, 0, 2));
  }

  TEST_CASE("picking yellow for orange swaps them just once")
  {
    TeamPaint expected = starting;
    expected[0] = VividColor(2);
    expected[1] = VividColor(0);
    const TeamPaint paint = PickPaint(starting, 1, VividColor(0));
    CHECK(paint == expected);
    CHECK(PickPaint(paint, 1, VividColor(0)) == expected);
  }

  TEST_CASE("bad slots and colors leave the paint alone")
  {
    CHECK(PickPaint(starting, -1, 0x123456) == starting);
    CHECK(PickPaint(starting, 6, 0x123456) == starting);
    CHECK(PickPaint(starting, 1, -1) == starting);
    CHECK(PickPaint(starting, 1, 0x1000000) == starting);
    CHECK(PickPaint(starting, 1, 0) == starting);
  }

  TEST_CASE("colors must be distinct and in range even in the last slot")
  {
    TeamPaint paint = starting;
    paint[5] = paint[4];
    CHECK_FALSE(PaintFits(paint));
    paint[5] = -1;
    CHECK_FALSE(PaintFits(paint));
    paint[5] = 0;
    CHECK_FALSE(PaintFits(paint));
    paint[5] = 0x1000000;
    CHECK_FALSE(PaintFits(paint));
    paint[5] = 1;
    CHECK(PaintFits(paint));
    paint[5] = 0xffffff;
    CHECK(PaintFits(paint));
  }

  TEST_CASE("a shade of red cannot be picked alongside red")
  {
    TeamPaint paint = starting;
    paint[0] = 0xff0000;
    CHECK(PaintFits(paint));
    for (int shade : { 0xbf0000, 0xd90000 })
    {
      CHECK(PickPaint(paint, 1, shade) == paint);
      TeamPaint clash = paint;
      clash[1] = shade;
      CHECK_FALSE(PaintFits(clash));
    }
  }

  TEST_CASE("compare every pair with the two shades chosen independently")
  {
    for (int i = 0; i < 5; ++i)
      for (int j = i + 1; j < 6; ++j)
        for (int a : { 255, 217, 191 })
          for (int b : { 255, 217, 191 })
          {
            TeamPaint paint = starting;
            paint[i] = a << 16;
            paint[j] = b << 16;
            CHECK_FALSE(PaintFits(paint));
          }
  }

  TEST_CASE("all three channels must differ by less than 0.01 to clash")
  {
    TeamPaint paint = starting;
    paint[0] = 0xff0000;
    paint[1] = 0xff0200;
    CHECK_FALSE(PaintFits(paint));
    paint[1] = 0xff0800;
    CHECK(PaintFits(paint));
    paint[1] = 0xff0003;
    CHECK_FALSE(PaintFits(paint)); // At 75% the blue difference drops below 0.01.
    paint[1] = 0xff0004;
    CHECK(PaintFits(paint));
    paint[0] = 0xff0300;
    paint[1] = 0xd90000;
    CHECK(PaintFits(paint)); // At 85% the green difference is exactly 0.01.
  }

  TEST_CASE("one corrupt slot restores the whole starting set")
  {
    TeamPaint paint = starting;
    paint[0] = 0x123456;
    paint[4] = 0;
    for (int side = 0; side < 6; ++side)
      CHECK(EditedColor(paint, 2, side, 2) == ReadyTeamColor(1, side, 2));
  }

  TEST_CASE("slot zero is ours even on side 5")
  {
    TeamPaint paint = starting;
    paint[0] = 0x123456;
    CHECK(EditedColor(paint, 2, 5, 5) == 0x123456);
    CHECK(EditedColor(paint, 2, 5, 5, false) == -1);
    CHECK(EditedColor(paint, 2, 6, 5) == -1);
  }
}
