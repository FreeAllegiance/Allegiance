// The ship chosen for an order waits for the sector map to stand still.
#include <initializer_list>
#include "orderpick.h"
#include "doctest/doctest.h"

TEST_SUITE("Order pick")
{
  TEST_CASE("without an order no frame picks a ship")
  {
    for (bool map : {true, false})
    {
      for (bool still : {true, false})
      {
        OrderPick pick;
        CHECK_FALSE(pick.IsWaiting());
        CHECK(pick.Take(map, still) == -1);
        CHECK_FALSE(pick.IsWaiting());
      }
    }
  }

  TEST_CASE("a still map picks ship zero once")
  {
    OrderPick pick;
    pick.Start(0);
    CHECK(pick.IsWaiting());
    CHECK(pick.Take(true, true) == 0);
    CHECK_FALSE(pick.IsWaiting());
    CHECK(pick.Take(true, true) == -1);
  }

  TEST_CASE("a second order replaces the first ship")
  {
    OrderPick pick;
    pick.Start(7);
    pick.Start(31);
    CHECK(pick.IsWaiting());
    CHECK(pick.Take(true, true) == 31);
    CHECK_FALSE(pick.IsWaiting());
    CHECK(pick.Take(true, true) == -1);
  }

  TEST_CASE("leaving the map forgets the ship whether the picture is still or moving")
  {
    for (bool still : {true, false})
    {
      OrderPick pick;
      pick.Start(7);
      CHECK(pick.Take(false, still) == -1);
      CHECK_FALSE(pick.IsWaiting());
      CHECK(pick.Take(true, true) == -1);
    }
  }

  TEST_CASE("an order from Teams waits two frames while the map and ship pictures change places")
  {
    OrderPick pick;
    pick.Start(7);
    CHECK(pick.IsWaiting());
    CHECK(pick.Take(true, false) == -1);
    CHECK(pick.IsWaiting());
    CHECK(pick.Take(true, false) == -1);
    CHECK(pick.IsWaiting());
    CHECK(pick.Take(true, true) == 7);
    CHECK_FALSE(pick.IsWaiting());
    CHECK(pick.Take(true, true) == -1);
  }
}
