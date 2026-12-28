// How names fade and move from one line to another at their markers.
#include "steadynames.h"
#include "doctest/doctest.h"

TEST_SUITE("Steady names")
{
  TEST_CASE("a name fades in and stops at full strength")
  {
    float alpha = NameAlpha(0, true, 0.05f);
    CHECK(alpha == doctest::Approx(0.25f));
    alpha = NameAlpha(alpha, true, 0.15f);
    CHECK(alpha == doctest::Approx(1));
    CHECK(NameAlpha(alpha, true, 1) == doctest::Approx(1));
  }

  TEST_CASE("a name can fade back in before it fades all the way out")
  {
    float alpha = NameAlpha(1, false, 0.1f);
    CHECK(alpha == doctest::Approx(0.5f));
    alpha = NameAlpha(alpha, true, 0.05f);
    CHECK(alpha == doctest::Approx(0.75f));
    CHECK(NameAlpha(alpha, false, 1) == doctest::Approx(0));
  }

  TEST_CASE("with zero or negative time a name already there neither fades nor moves")
  {
    const NameMotion before = { 10, 20, 0.5f, true };
    for (float seconds : { 0.0f, -0.05f })
    {
      for (bool wanted : { true, false })
      {
        CHECK(NameAlpha(before.alpha, wanted, seconds) == doctest::Approx(before.alpha));
        const NameMotion name = StepName(before, 90, 50, 20, seconds, wanted);
        CHECK(name.started);
        CHECK(name.alpha == doctest::Approx(before.alpha));
        CHECK(name.x == doctest::Approx(10));
        CHECK(name.y == doctest::Approx(20));
      }
    }
  }

  TEST_CASE("a name starts where it is wanted and fades in there")
  {
    const NameMotion name = StepName({}, 40, -20, 20, 0.01f, true);
    CHECK(name.started);
    CHECK(name.x == doctest::Approx(40));
    CHECK(name.y == doctest::Approx(-20));
    CHECK(name.alpha == doctest::Approx(0.05f));
  }

  TEST_CASE("a name starts even at zero time and glides a line at a time on each axis")
  {
    NameMotion name = StepName({}, 0, 0, 30, 0, true);
    CHECK(name.started);
    CHECK(name.alpha == doctest::Approx(0));
    name = StepName(name, 30, -60, 30, 0.05f, true);
    CHECK(name.x == doctest::Approx(10));
    CHECK(name.y == doctest::Approx(-10));
    CHECK(name.alpha == doctest::Approx(0.25f));
    name = StepName(name, 30, -60, 30, c_secondsNameGlide, true);
    CHECK(name.x == doctest::Approx(30));
    CHECK(name.y == doctest::Approx(-40));
    CHECK(name.alpha == doctest::Approx(1));
    name = StepName(name, 30, -60, 30, 0.1f, true);
    CHECK(name.x == doctest::Approx(30));
    CHECK(name.y == doctest::Approx(-60));
  }

  TEST_CASE("a name follows its marker and is independent of another name")
  {
    float xMarker = 100;
    NameMotion name = StepName({}, 110 - xMarker, 20, 20, c_secondsNameFade, true);
    const float xBefore = xMarker + name.x;
    NameMotion other = StepName({}, -40, 60, 20, c_secondsNameFade, true);
    other = StepName(other, -80, 20, 20, 0.075f, true);
    CHECK(other.x == doctest::Approx(-50));
    CHECK(other.y == doctest::Approx(50));

    xMarker += 80;
    name = StepName(name, 190 - xMarker, 20, 20, 0.05f, true);
    CHECK(name.x == doctest::Approx(10));
    CHECK(name.y == doctest::Approx(20));
    CHECK(xMarker + name.x == doctest::Approx(xBefore + 80));
  }

  TEST_CASE("a name fades out where it was and starts again at the new place")
  {
    NameMotion name = { 10, 20, 1, true };
    name = StepName(name, 90, 50, 20, 0.1f, false);
    CHECK(name.started);
    CHECK(name.alpha == doctest::Approx(0.5f));
    CHECK(name.x == doctest::Approx(10));
    CHECK(name.y == doctest::Approx(20));
    name = StepName(name, 90, 50, 20, 0.1f, false);
    CHECK(name.alpha == doctest::Approx(0));
    CHECK_FALSE(name.started);
    CHECK(name.x == doctest::Approx(10));
    CHECK(name.y == doctest::Approx(20));
    name = StepName(name, 90, 50, 20, 0, true);
    CHECK(name.started);
    CHECK(name.x == doctest::Approx(90));
    CHECK(name.y == doctest::Approx(50));
    CHECK(name.alpha == doctest::Approx(0));
  }

  TEST_CASE("a short move stops at its goal while a longer one goes only half a line")
  {
    const NameMotion name = StepName({ 0, 0, 1, true }, 3, 40, 20, 0.075f, true);
    CHECK(name.x == doctest::Approx(3));
    CHECK(name.y == doctest::Approx(10));
  }
}
