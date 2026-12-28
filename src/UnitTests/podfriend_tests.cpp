// Calling for help from an escape pod and finding the nearest rescue pilot.
#include "podfriend.h"
#include "doctest/doctest.h"

#include <limits>

TEST_SUITE("Escape pod rescue")
{
  const PodFriend reyes = { 7, 1900, 140, true, true, true, true };
  const float infinity = std::numeric_limits<float>::infinity();
  const float invalid = std::numeric_limits<float>::quiet_NaN();

  TEST_CASE("Reyes is closer than pilot 3 and an empty list has no pilot")
  {
    const PodFriend farther = { 3, 2000, 140, true, true, true, true };
    CHECK(IsPodFriend(reyes));
    CHECK(NearestPodFriend({ farther, reyes }) == 7);
    CHECK(NearestPodFriend({ reyes, farther }) == 7);
    CHECK(NearestPodFriend({}) == -1);
  }

  TEST_CASE("only a friendly pilot in sight here who can rescue counts")
  {
    PodFriend ship = reyes;
    SUBCASE("no pilot") { ship.pilot = false; }
    SUBCASE("not friendly") { ship.friendly = false; }
    SUBCASE("out of sight here") { ship.visibleHere = false; }
    SUBCASE("cannot rescue") { ship.rescues = false; }
    SUBCASE("negative id") { ship.id = -2; }
    SUBCASE("negative range") { ship.metres = -1; }
    SUBCASE("infinite range") { ship.metres = infinity; }
    SUBCASE("unknown range") { ship.metres = invalid; }

    const PodFriend farther = { 3, 2000, 140, true, true, true, true };
    CHECK_FALSE(IsPodFriend(ship));
    CHECK(NearestPodFriend({ ship }) == -1);
    CHECK(NearestPodFriend({ ship, farther }) == 3);
  }

  TEST_CASE("zero is a valid id and range")
  {
    const PodFriend here = { 0, 0, 140, true, true, true, true };
    CHECK(IsPodFriend(here));
    CHECK(NearestPodFriend({ reyes, here }) == 0);
  }

  TEST_CASE("at the same range the lower id wins in either order")
  {
    const PodFriend other = { 3, 1900, 140, true, true, true, true };
    CHECK(NearestPodFriend({ reyes, other }) == 3);
    CHECK(NearestPodFriend({ other, reyes }) == 3);
  }

  TEST_CASE("distance rounds half a metre up and separates thousands")
  {
    CHECK(PodDistance(1899.5f) == "1,900 m");
    CHECK(PodDistance(0) == "0 m");
    CHECK(PodDistance(999.4f) == "999 m");
    CHECK(PodDistance(1234567) == "1,234,567 m");
    CHECK(PodDistance(-1) == "");
  }

  TEST_CASE("travel time rounds up to whole seconds")
  {
    CHECK(PodTravel(1900, 140) == "14 seconds");
    CHECK(PodTravel(1, 140) == "1 second");
    CHECK(PodTravel(0, 140) == "0 seconds");
    CHECK(PodTravel(280, 140) == "2 seconds");
    CHECK(PodTravel(-1, 140) == "");
    CHECK(PodTravel(infinity, 140) == "");
    CHECK(PodTravel(invalid, 140) == "");
  }

  TEST_CASE("an unusable speed hides the time but keeps the pilot")
  {
    PodFriend ship = reyes;
    SUBCASE("stopped") { ship.speed = 0; }
    SUBCASE("negative speed") { ship.speed = -1; }
    SUBCASE("infinite speed") { ship.speed = infinity; }
    SUBCASE("unknown speed") { ship.speed = invalid; }

    CHECK(PodTravel(ship.metres, ship.speed) == "");
    CHECK(IsPodFriend(ship));
    CHECK(NearestPodFriend({ ship }) == 7);
  }

  TEST_CASE("a live pod with a pointer and connection can call at once and every ten seconds")
  {
    CHECK(c_podCallInterval == 10.0f);
    CHECK(CanCallPod(true, true, true, c_podCallInterval));
    CHECK(CanCallPod(true, true, true, 20));
    CHECK_FALSE(CanCallPod(true, true, true, 9.99f));
    CHECK_FALSE(CanCallPod(true, true, true, -1));
    CHECK_FALSE(CanCallPod(false, true, true, 20));
    CHECK_FALSE(CanCallPod(true, false, true, 20));
    CHECK_FALSE(CanCallPod(true, true, false, 20));
  }
}
