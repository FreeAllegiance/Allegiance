#include "livesnap.h"
#include "doctest/doctest.h"

TEST_SUITE("Live ship window")
{
  static void CheckLiveBox(FlightBox box, FlightBox expected)
  {
    CHECK(box.x == expected.x);
    CHECK(box.y == expected.y);
    CHECK(box.width == expected.width);
    CHECK(box.height == expected.height);
  }

  TEST_CASE("the first corner leaves a margin and keeps the size")
  {
    CheckLiveBox(SnapLiveBox({ 0, 0, 420, 260 }, 1920, 1080, true), { 14, 14, 420, 260 });
  }

  TEST_CASE("the other three corners leave the same margin")
  {
    CheckLiveBox(SnapLiveBox({ 1500, 0, 420, 260 }, 1920, 1080, true), { 1486, 14, 420, 260 });
    CheckLiveBox(SnapLiveBox({ 0, 820, 420, 260 }, 1920, 1080, true), { 14, 806, 420, 260 });
    CheckLiveBox(SnapLiveBox({ 1500, 820, 420, 260 }, 1920, 1080, true), { 1486, 806, 420, 260 });
  }

  TEST_CASE("32 pixels from the margin on both axes is close enough, 33 is too far")
  {
    CheckLiveBox(SnapLiveBox({ 46, 46, 420, 260 }, 1920, 1080, true), { 14, 14, 420, 260 });
    const FlightBox outside = { 47, 46, 420, 260 };
    CheckLiveBox(SnapLiveBox(outside, 1920, 1080, true), outside);
  }

  TEST_CASE("near just one edge the window stays where it was left")
  {
    const FlightBox left = { 15, 300, 420, 260 };
    const FlightBox bottom = { 700, 810, 420, 260 };
    CheckLiveBox(SnapLiveBox(left, 1920, 1080, true), left);
    CheckLiveBox(SnapLiveBox(bottom, 1920, 1080, true), bottom);
  }

  TEST_CASE("at half the screen size the margin is half as large")
  {
    CheckLiveBox(SnapLiveBox({ 730, 400, 210, 130 }, 960, 540, true), { 743, 403, 210, 130 });
  }

  TEST_CASE("a larger ship window keeps the same margin")
  {
    CheckLiveBox(SnapLiveBox({ 1290, 690, 630, 390 }, 1920, 1080, true), { 1276, 676, 630, 390 });
  }

  TEST_CASE("the box stays put with snapping off, without a move or without room")
  {
    const FlightBox box = { 0, 0, 420, 260 };
    CheckLiveBox(SnapLiveBox(box, 1920, 1080, true, false), box);
    CheckLiveBox(SnapLiveBox(box, 1920, 1080, false, true), box);
    CheckLiveBox(SnapLiveBox(box, 0, 1080, true), box);
    CheckLiveBox(SnapLiveBox(box, 420, 1080, true), box);
    CheckLiveBox(SnapLiveBox(box, 1920, 260, true), box);
  }
}
