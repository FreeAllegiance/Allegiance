// The door that a player leaves the base by (item 12), and the count in the hangar before the first launch of a match (item 15). The rules are
// in src/Inc/launchrules.h and src/Inc/startrules.h. The server asks them (CstationIGC::Launch, CFSMission::CanLaunchNow), and so does the game.
#include "launchrules.h"
#include "startrules.h"
#include "doctest/doctest.h"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

TEST_SUITE("Launch door and hangar count")
{
  TEST_CASE("without a choice the doors take turns, as always")
  {
    int turn = 0;
    std::string str;
    for (int i = 0; i < 7; ++i)
    {
      str += std::to_string(PickDoor(c_nextDoor, turn, 3));
      turn = GetNextTurn(c_nextDoor, turn, 3);
    }
    CHECK(str == "0120120");
  }

  TEST_CASE("a chosen door is the one, and takes nobody's turn")
  {
    for (int turn = 0; turn < 3; ++turn)
    {
      for (int door = 0; door < 3; ++door)
      {
        CHECK(PickDoor(door, turn, 3) == door);
        CHECK(GetNextTurn(door, turn, 3) == turn);
      }
    }
  }

  TEST_CASE("a door that the base doesn't have counts as no choice, whatever number comes in")
  {
    for (int door : { -128, -2, -1, 3, 4, 127 })
    {
      CAPTURE(door);
      CHECK_FALSE(HasDoor(door, 3));
      CHECK(PickDoor(door, 1, 3) == 1);
      CHECK(GetNextTurn(door, 2, 3) == 0);
    }
    CHECK_FALSE(HasDoor(0, 0));     // a base without doors
    CHECK(HasDoor(0, 1));
  }

  // DoorRoom: Take(bChosen, secondsSince, speed, radius, from)

  TEST_CASE("ships that choose one door at the same moment start one behind the other")
  {
    DoorRoom room;
    CHECK(room.Take(true, 1000.0f, 50.0f, 10.0f, 0.0f) == 0.0f);  // the first in a while
    CHECK(room.Take(true, 0.0f, 50.0f, 5.0f, 0.0f) == 30.0f);     // behind it: its whole length and 10
    CHECK(room.Take(true, 0.0f, 50.0f, 10.0f, 0.0f) == 50.0f);
  }

  TEST_CASE("the ship before has flown on, so the next one starts at the door once there is room for it")
  {
    DoorRoom room;
    room.Take(true, 1000.0f, 50.0f, 10.0f, 0.0f);
    CHECK(room.Take(true, 0.6f, 50.0f, 10.0f, 0.0f) == 0.0f);     // 30 away, and 30 long
    CHECK(room.Take(true, 0.5f, 50.0f, 10.0f, 0.0f) == 85.0f);    // the last one is only 25 away, so beyond both: 25 to 55 and 55 to 85
    CHECK(room.Take(true, 1.0f, 50.0f, 10.0f, 0.0f) == 0.0f);
  }

  TEST_CASE("no ship starts inside another one if either chose the door, whenever they come")
  {
    for (float radius : { 4.0f, 10.0f, 60.0f })
    {
      for (int ms = 0; ms <= 1500; ms += 50)
      {
        DoorRoom room;
        std::vector<std::pair<float, bool>> ships;
        for (int i = 0; i < 12; ++i)
        {
          const bool bChosen = i % 3 != 1;
          const float start = room.Take(bChosen, ms / 1000.0f, 50.0f, radius, 0.0f);
          for (auto& ship : ships)
          {
            ship.first += ms / 1000.0f * 50.0f;
            if (bChosen || ship.second)
              CHECK(std::abs(ship.first - start) >= 2.0f * radius);
          }
          ships.push_back({ start, bChosen });
        }
      }
    }
  }

  TEST_CASE("a base starts some ships farther out, and those keep apart as well")
  {
    // half the launch speed out, or 0.85 of it if another ship has just left the base
    for (bool bFirstFar : { false, true })
    {
      for (int ms = 0; ms <= 1500; ms += 50)
      {
        DoorRoom room;
        std::vector<float> ships;
        for (int i = 0; i < 8; ++i)
        {
          const float from = 50.0f * ((i % 2 == 0) == bFirstFar ? 0.85f : 0.5f) + 5.0f;
          const float centre = from + 10.0f + room.Take(true, ms / 1000.0f, 50.0f, 10.0f, from);
          for (float& ship : ships)
          {
            ship += ms / 1000.0f * 50.0f;
            CHECK(std::abs(ship - centre) >= 29.9f);        // both 10 in radius, and each up to 5 off
          }
          ships.push_back(centre);
        }
      }
    }
  }

  TEST_CASE("ships that only take turns start where they always did, even at the same moment")
  {
    DoorRoom room;
    for (float seconds : { 100.0f, 0.0f, 0.05f, 0.3f, 0.0f })
      CHECK(room.Take(false, seconds, 50.0f, 10.0f, 0.0f) == 0.0f);
    CHECK(room.Take(true, 0.0f, 50.0f, 10.0f, 0.0f) > 0.0f);      // who chose keeps away from them

    DoorRoom other;
    CHECK(other.Take(true, 1000.0f, 50.0f, 10.0f, 0.0f) == 0.0f);
    CHECK(other.Take(false, 0.0f, 50.0f, 10.0f, 0.0f) == 30.0f);  // and they from who chose
  }

  TEST_CASE("a clock that runs backward starts anew")
  {
    DoorRoom room;
    room.Take(true, 1000.0f, 50.0f, 10.0f, 0.0f);
    CHECK(room.Take(true, -5.0f, 50.0f, 10.0f, 0.0f) == 0.0f);
  }

  // The hangar needs about two seconds to be there. After that everyone sees all of 3, 2, 1
  TEST_CASE("Launch opens five seconds after the match started, for everyone")
  {
    CHECK(GetSecondsToLaunch(true, 0.0f) == 5.0f);
    CHECK(GetSecondsToLaunch(true, 1.0f) == 4.0f);
    CHECK(GetSecondsToLaunch(true, 5.0f) == 0.0f);
    CHECK(GetSecondsToLaunch(true, 600.0f) == 0.0f);    // somebody who joins later doesn't wait
    CHECK(GetSecondsToLaunch(true, -0.4f) == 5.0f);     // a clock that is behind never makes it longer
  }

  TEST_CASE("without the count Launch is always open")
  {
    for (float seconds : { -5.0f, 0.0f, 1.0f, 100.0f })
    {
      CHECK(GetSecondsToLaunch(false, seconds) == 0.0f);
      CHECK(CanLaunchYet(false, seconds));
    }
  }

  TEST_CASE("the numbers are 3, 2, 1, and then none")
  {
    CHECK(GetHangarNumber(5.0f) == 3);  // never more: there are no other digits
    CHECK(GetHangarNumber(3.1f) == 3);
    CHECK(GetHangarNumber(3.0f) == 3);
    CHECK(GetHangarNumber(2.1f) == 3);
    CHECK(GetHangarNumber(2.0f) == 2);
    CHECK(GetHangarNumber(0.1f) == 1);
    CHECK(GetHangarNumber(0.0f) == 0);
  }

  TEST_CASE("the server lets nobody out before zero, but forgives a quarter of a second between the clocks")
  {
    CHECK_FALSE(CanLaunchYet(true, 0.0f));
    CHECK_FALSE(CanLaunchYet(true, 4.7f));
    CHECK(CanLaunchYet(true, 4.75f));
    CHECK(CanLaunchYet(true, 5.0f));
    CHECK_FALSE(CanLaunchYet(true, -10.0f));
  }
}
