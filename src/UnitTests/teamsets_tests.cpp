#include "teamsets.h"
#include "doctest/doctest.h"

TEST_SUITE("Team colors")
{
  TEST_CASE("Our side comes first and the other sides stay in order")
  {
    const int ours2[] = { 1, 2, 0, 3, 4, 5 };
    const int ours5[] = { 1, 2, 3, 4, 5, 0 };
    for (int side = 0; side < 6; ++side)
    {
      CAPTURE(side);
      CHECK(TeamSlot(side, 2) == ours2[side]);
      CHECK(TeamSlot(side, 5) == ours5[side]);
    }
  }

  TEST_CASE("Both sides must be in range")
  {
    CHECK(TeamSlot(-1, 2) == -1);
    CHECK(TeamSlot(6, 2) == -1);
    CHECK(TeamSlot(2, -1) == -1);
    CHECK(TeamSlot(2, 6) == -1);
  }

  TEST_CASE("Vivid has seven colors")
  {
    CHECK(VividColor(-1) == -1);
    CHECK(VividColor(0) == 0xe8c62f);
    CHECK(VividColor(1) == 0x4aa3ff);
    CHECK(VividColor(2) == 0xff8a2b);
    CHECK(VividColor(3) == 0x3fd6a8);
    CHECK(VividColor(4) == 0xd77bff);
    CHECK(VividColor(5) == 0xff5a78);
    CHECK(VividColor(6) == 0xf2f2f2);
    CHECK(VividColor(7) == -1);
  }

  TEST_CASE("Vivid starts with yellow, orange and blue in slot order")
  {
    CHECK(ReadyTeamColor(1, 2, 2) == 0xe8c62f);
    CHECK(ReadyTeamColor(1, 0, 2) == 0xff8a2b);
    CHECK(ReadyTeamColor(1, 1, 2) == 0x4aa3ff);
    CHECK(ReadyTeamColor(1, 3, 2) == 0x3fd6a8);
    CHECK(ReadyTeamColor(1, 4, 2) == 0xd77bff);
    CHECK(ReadyTeamColor(1, 5, 2) == 0xff5a78);
  }

  TEST_CASE("Classic, unknown and disabled sets keep each side's color")
  {
    for (int side = 0; side < 6; ++side)
    {
      CAPTURE(side);
      CHECK(ReadyTeamColor(0, side, 2) == -1);
      CHECK(ReadyTeamColor(99, side, 2) == -1);
      CHECK(ReadyTeamColor(1, side, 2, false) == -1);
    }
  }

  TEST_CASE("Vivid needs valid sides and yellow follows us when we move")
  {
    CHECK(ReadyTeamColor(1, 2, -1) == -1);
    CHECK(ReadyTeamColor(1, 6, 2) == -1);
    CHECK(ReadyTeamColor(1, 2, 2) == 0xe8c62f);
    CHECK(ReadyTeamColor(1, 3, 2) == 0x3fd6a8);
    CHECK(ReadyTeamColor(1, 2, 3) == 0x3fd6a8);
    CHECK(ReadyTeamColor(1, 3, 3) == 0xe8c62f);
  }

  TEST_CASE("Classic switches to Vivid and other sets switch to Classic")
  {
    CHECK(NextTeamSet(0) == 1);
    CHECK(NextTeamSet(1) == 0);
    CHECK(NextTeamSet(99) == 0);
  }
}
