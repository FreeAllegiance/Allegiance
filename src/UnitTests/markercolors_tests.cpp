// Marker colors: which color the radar gives a marker, with the choice "Friend and enemy" off and on (R5-10).
// The rule is in src/Inc/markercolors.h and the client calls it to draw the markers (src/WinTrek/radarimage.cpp).
#include "markercolors.h"
#include "doctest/doctest.h"

#include <string>

namespace
{
  const bool c_bools[] = { false, true };

  // The color's name, so a failed check shows it
  std::string GetColorName(MarkerColor color)
  {
    switch (color)
    {
      case MarkerColor::Flash:   return "Flash";
      case MarkerColor::Team:    return "Team";
      case MarkerColor::Friend:  return "Friend";
      case MarkerColor::Enemy:   return "Enemy";
      case MarkerColor::Neutral: return "Neutral";
      default:                   return "?";
    }
  }

  // Whose marker it is
  struct Side
  {
    bool bHasSide;
    bool bOurSide;
    bool bAlly;
  };

  const Side c_ours  = { true, true, false };
  const Side c_ally  = { true, false, true };
  const Side c_other = { true, false, false };
  const Side c_none  = { false, false, false };

  std::string GetColor(bool bFriendAndEnemy, const Side& side, bool bFlash)
  {
    return GetColorName(GetMarkerColor(bFriendAndEnemy, side.bHasSide, side.bOurSide, side.bAlly, bFlash));
  }
}

TEST_SUITE("Marker colors")
{
  // The choice is off

  TEST_CASE("off: a side of any kind gives the team's color")
  {
    CHECK(GetColor(false, c_ours, false) == "Team");
    CHECK(GetColor(false, c_ally, false) == "Team");
    CHECK(GetColor(false, c_other, false) == "Team");
  }

  TEST_CASE("off: a flash gives red")
  {
    CHECK(GetColor(false, c_ours, true) == "Flash");
    CHECK(GetColor(false, c_ally, true) == "Flash");
    CHECK(GetColor(false, c_other, true) == "Flash");
  }

  TEST_CASE("off: no side gives neutral")
  {
    CHECK(GetColor(false, c_none, false) == "Neutral");
  }

  // The choice is on

  TEST_CASE("on: our side and an ally give friend")
  {
    CHECK(GetColor(true, c_ours, false) == "Friend");
    CHECK(GetColor(true, c_ally, false) == "Friend");
  }

  TEST_CASE("on: any other side gives enemy")
  {
    CHECK(GetColor(true, c_other, false) == "Enemy");
  }

  TEST_CASE("on: a flash gives red for friend and enemy")
  {
    CHECK(GetColor(true, c_ours, true) == "Flash");
    CHECK(GetColor(true, c_ally, true) == "Flash");
    CHECK(GetColor(true, c_other, true) == "Flash");
  }

  TEST_CASE("on: no side gives neutral")
  {
    CHECK(GetColor(true, c_none, false) == "Neutral");
  }

  // Both

  TEST_CASE("every combination: friend and enemy only with the choice on, the team's color only with it off")
  {
    for (bool bFriendAndEnemy : c_bools)
      for (bool bHasSide : c_bools)
        for (bool bOurSide : c_bools)
          for (bool bAlly : c_bools)
            for (bool bFlash : c_bools)
            {
              CAPTURE(bFriendAndEnemy);
              CAPTURE(bHasSide);
              CAPTURE(bOurSide);
              CAPTURE(bAlly);
              CAPTURE(bFlash);
              const std::string strColor = GetColor(bFriendAndEnemy, { bHasSide, bOurSide, bAlly }, bFlash);

              CHECK(strColor != "?");
              if (bFriendAndEnemy)
                CHECK(strColor != "Team");
              else
              {
                CHECK(strColor != "Friend");
                CHECK(strColor != "Enemy");
              }

              // Without a side nothing else counts, not even a flash
              if (!bHasSide)
                CHECK(strColor == "Neutral");
            }
  }
}
