#include "pilotmarks.h"
#include "doctest/doctest.h"

// The state numbers are the last seen ship states in igc.h.
TEST_SUITE("Pilot marks in Teams")
{
  TEST_CASE("docked and flying")
  {
    const PilotMarks docked = GetPilotMarks(2, true, false, false, false, false, false);
    CHECK(docked.activity == 1);
    CHECK(docked.role == 0);
    const PilotMarks flying = GetPilotMarks(3, true, false, false, false, false, false);
    CHECK(flying.activity == 2);
    CHECK(flying.role == 0);
  }

  TEST_CASE("in a turret and watching")
  {
    const PilotMarks turret = GetPilotMarks(5, true, false, false, false, false, false);
    CHECK(turret.activity == 3);
    CHECK(turret.role == 0);
    const PilotMarks observer = GetPilotMarks(4, true, false, false, false, false, false);
    CHECK(observer.activity == 4);
    CHECK(observer.role == 0);
  }

  TEST_CASE("dead and unknown states have no activity mark")
  {
    CHECK(GetPilotMarks(1, true, false, false, false, false, false).activity == 0);
    CHECK(GetPilotMarks(99, true, false, false, false, false, false).activity == 0);
  }

  TEST_CASE("a flying leader who also hosts gets the host mark")
  {
    const PilotMarks leader = GetPilotMarks(3, true, false, false, false, true, false);
    CHECK(leader.activity == 2);
    CHECK(leader.role == 5);
    const PilotMarks host = GetPilotMarks(3, true, false, false, false, true, true);
    CHECK(host.activity == 2);
    CHECK(host.role == 6);
  }

  TEST_CASE("old sightings keep the role and only the host keeps it in the lobby")
  {
    const PilotMarks observer = GetPilotMarks(4, true, false, false, true, true, false);
    CHECK(observer.activity == 0);
    CHECK(observer.role == 5);
    const PilotMarks leader = GetPilotMarks(3, true, false, true, false, true, false);
    CHECK(leader.activity == 0);
    CHECK(leader.role == 0);
    const PilotMarks host = GetPilotMarks(3, true, false, true, false, false, true);
    CHECK(host.activity == 0);
    CHECK(host.role == 6);
  }

  TEST_CASE("requests and drones get neither mark")
  {
    const PilotMarks asking = GetPilotMarks(2, true, true, false, false, false, true);
    CHECK(asking.activity == 0);
    CHECK(asking.role == 0);
    const PilotMarks drone = GetPilotMarks(3, false, false, false, false, true, true);
    CHECK(drone.activity == 0);
    CHECK(drone.role == 0);
  }

  TEST_CASE("both marks are on by default and can be switched off")
  {
    const PilotMarks off = GetPilotMarks(3, true, false, false, false, false, true, false);
    CHECK(off.activity == 0);
    CHECK(off.role == 0);
    CHECK(c_bPilotMarks);
    const PilotMarks host = GetPilotMarks(3, true, false, false, false, false, true);
    CHECK(host.activity == 2);
    CHECK(host.role == 6);
  }
}
