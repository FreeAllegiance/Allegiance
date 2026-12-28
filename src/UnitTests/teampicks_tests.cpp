// Team choice in a waiting room: waiting for a commander, accepting, rejecting and auto accept (src/FedSrv/serverrules.h, called by
// CFSMission::HasToBeAccepted, CheckPick and AnswerPick in teampicks.cpp). tools/team-choice-test.ps1 goes through the same in a
// real game: with auto accept off the friend asks for Team 2 and waits, is accepted, then rejected, can't have Team 2 any more
// ("refused") and picks Team 1.
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

namespace
{

void AllOpen(bool rgbOpen[c_cSidesMax], int nTeams)
{
  for (SideID side = 0; side < c_cSidesMax; side++)
    rgbOpen[side] = side < nTeams;
}

}

TEST_SUITE("Team choice")
{
  TEST_CASE("with auto accept off, a player who picks a team waits for its commander")
  {
    CHECK(PickHasToBeAccepted(false, false, true));
  }

  TEST_CASE("with auto accept on, nobody waits")
  {
    CHECK_FALSE(PickHasToBeAccepted(true, false, true));
    CHECK_FALSE(PickHasToBeAccepted(true, true, true));
    CHECK_FALSE(PickHasToBeAccepted(true, false, false));
  }

  TEST_CASE("once accepted on a team, a player doesn't wait for it again")
  {
    CHECK_FALSE(PickHasToBeAccepted(false, true, true));
  }

  TEST_CASE("a team without a commander, or the player's own, needs nobody to accept")
  {
    CHECK_FALSE(PickHasToBeAccepted(false, false, false));
  }

  TEST_CASE("a player can pick an open team that has room and didn't refuse them, or any team")
  {
    CHECK(GetPickRefusal(1, NA, false, true, false, 0, 10) == c_prNone);
    CHECK(GetPickRefusal(1, NA, false, true, false, 9, 10) == c_prNone);
    CHECK(GetPickRefusal(NA, NA, false, false, false, 0, 10) == c_prNone);
  }

  TEST_CASE("a rejected player can't have that team any more")
  {
    CHECK(GetPickRefusal(1, NA, false, true, true, 0, 10) == c_prRefused);
    CHECK(GetPickRefusal(0, NA, false, true, false, 0, 10) == c_prNone);    // and picks Team 1 instead
  }

  TEST_CASE("a closed or full team can't be picked; closed counts first, then refused, then full")
  {
    CHECK(GetPickRefusal(2, NA, false, false, false, 0, 10) == c_prClosed);
    CHECK(GetPickRefusal(1, NA, false, true, false, 10, 10) == c_prFull);
    CHECK(GetPickRefusal(1, NA, false, false, true, 10, 10) == c_prClosed);
    CHECK(GetPickRefusal(1, NA, false, true, true, 10, 10) == c_prRefused);
  }

  TEST_CASE("nobody picks a team once the owner locked them")
  {
    CHECK(GetPickRefusal(1, NA, true, true, false, 0, 10) == c_prLocked);
    CHECK(GetPickRefusal(NA, NA, true, true, false, 0, 10) == c_prLocked);
  }

  TEST_CASE("a commander can't pick another team, and picking their own changes nothing")
  {
    CHECK(GetPickRefusal(1, 0, false, true, false, 0, 10) == c_prCommandsAnother);
    CHECK(GetPickRefusal(NA, 0, false, true, false, 0, 10) == c_prCommandsAnother);
    CHECK(GetPickRefusal(0, 0, false, true, false, 0, 10) == c_prCommandsIt);
    CHECK(GetPickRefusal(1, 0, true, false, true, 10, 10) == c_prCommandsAnother);   // that comes before every other reason
  }

  TEST_CASE("a commander accepts a player who picked the team and waits, or whom they refused before")
  {
    CHECK(PickAcceptChanges(false, true, false));
    CHECK(PickAcceptChanges(true, false, false));
    CHECK(PickAcceptChanges(true, true, true));
  }

  TEST_CASE("accepting a player who changed their mind, or was accepted already, changes nothing")
  {
    CHECK_FALSE(PickAcceptChanges(false, false, false));
    CHECK_FALSE(PickAcceptChanges(false, true, true));
  }

  TEST_CASE("a rejected player is still wanted by another open team that didn't refuse them")
  {
    bool rgbOpen[c_cSidesMax];
    AllOpen(rgbOpen, 2);
    CHECK(HasOtherTeamLeft(1, rgbOpen, 0));
    CHECK(HasOtherTeamLeft(1, rgbOpen, SideMask((SideID)1)));
    CHECK_FALSE(HasOtherTeamLeft(1, rgbOpen, SideMask((SideID)0)));
    AllOpen(rgbOpen, 3);
    CHECK(HasOtherTeamLeft(1, rgbOpen, SideMask((SideID)0)));
    CHECK_FALSE(HasOtherTeamLeft(1, rgbOpen, SideMask((SideID)0) | SideMask((SideID)2)));
    rgbOpen[2] = false;
    CHECK_FALSE(HasOtherTeamLeft(1, rgbOpen, SideMask((SideID)0)));
  }

  TEST_CASE("a rejected player whom no other team wants leaves the game, but the owner can't be rejected then")
  {
    CHECK(GetPickRejection(true, false) == c_prjRejected);
    CHECK(GetPickRejection(true, true) == c_prjRejected);
    CHECK(GetPickRejection(false, false) == c_prjRejectedAndLeaves);
    CHECK(GetPickRejection(false, true) == c_prjRefused);
  }
}
