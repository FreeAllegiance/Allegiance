#include "doorcolors.h"
#include "doctest/doctest.h"
#include <limits>

TEST_SUITE("Door colors and radar letters")
{
  TEST_CASE("The accessible set comes after the paint set")
  {
    CHECK(NextAccessibleSet(0) == 1);
    CHECK(NextAccessibleSet(1) == 2);
    CHECK(NextAccessibleSet(2) == 3);
    CHECK(NextAccessibleSet(3) == 0);
    CHECK(NextAccessibleSet(99) == 0);
    for (int set : { 0, 1, 2, 3, 99 })
      CHECK(NextAccessibleSet(set, false) == NextPaintSet(set));
    CHECK(NextAccessibleSet(2, false) == 0);
  }

  TEST_CASE("Our team is yellow and the first other team is blue")
  {
    const int colors[] = { 0, 1, 2, 4, 6, 3 };
    for (int side = 0; side < 6; ++side)
      CHECK(AccessibleColor(side, 2) == VividColor(colors[TeamSlot(side, 2)]));
    CHECK(AccessibleColor(2, 2) == 0xe8c62f);
    CHECK(AccessibleColor(0, 2) == 0x4aa3ff);
    CHECK(AccessibleColor(6, 2) == -1);
    CHECK(AccessibleColor(2, 6) == -1);
    CHECK(AccessibleColor(2, 2, false) == -1);
  }

  TEST_CASE("Only the accessible set gives valid teams radar letters")
  {
    const char* letters[] = { "B", "C", "A", "D", "E", "F" };
    for (int side = 0; side < 6; ++side)
      CHECK(RadarLetter(3, side, 2) == letters[side]);
    for (int set : { 0, 1, 2, 99 })
      CHECK(RadarLetter(set, 0, 2).empty());
    CHECK(RadarLetter(3, 0, 2, false).empty());
    for (int id : { -1, 6 }) {
      CHECK(RadarLetter(3, id, 2).empty());
      CHECK(RadarLetter(3, 0, id).empty());
    }
  }

  static void CheckDoors(int mode, int ownOut, int ownIn, int outColor, int inColor)
  {
    CAPTURE(mode);
    CAPTURE(ownOut);
    CAPTURE(ownIn);
    const DoorInk out = DoorWords(mode, true, ownOut, ownIn);
    CHECK(out.word == "OUT");
    CHECK(out.arrow == 1);
    CHECK(out.rgb == outColor);
    const DoorInk in = DoorWords(mode, false, ownOut, ownIn);
    CHECK(in.word == "IN");
    CHECK(in.arrow == -1);
    CHECK(in.rgb == inColor);
  }

  TEST_CASE("Mode 1 marks OUT in orange and IN in blue")
  {
    CheckDoors(1, 0x123456, 0xabcdef, 0xff8a2b, 0x4aa3ff);
  }

  TEST_CASE("Modes 2 and 3 keep the words and arrows in red and green or white")
  {
    CheckDoors(2, 0x123456, 0xabcdef, 0xff5a78, 0x3fd6a8);
    CheckDoors(3, 0x123456, 0xabcdef, 0xf2f2f2, 0xf2f2f2);
  }

  TEST_CASE("Mode 4 uses both chosen colors or falls back to orange and blue together")
  {
    CheckDoors(4, 0x123456, 0xabcdef, 0x123456, 0xabcdef);
    CheckDoors(4, 1, 0xffffff, 1, 0xffffff);
    CheckDoors(4, 0x123456, 0x123456, 0xff8a2b, 0x4aa3ff);
    for (int bad : { -1, 0, 0x1000000 }) {
      CheckDoors(4, bad, 0xabcdef, 0xff8a2b, 0x4aa3ff);
      CheckDoors(4, 0x123456, bad, 0xff8a2b, 0x4aa3ff);
    }
  }

  TEST_CASE("Off, unknown and disabled modes leave both doors unmarked")
  {
    for (bool out : { true, false }) {
      for (int mode : { 0, 5, -1, 1, 2, 3, 4 }) {
        const bool enabled = mode < 1 || mode > 4;
        const DoorInk ink = DoorWords(mode, out, 0x123456, 0xabcdef, enabled);
        CHECK(ink.rgb == -1);
        CHECK(ink.word.empty());
        CHECK(ink.arrow == 0);
      }
    }
  }

  TEST_CASE("The whole plate must fit at every edge and the station must be large enough")
  {
    for (float x : { -876.f, 876.f }) {
      for (float y : { -513.f, 513.f }) {
        CHECK(ShowDoorPlate(x, y, 1920, 1080, 1, 168, 1, true));
        CHECK_FALSE(ShowDoorPlate(x < 0 ? x - 1 : x + 1, y, 1920, 1080, 1, 168, 1, true));
        CHECK_FALSE(ShowDoorPlate(x, y < 0 ? y - 1 : y + 1, 1920, 1080, 1, 168, 1, true));
        CHECK_FALSE(ShowDoorPlate(x, y, 1920, 1080, 1, 167, 1, true));
      }
    }
  }

  TEST_CASE("At half scale the plate fits only when projected and facing us")
  {
    CHECK(ShowDoorPlate(438, 256.5f, 960, 540, 0.5f, 84, 1, true));
    CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, 0.5f, 84, 1, false));
    for (float bad : { 0.f, -1.f }) {
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, 0.5f, 84, bad, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, bad, 84, 1, true));
    }
  }

  TEST_CASE("A nonfinite value hides the plate")
  {
    const float infinity = std::numeric_limits<float>::infinity();
    for (float bad : { infinity, -infinity, std::numeric_limits<float>::quiet_NaN() }) {
      CHECK_FALSE(ShowDoorPlate(bad, 0, 960, 540, 0.5f, 84, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, bad, 960, 540, 0.5f, 84, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, bad, 540, 0.5f, 84, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, bad, 0.5f, 84, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, bad, 84, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, 0.5f, bad, 1, true));
      CHECK_FALSE(ShowDoorPlate(0, 0, 960, 540, 0.5f, 84, bad, true));
    }
  }
}
