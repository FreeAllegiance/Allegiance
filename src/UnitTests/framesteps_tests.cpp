// What must look the same however many frames a second there are: the smoke behind engines and missiles, and the outside view behind the
// ship. The rules are in src/Inc/framesteps.h.
#include "framesteps.h"
#include "doctest/doctest.h"

#include <cmath>
#include <vector>

namespace
{
  // The game's clock: whole milliseconds
  float Clock(double seconds)
  {
    return (float)(std::floor(seconds * 1000) / 1000);
  }

  // How often the smoke's clock moves in ten seconds
  int CountSteps(double framesASecond, double from = 100)
  {
    SmokeSteps steps;
    float last = steps.GetTime(Clock(from));
    int count = 0;
    for (int frame = 1; frame <= framesASecond * 10; frame++) {
      const float shown = steps.GetTime(Clock(from + frame / framesASecond));
      if (shown != last)
        count++;
      last = shown;
    }
    return count;
  }

  struct Sample
  {
    double time;
  };

  // The last frames before now, as the game keeps them: the newest is at this place in the ring
  std::vector<Sample> MakeRing(int count, int newest, double now, double secondsAFrame)
  {
    std::vector<Sample> ring(count);
    for (int back = 0; back < count; back++)
      ring[(newest + count - back) % count].time = now - back * secondsAFrame;
    return ring;
  }
}

TEST_CASE("Smoke is added in every frame up to 160 frames a second, and not more often above that")
{
  CHECK(CountSteps(30) == 300);
  CHECK(CountSteps(60) == 600);
  CHECK(CountSteps(144) == 1440);
  for (double fps : { 162.0, 200.0, 240.0, 396.0, 750.0, 1500.0 }) {
    CAPTURE(fps);
    CHECK(CountSteps(fps) >= 1540);
    CHECK(CountSteps(fps) <= 1610);
  }
  // hours after the start, when the clock is less exact
  CHECK(CountSteps(750, 20000) >= 1540);
  CHECK(CountSteps(750, 20000) <= 1610);
}

TEST_CASE("The smoke's clock is never more than a step behind")
{
  SmokeSteps steps;
  for (int frame = 0; frame < 5000; frame++) {
    const float now = Clock(50 + frame / 750.0);
    const float shown = steps.GetTime(now);
    CHECK(shown <= now);
    CHECK(now - shown < SmokeSteps::c_secondsStep + 0.002f);
  }
}

TEST_CASE("After a long frame the smoke's clock doesn't make up for the steps that it missed")
{
  SmokeSteps steps;
  steps.GetTime(10);
  float last = steps.GetTime(15);
  CHECK(last == 15);
  int count = 0;
  for (int frame = 1; frame <= 75; frame++) {   // a tenth of a second
    const float shown = steps.GetTime(Clock(15 + frame / 750.0));
    if (shown != last)
      count++;
    last = shown;
  }
  CHECK(count >= 15);
  CHECK(count <= 17);
}

TEST_CASE("The smoke's clock follows a clock that was set back")
{
  SmokeSteps steps;
  steps.GetTime(10);
  CHECK(steps.GetTime(3) == 3);
  CHECK(steps.GetTime(3.02f) == 3.02f);
}

TEST_CASE("The outside view finds the turn it follows at every place in the ring")
{
  const int count = 4092;
  for (double secondsAFrame : { 1 / 60.0, 1 / 160.0, 1 / 750.0, 1 / 2000.0 })
    for (float delay : { 0.05f, 0.2f, 0.383f })
      for (int newest : { 0, 1, 2, 10, 100, 2000, count - 1 }) {
        const std::vector<Sample> ring = MakeRing(count, newest, 1000, secondsAFrame);
        const int index = FindOlderSample(ring.data(), count, newest, delay);
        CAPTURE(secondsAFrame); CAPTURE(delay); CAPTURE(newest);
        const double age = 1000 - ring[index].time;
        CHECK(age >= delay - 1e-6);
        CHECK(age < delay + secondsAFrame + 1e-6);
      }
}

TEST_CASE("The outside view stops at the oldest frame if there are too few")
{
  const int count = 8;
  for (int newest = 0; newest < count; newest++) {
    const std::vector<Sample> ring = MakeRing(count, newest, 1000, 0.001);
    CHECK(FindOlderSample(ring.data(), count, newest, 0.05f) == (newest + 1) % count);
  }
}

TEST_CASE("Two frames in the same millisecond don't lose the outside view")
{
  CHECK(GetSamplePart(0.001f, 0.004f) == doctest::Approx(0.75f));
  CHECK(GetSamplePart(0, 0.004f) == 1);
  CHECK(GetSamplePart(-0.05f, 0.001f) == 1);
  CHECK(GetSamplePart(-0.05f, 0) == 1);
  CHECK(GetSamplePart(0, 0) == 1);
}
