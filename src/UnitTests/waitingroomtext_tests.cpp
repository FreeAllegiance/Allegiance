// Waiting room text: the lines at the top of the screen in a waiting room, and when a panel of the flying screen shows its old or
// its new version (R5-05B). The rules are in src/Inc/waitingroomtext.h and src/Inc/hudstyles.h and the client calls them.
#include "waitingroomtext.h"
#include "hudstyles.h"
#include "doctest/doctest.h"

#include <string>

namespace
{
  const char* GetKindName(WaitingRoomLineKind kind)
  {
    switch (kind)
    {
      case WaitingRoomLineKind::Title:     return "Title";
      case WaitingRoomLineKind::Countdown: return "Countdown";
      case WaitingRoomLineKind::Hint:      return "Hint";
      case WaitingRoomLineKind::Notice:    return "Notice";
      case WaitingRoomLineKind::Plain:     return "Plain";
      default:                             return "?";
    }
  }

  // The whole list as one text, "[kind] text" on each line, so a failed check shows all of it
  std::string GetLinesText(const WaitingRoomState& state)
  {
    std::string str;
    for (const WaitingRoomLine& line : GetWaitingRoomLines(state))
      str += std::string("[") + GetKindName(line.kind) + "] " + line.strText + "\n";
    return str;
  }

  // In base, with nothing to start, set up, answer or wait for
  WaitingRoomState GetPlainPlayer()
  {
    WaitingRoomState state;
    state.strTitle = "Waiting room: 3 players";
    return state;
  }
}

TEST_SUITE("Waiting room text")
{
  // GetWaitingRoomLines(state)

  TEST_CASE("a plain player in base sees the title and how to pick a team")
  {
    CHECK(GetLinesText(GetPlainPlayer()) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("flying adds how to pick another ship at the end")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bFlying = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n"
      "[Hint] Press Esc, then B, to pick another ship\n");
  }

  TEST_CASE("the countdown comes second")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.strCountdown = "The match starts in 0:30";
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Countdown] The match starts in 0:30\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("who is ready sees the seconds and how many still have to answer before the names, which can be cut")
  {
    CHECK(GetReadyWaitText({}, 12) == "Everyone is ready");
    CHECK(GetReadyWaitText({ "Kestrel" }, 12) == "Ready (12). Waiting for Kestrel");
    CHECK(GetReadyWaitText({ "Kestrel", "Raven" }, 12) == "Ready (12). Waiting for 2: Kestrel, Raven");
    CHECK(GetReadyWaitText({ "Kestrel", "Raven", "Wisp" }, 9) == "Ready (9). Waiting for 3: Kestrel, Raven, Wisp");
    CHECK(GetReadyWaitText({ "Kestrel", "Raven", "Wisp", "Mako", "Tjeerd" }, 0) == "Ready (0). Waiting for 5: Kestrel, Raven, Wisp, ...");
  }

  TEST_CASE("without a countdown there is no empty line")
  {
    for (const WaitingRoomLine& line : GetWaitingRoomLines(GetPlainPlayer()))
    {
      CHECK(line.kind != WaitingRoomLineKind::Countdown);
      CHECK_FALSE(line.strText.empty());
    }
  }

  TEST_CASE("who can start the match and open the setup gets both hints, in that order")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bCanStartMatch = true;
    state.bCanOpenSetup = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc, then M, to start the match now\n"
      "[Hint] Press Esc, then E, for the game setup\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("who can volunteer sees how to")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bCanVolunteer = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc, then V, to command a team in the match\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("a volunteer is not told to pick a team")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bHasVolunteered = true;
    CHECK(GetLinesText(state) == "[Title] Waiting room: 3 players\n");
  }

  TEST_CASE("a future commander sees which team, and no team pick")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bHasVolunteered = true;
    state.bCommandsTeam = true;
    state.bHasSetup = true;
    state.strCommandedTeam = "Iron Coalition";
    state.strTeamPick = "You will play on Bios";
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Plain] You will command Iron Coalition in the match\n");
  }

  TEST_CASE("a future commander sees no team until the game setup arrives")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bHasVolunteered = true;
    state.bCommandsTeam = true;
    CHECK(GetLinesText(state) == "[Title] Waiting room: 3 players\n");
  }

  TEST_CASE("a missed ready check is a notice")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bMissedReadyCheck = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Notice] You weren't ready, so you don't count for the start. Press Esc, then Y, when you are\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("a team pick that waits is a notice")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.strTeamPick = "Waiting for the commander of Bios";
    state.bTeamPickWaits = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Notice] Waiting for the commander of Bios\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("a team pick that was accepted is plain")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.strTeamPick = "You will play on Bios";
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Plain] You will play on Bios\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  TEST_CASE("1 player asks and 2 players ask")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.cAsking = 1;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Notice] 1 player asks to play on your team. Press Esc, then C, to answer\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
    state.cAsking = 2;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Notice] 2 players ask to play on your team. Press Esc, then C, to answer\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n");
  }

  // Some lines exclude each other, so the longest list has neither a commander nor a volunteer
  TEST_CASE("the longest list is in order")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.strCountdown = "The match starts in 0:30";
    state.bCanStartMatch = true;
    state.bCanOpenSetup = true;
    state.bCanVolunteer = true;
    state.bHasSetup = true;
    state.bMissedReadyCheck = true;
    state.strTeamPick = "Waiting for the commander of Bios";
    state.bTeamPickWaits = true;
    state.cAsking = 2;
    state.bFlying = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Countdown] The match starts in 0:30\n"
      "[Hint] Press Esc, then M, to start the match now\n"
      "[Hint] Press Esc, then E, for the game setup\n"
      "[Hint] Press Esc, then V, to command a team in the match\n"
      "[Notice] You weren't ready, so you don't count for the start. Press Esc, then Y, when you are\n"
      "[Notice] Waiting for the commander of Bios\n"
      "[Notice] 2 players ask to play on your team. Press Esc, then C, to answer\n"
      "[Hint] Press Esc, then T, to pick your team, or J, to join a friend's\n"
      "[Hint] Press Esc, then B, to pick another ship\n");
  }

  TEST_CASE("the menu with the search box has no letters to press, so the hints name none")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bNewMenu = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc to pick your team\n");

    state.bCanOpenSetup = true;
    state.bFlying = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc to set up the game\n"
      "[Hint] Press Esc to pick your team or another ship\n");

    state.bCanStartMatch = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc to start the match now or set up the game\n"
      "[Hint] Press Esc to pick your team or another ship\n");

    state.bCanVolunteer = true;
    state.bMissedReadyCheck = true;
    state.cAsking = 2;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Hint] Press Esc to start the match now, set up the game or command a team\n"
      "[Notice] You weren't ready, so you don't count for the start. Press Esc when you are\n"
      "[Notice] 2 players ask to play on your team. Press Esc to answer\n"
      "[Hint] Press Esc to pick your team or another ship\n");
  }

  TEST_CASE("the menu with the search box still says which team we command, and leaves out the team we can't pick")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.bNewMenu = true;
    state.bCommandsTeam = true;
    state.bHasSetup = true;
    state.strCommandedTeam = "Iron Coalition";
    state.bHasVolunteered = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Plain] You will command Iron Coalition in the match\n");
    state.bFlying = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Plain] You will command Iron Coalition in the match\n"
      "[Hint] Press Esc to pick another ship\n");
  }

  TEST_CASE("with everything true at once the list is in order, without the lines that others exclude")
  {
    WaitingRoomState state = GetPlainPlayer();
    state.strCountdown = "The match starts in 0:30";
    state.bCanStartMatch = true;
    state.bCanOpenSetup = true;
    state.bCanVolunteer = true;     // hides the team we command
    state.bCommandsTeam = true;     // hides the team pick
    state.bHasSetup = true;
    state.strCommandedTeam = "Iron Coalition";
    state.bMissedReadyCheck = true;
    state.strTeamPick = "Waiting for the commander of Bios";
    state.bTeamPickWaits = true;
    state.cAsking = 2;
    state.bHasVolunteered = true;   // hides how to pick a team
    state.bFlying = true;
    CHECK(GetLinesText(state) ==
      "[Title] Waiting room: 3 players\n"
      "[Countdown] The match starts in 0:30\n"
      "[Hint] Press Esc, then M, to start the match now\n"
      "[Hint] Press Esc, then E, for the game setup\n"
      "[Hint] Press Esc, then V, to command a team in the match\n"
      "[Notice] You weren't ready, so you don't count for the start. Press Esc, then Y, when you are\n"
      "[Notice] 2 players ask to play on your team. Press Esc, then C, to answer\n"
      "[Hint] Press Esc, then B, to pick another ship\n");
  }

  // GetPanelLook(bModern, bInFlightView, bScriptLoaded, bScriptFailed, bHidden). Old and new are the versions of a panel

  TEST_CASE("style 0 shows the old panel, in the cockpit and in base")
  {
    CHECK(GetPanelLook(false, true, true, false, false) == PanelLook::Old);
    CHECK(GetPanelLook(false, false, true, false, false) == PanelLook::Old);
    CHECK(GetPanelLook(false, true, false, false, false) == PanelLook::Old); // only Modern loads a script
  }

  TEST_CASE("Modern in the cockpit with a good script shows the new panel")
  {
    CHECK(GetPanelLook(true, true, true, false, false) == PanelLook::New);
  }

  TEST_CASE("Modern in base shows the old panel")
  {
    CHECK(GetPanelLook(true, false, true, false, false) == PanelLook::Old);
  }

  TEST_CASE("Modern with a failed or missing script shows the old panel")
  {
    CHECK(GetPanelLook(true, true, true, true, false) == PanelLook::Old);   // failed after it loaded
    CHECK(GetPanelLook(true, true, false, true, false) == PanelLook::Old);  // failed to load
    CHECK(GetPanelLook(true, true, false, false, false) == PanelLook::Old); // missing
  }

  TEST_CASE("a panel that the player hid shows neither, in both styles")
  {
    CHECK(GetPanelLook(false, true, true, false, true) == PanelLook::Neither);
    CHECK(GetPanelLook(false, false, true, false, true) == PanelLook::Neither);
    CHECK(GetPanelLook(true, true, true, false, true) == PanelLook::Neither);
    CHECK(GetPanelLook(true, false, true, false, true) == PanelLook::Neither);
    CHECK(GetPanelLook(true, true, false, true, true) == PanelLook::Neither); // also when its script failed
  }
}
