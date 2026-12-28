// Who may call for help, who hears it and which calls the client keeps.
#include "podcallrules.h"
#include "doctest/doctest.h"

#include <limits>

namespace {
  const float c_nan = std::numeric_limits<float>::quiet_NaN();
  const PodCaller c_caller{ true, true, true, true, 130.0f, -1.0f };

  void CheckFirst(HeardPodCalls& calls, float now, unsigned int expectedSerial, int expectedCaller, float expectedLeft) {
    unsigned int serial = 0;
    int caller = -1;
    float secondsLeft = 0;
    REQUIRE(calls.First(now, serial, caller, secondsLeft));
    CHECK(serial == expectedSerial);
    CHECK(caller == expectedCaller);
    CHECK(secondsLeft == doctest::Approx(expectedLeft));
  }
}

TEST_SUITE("A pod calls for help") {
  TEST_CASE("Only a lone pod in space in a running match may call") {
    CHECK(MayCallPodHelp(c_caller));
    for (auto field : { &PodCaller::inMatch, &PodCaller::inPod, &PodCaller::inSpace, &PodCaller::alone }) {
      PodCaller caller = c_caller;
      caller.*field = false;
      CHECK_FALSE(MayCallPodHelp(caller));
    }
  }

  TEST_CASE("Even half a second left is enough, but zero, negative time and NaN are not") {
    PodCaller caller = c_caller;
    for (float seconds : { 0.0f, -1.0f, c_nan }) {
      caller.secondsLeft = seconds;
      CHECK_FALSE(MayCallPodHelp(caller));
    }
    caller.secondsLeft = 0.5f;
    CHECK(MayCallPodHelp(caller));
  }

  TEST_CASE("The first call is free and the next must wait ten seconds") {
    PodCaller caller = c_caller;
    for (float seconds : { 0.0f, 9.0f, 9.99f }) {
      caller.sinceLast = seconds;
      CHECK_FALSE(MayCallPodHelp(caller));
    }
    for (float seconds : { -1.0f, 10.0f, 60.0f }) {
      caller.sinceLast = seconds;
      CHECK(MayCallPodHelp(caller));
    }
  }

  TEST_CASE("Only another friendly human who can rescue hears it, alone in the same sector with both ships in sight") {
    const PodHearer rescuer{ true, false, true, true, true, true, true, true };
    CHECK(HearsPodCall(rescuer));
    PodHearer self = rescuer;
    self.sameShip = true;
    CHECK_FALSE(HearsPodCall(self));
    for (auto field : { &PodHearer::human, &PodHearer::friendly, &PodHearer::sameSector, &PodHearer::seesPod,
                        &PodHearer::seenByPod, &PodHearer::canRescue, &PodHearer::alone }) {
      PodHearer hearer = rescuer;
      hearer.*field = false;
      CHECK_FALSE(HearsPodCall(hearer));
    }
  }

  TEST_CASE("Bad calls leave nothing behind, and an hour is allowed") {
    HeardPodCalls calls;
    CHECK_FALSE(calls.Add(0, 7, 130, 100));
    CHECK(calls.Count() == 0);
    CHECK_FALSE(calls.Add(1, -1, 130, 100));
    CHECK(calls.Count() == 0);
    for (float seconds : { 0.0f, -5.0f, c_nan, 3601.0f }) {
      CHECK_FALSE(calls.Add(1, 7, seconds, 100));
      CHECK(calls.Count() == 0);
    }
    REQUIRE(calls.Add(1, 7, 3600, 100));
    CHECK(calls.Count() == 1);
    CheckFirst(calls, 100, 1, 7, 3600);
  }

  TEST_CASE("The first call stays first and its time counts down") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(20, 7, 130, 100));
    REQUIRE(calls.Add(10, 3, 40, 105));
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 110, 20, 7, 120);
  }

  TEST_CASE("PutLast gives each caller a turn and keeps the time left") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 130, 100));
    REQUIRE(calls.Add(2, 8, 90, 105));
    REQUIRE(calls.Add(3, 9, 60, 110));
    CheckFirst(calls, 110, 1, 7, 120);
    calls.PutLast(1);
    CheckFirst(calls, 115, 2, 8, 80);
    calls.PutLast(2);
    CheckFirst(calls, 120, 3, 9, 50);
    calls.PutLast(3);
    CheckFirst(calls, 125, 1, 7, 105);
    CHECK(calls.Count() == 3);
  }

  TEST_CASE("PutLast leaves the calls alone for an unknown serial") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 130, 100));
    REQUIRE(calls.Add(2, 8, 90, 100));
    calls.PutLast(99);
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 110, 1, 7, 120);
    calls.End(1);
    CheckFirst(calls, 110, 2, 8, 80);
  }

  TEST_CASE("PutLast keeps a lone call first") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 130, 100));
    calls.PutLast(1);
    CHECK(calls.Count() == 1);
    CheckFirst(calls, 110, 1, 7, 120);
  }

  TEST_CASE("A call put last still expires on time") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 10, 100));
    REQUIRE(calls.Add(2, 8, 20, 100));
    calls.PutLast(1);
    CheckFirst(calls, 109, 2, 8, 11);
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 110, 2, 8, 10);
    CHECK(calls.Count() == 1);
  }

  TEST_CASE("A repeat replaces the old call and goes to the end") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 130, 100));
    REQUIRE(calls.Add(2, 7, 100, 110));
    CHECK(calls.Count() == 1);
    CheckFirst(calls, 110, 2, 7, 100);
    REQUIRE(calls.Add(3, 8, 60, 115));
    REQUIRE(calls.Add(4, 7, 80, 120));
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 120, 3, 8, 55);
    calls.End(3);
    CheckFirst(calls, 125, 4, 7, 75);
  }

  TEST_CASE("Taking another caller's serial is refused and leaves both calls alone") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 130, 100));
    REQUIRE(calls.Add(2, 8, 90, 100));
    CHECK_FALSE(calls.Add(1, 8, 60, 110));
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 110, 1, 7, 120);
    calls.End(1);
    CheckFirst(calls, 110, 2, 8, 80);
  }

  TEST_CASE("End uses the serial, Forget uses the caller and Clear removes all") {
    HeardPodCalls calls;
    for (int i = 1; i <= 4; ++i)
      REQUIRE(calls.Add(i, i + 10, 130, 100));
    calls.End(99);
    CHECK(calls.Count() == 4);
    CheckFirst(calls, 100, 1, 11, 130);
    calls.End(2);
    CHECK(calls.Count() == 3);
    CheckFirst(calls, 100, 1, 11, 130);
    calls.Forget(11);
    CHECK(calls.Count() == 2);
    CheckFirst(calls, 100, 3, 13, 130);
    calls.Clear();
    CHECK(calls.Count() == 0);
  }

  TEST_CASE("First drops expired calls at the exact end and leaves the outputs alone when empty") {
    HeardPodCalls calls;
    REQUIRE(calls.Add(1, 7, 10, 100));
    REQUIRE(calls.Add(2, 8, 20, 100));
    REQUIRE(calls.Add(3, 9, 5, 100));
    CheckFirst(calls, 110, 2, 8, 10);
    CHECK(calls.Count() == 1);
    unsigned int serial = 42;
    int caller = 17;
    float secondsLeft = 33;
    CHECK_FALSE(calls.First(120, serial, caller, secondsLeft));
    CHECK(calls.Count() == 0);
    CHECK(serial == 42);
    CHECK(caller == 17);
    CHECK(secondsLeft == 33);
  }

  TEST_CASE("A hundred callers stay in order, with room for a repeat but no new caller") {
    HeardPodCalls calls;
    for (int i = 1; i <= 100; ++i)
      REQUIRE(calls.Add(200 - i, i, 130, 100));
    CHECK(calls.Count() == 100);
    CHECK_FALSE(calls.Add(201, 101, 130, 110));
    CHECK(calls.Count() == 100);

    SUBCASE("All hundred are still there") {
      for (int i = 1; i <= 100; ++i) {
        CheckFirst(calls, 110, 200 - i, i, 120);
        calls.End(200 - i);
      }
      CHECK(calls.Count() == 0);
    }

    SUBCASE("The first caller calls again") {
      REQUIRE(calls.Add(202, 1, 90, 110));
      CHECK(calls.Count() == 100);
      for (int i = 2; i <= 100; ++i) {
        CheckFirst(calls, 110, 200 - i, i, 120);
        calls.End(200 - i);
      }
      CheckFirst(calls, 110, 202, 1, 90);
    }
  }
}
