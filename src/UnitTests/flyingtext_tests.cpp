// Flying screen text: the words and numbers on the target panel of the Modern flying screen (R5-04). The rules are in
// src/Inc/flyingtext.h and the client calls them.
#include "flyingtext.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("Flying screen text")
{
  // GetInterceptText(range, speedMine, speedTarget)

  TEST_CASE("the time to intercept is the range over the difference in speed")
  {
    CHECK(GetInterceptText(700.0f, 100.0f, 50.0f) == "0:14");
  }

  TEST_CASE("the time is in brackets when the target is faster")
  {
    CHECK(GetInterceptText(700.0f, 50.0f, 100.0f) == "(0:14)");
  }

  TEST_CASE("at the same speed the time is infinite")
  {
    CHECK(GetInterceptText(700.0f, 100.0f, 100.0f) == "infinite");
    CHECK(GetInterceptText(700.0f, 0.0f, 0.0f) == "infinite");
  }

  // From here on the difference in speed is 1, so the range is the time in seconds

  TEST_CASE("1,799 seconds is still a time and 1,800 is infinite, in both directions")
  {
    CHECK(GetInterceptText(1799.0f, 1.0f, 0.0f) == "29:59");
    CHECK(GetInterceptText(1799.0f, 0.0f, 1.0f) == "(29:59)");
    CHECK(GetInterceptText(1800.0f, 1.0f, 0.0f) == "infinite");
    CHECK(GetInterceptText(1800.0f, 0.0f, 1.0f) == "infinite");
  }

  TEST_CASE("seconds below 10 get a zero in front")
  {
    CHECK(GetInterceptText(65.0f, 1.0f, 0.0f) == "1:05");
  }

  TEST_CASE("seconds are rounded, but never up to 60")
  {
    CHECK(GetInterceptText(59.7f, 1.0f, 0.0f) == "0:59");
    CHECK(GetInterceptText(9.6f, 1.0f, 0.0f) == "0:10"); // not "0:010"
  }

  TEST_CASE("a range of -1 is a dash whatever the speeds are")
  {
    CHECK(GetInterceptText(-1.0f, 100.0f, 50.0f) == "-");
    CHECK(GetInterceptText(-1.0f, 50.0f, 100.0f) == "-");
    CHECK(GetInterceptText(-1.0f, 100.0f, 100.0f) == "-");
    CHECK(GetInterceptText(-1.0f, 0.0f, 0.0f) == "-");
    CHECK(GetInterceptText(-1.0f, 100.0f, -1.0f) == "-"); // a ship out of sight has no speed either
  }

  // GetRangeText(range, strSector)

  TEST_CASE("a target in sight shows its range, to the nearest whole number")
  {
    CHECK(GetRangeText(700.0f, "Sol") == "Range: 700");
    CHECK(GetRangeText(1234.4f, "Sol") == "Range: 1234");
    CHECK(GetRangeText(1234.6f, "Sol") == "Range: 1235");
  }

  TEST_CASE("a range of 0 is still a range")
  {
    CHECK(GetRangeText(0.0f, "Sol") == "Range: 0");
  }

  TEST_CASE("a range of -1 shows the sector instead")
  {
    CHECK(GetRangeText(-1.0f, "Sol") == "Location: Sol");
  }

  // GetSpeedText(speed)

  TEST_CASE("a speed of 0 is shown and a speed of -1 is empty")
  {
    CHECK(GetSpeedText(120.0f) == "Speed: 120");
    CHECK(GetSpeedText(0.0f) == "Speed: 0");
    CHECK(GetSpeedText(-1.0f) == "");
  }

  // GetTargetLine(range, speed)

  TEST_CASE("the target's line in the live hangar has the words of the target's box")
  {
    CHECK(GetTargetLine(2008.4f, 53.6f) == "Range: 2008  Speed: 54");
    CHECK(GetTargetLine(4483.0f, 0.0f) == "Range: 4483  Speed: 0");
  }

  TEST_CASE("the target's line leaves out what isn't known, and has no gap for it")
  {
    CHECK(GetTargetLine(-1.0f, 54.0f) == "Speed: 54"); // in another sector than the base
    CHECK(GetTargetLine(2008.0f, -1.0f) == "Range: 2008");
    CHECK(GetTargetLine(-1.0f, -1.0f) == "");
  }

  // GetSteadyText(str)

  TEST_CASE("the text that gives the line its width changes only with the number of digits")
  {
    CHECK(GetSteadyText("Range: 2008  Speed: 54") == "Range: 0000  Speed: 00");
    CHECK(GetSteadyText(GetTargetLine(2008.0f, 54.0f)) == GetSteadyText(GetTargetLine(1999.0f, 61.0f)));
    CHECK(GetSteadyText(GetTargetLine(999.0f, 54.0f)) != GetSteadyText(GetTargetLine(1000.0f, 54.0f)));
    CHECK(GetSteadyText("") == "");
  }

  // GetBarFraction(fraction)

  TEST_CASE("a bar is never less than empty or more than full")
  {
    CHECK(GetBarFraction(-0.5f) == 0.0f);
    CHECK(GetBarFraction(0.0f) == 0.0f);
    CHECK(GetBarFraction(1.0f) == 1.0f);
    CHECK(GetBarFraction(1.5f) == 1.0f);
  }

  TEST_CASE("a bar moves in whole percents")
  {
    CHECK(GetBarFraction(0.304f) == doctest::Approx(0.30).epsilon(0.0001));
  }

  // GetTargetKindText(kind)

  TEST_CASE("each kind of target has its short text")
  {
    CHECK(GetTargetKindText(TargetKind::Fighter) == "Fighter");
    CHECK(GetTargetKindText(TargetKind::LargeShip) == "Large ship");
    CHECK(GetTargetKindText(TargetKind::Pod) == "Pod");
    CHECK(GetTargetKindText(TargetKind::Base) == "Base");
    CHECK(GetTargetKindText(TargetKind::Asteroid) == "Asteroid");
    CHECK(GetTargetKindText(TargetKind::Probe) == "Probe");
    CHECK(GetTargetKindText(TargetKind::Mine) == "Mine");
  }

  TEST_CASE("anything else is an object")
  {
    CHECK(GetTargetKindText(TargetKind::Other) == "Object");
    CHECK(GetTargetKindText(static_cast<TargetKind>(99)) == "Object"); // a kind the list doesn't have
  }

  // GetTargetBars(bCanBeDamaged, bShipOrBase, bInSight)

  TEST_CASE("cash and waypoints have no bars")
  {
    const TargetBars bars = GetTargetBars(false, false);
    CHECK_FALSE(bars.bArmor);
    CHECK_FALSE(bars.bShield);
  }

  TEST_CASE("ships and bases have both bars, and rocks and probes only armor")
  {
    const TargetBars barsShip = GetTargetBars(true, true);
    CHECK(barsShip.bArmor);
    CHECK(barsShip.bShield);
    const TargetBars barsRock = GetTargetBars(true, false);
    CHECK(barsRock.bArmor);
    CHECK_FALSE(barsRock.bShield);
  }

  TEST_CASE("something out of sight or in another sector has no bars, because nobody knows how it is")
  {
    const TargetBars barsBase = GetTargetBars(true, true, false);
    CHECK_FALSE(barsBase.bArmor);
    CHECK_FALSE(barsBase.bShield);
    CHECK(GetTargetBars(true, true, true).bArmor);
  }

  // GetRockHint(bBuild, bMine, bAnywhere)

  TEST_CASE("an order that waits for a rock says which button picks it")
  {
    CHECK(GetRockHint(true, false, false) == "Right click the rock to build there");
    CHECK(GetRockHint(false, true, false) == "Right click the rock to mine it");
    CHECK(GetRockHint(false, true, true) == "Right click the rock to mine it"); // a layer in the same group changes nothing for the miner
  }

  TEST_CASE("without a rock to pick there is no line")
  {
    CHECK(GetRockHint(false, false, false) == "");
    CHECK(GetRockHint(false, false, true) == "");
    CHECK(GetRockHint(true, false, true) == ""); // a tower goes anywhere in space, with either button
  }

  // GetTargetHint(bAttack, bCapture, bPickup)

  TEST_CASE("attack, capture and pickup say which button picks the target, and other orders say nothing")
  {
    CHECK(GetTargetHint(true, false, false) == "Right click what to attack");
    CHECK(GetTargetHint(false, true, false) == "Right click the base to capture");
    CHECK(GetTargetHint(false, false, true) == "Right click what to pick up");
    CHECK(GetTargetHint(false, false, false) == "");
  }

  // GetPercentText(percent)

  TEST_CASE("a percentage is whole and has its sign")
  {
    CHECK(GetPercentText(75.4f) == "75%");
    CHECK(GetPercentText(0.0f) == "0%");
  }

  // GetOwnShipText(boardState, strShipType)

  TEST_CASE("the heading over the ship says whose it is")
  {
    CHECK(GetOwnShipText(0, "Adv Fighter") == "Your ship: Adv Fighter");
    CHECK(GetOwnShipText(2, "Bomber") == "Your ship: Bomber (turret)");
    CHECK(GetOwnShipText(1, "Bomber") == "Watching");
    CHECK(GetOwnShipText(0, "") == "Your ship: none"); // in a base, before one is picked
  }

  TEST_CASE("The escape pod's text names the player's own keys, or none")
  {
    CHECK(GetPodText("B", "P") == "You are in an escape pod. Press B, then P, to autopilot to base");
    CHECK(GetPodText("Ctrl+F3", "Thumb 1 mouse") == "You are in an escape pod. Press Ctrl+F3, then Thumb 1 mouse, to autopilot to base");
    CHECK(GetPodText("", "P") == "You are in an escape pod");
    CHECK(GetPodText("B", "") == "You are in an escape pod");
  }

  TEST_CASE("The autopilot's text names the old target and the player's own key")
  {
    CHECK(GetAutopilotText("Garrison", "P") == "Autopilot still flies to Garrison. Press P twice for the new target");
    CHECK(GetAutopilotText("Garrison", "") == "Autopilot still flies to Garrison.");
    CHECK(GetAutopilotText("", "P") == "Autopilot still flies to the old target. Press P twice for the new target");
  }

  TEST_CASE("After an order that finds the autopilot without a target, the text says how to follow it")
  {
    CHECK(GetIdleAutopilotText("P") == "Autopilot isn't flying anywhere. Press P twice for the new target");
    CHECK(GetIdleAutopilotText("Thumb 1 mouse") == "Autopilot isn't flying anywhere. Press Thumb 1 mouse twice for the new target");
    CHECK(GetIdleAutopilotText("") == "Autopilot isn't flying anywhere.");
  }

  TEST_CASE("The ripcord countdown rounds as the old panel does")
  {
    CHECK(GetRipcordText(7.2f) == "Ripcord in: 7");
    CHECK(GetRipcordText(7.6f) == "Ripcord in: 8");
    CHECK(GetRipcordText(0.0f) == "Ripcord in: 0");
  }
}
