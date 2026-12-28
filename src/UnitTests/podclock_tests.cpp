#include "podclock.h"
#include "doctest/doctest.h"

#include <limits>

TEST_SUITE("Pod clock and map")
{
  TEST_CASE("the clock shows the fraction and time left")
  {
    const PodClock clock = GetPodClock(0.625f, 208.0f);
    CHECK(clock.seconds == 130);
    CHECK(clock.text == "2:10");
    CHECK(clock.fraction == 0.625f);
  }

  TEST_CASE("part of a second rounds up and a whole minute stays a minute")
  {
    const PodClock last = GetPodClock(0.001f, 100.0f);
    CHECK(last.seconds == 1);
    CHECK(last.text == "0:01");

    const PodClock minute = GetPodClock(0.5f, 120.0f);
    CHECK(minute.seconds == 60);
    CHECK(minute.text == "1:00");
  }

  TEST_CASE("endurance stays between empty and full")
  {
    const PodClock empty = GetPodClock(-1.0f, 100.0f);
    CHECK(empty.seconds == 0);
    CHECK(empty.text == "0:00");
    CHECK(empty.fraction == 0.0f);

    const PodClock full = GetPodClock(2.0f, 100.0f);
    CHECK(full.seconds == 100);
    CHECK(full.text == "1:40");
    CHECK(full.fraction == 1.0f);
  }

  TEST_CASE("a nonpositive lifetime or a nonfinite input leaves no time")
  {
    const float infinity = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (const PodClock& clock : { GetPodClock(1.0f, 0.0f), GetPodClock(1.0f, -10.0f),
                                   GetPodClock(infinity, 100.0f), GetPodClock(1.0f, infinity),
                                   GetPodClock(nan, 100.0f), GetPodClock(1.0f, nan) })
    {
      CHECK(clock.seconds == 0);
      CHECK(clock.text == "0:00");
      CHECK(clock.fraction == 0.0f);
    }
  }

  TEST_CASE("the pod cockpit shows by default in flight in a pod")
  {
    CHECK(ShowPodCockpit(true, true));
    CHECK(ShowPodCockpit(true, true, true));
    CHECK_FALSE(ShowPodCockpit(false, true, true));
    CHECK_FALSE(ShowPodCockpit(true, false, true));
    CHECK_FALSE(ShowPodCockpit(true, true, false));
  }

  TEST_CASE("the map needs the cockpit, the pointer and a pilot still in the pod")
  {
    CHECK(OpenPodMap(true, true, true));
    CHECK_FALSE(OpenPodMap(false, true, true));
    CHECK_FALSE(OpenPodMap(true, false, true));
    CHECK_FALSE(OpenPodMap(true, true, false));
  }
}
