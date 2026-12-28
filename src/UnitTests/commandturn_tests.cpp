// The map of the command view (F3) that turns and tilts with the middle mouse button (src/Inc/commandturn.h).
#include "commandturn.h"
#include "doctest/doctest.h"

namespace
{
  const float c_pi = 3.14159265f;
  const float c_tilt34 = c_pi / 4.0f;

  void CheckDirection(const CommandDirection& direction, float x, float y, float z)
  {
    CHECK(direction.x == doctest::Approx(x).epsilon(0.001));
    CHECK(direction.y == doctest::Approx(y).epsilon(0.001));
    CHECK(direction.z == doctest::Approx(z).epsilon(0.001));
  }

  // The two are at a right angle and one long, or the camera would show the map askew
  void CheckSquare(const CommandTurn& turn, float tilt)
  {
    const CommandDirection f = turn.GetForward(tilt), u = turn.GetUp(tilt);
    CHECK(std::abs(f.x * u.x + f.y * u.y + f.z * u.z) < 0.001f);
    CHECK(f.x * f.x + f.y * f.y + f.z * f.z == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(u.x * u.x + u.y * u.y + u.z * u.z == doctest::Approx(1.0f).epsilon(0.001));
  }
}

TEST_SUITE("Turning the map of the command view")
{
  TEST_CASE("it starts as the two old views did")
  {
    const CommandTurn turn;
    const float half = std::sqrt(2.0f) / 2.0f;
    CheckDirection(turn.GetForward(c_tilt34), 0.0f, half, -half);
    CheckDirection(turn.GetUp(c_tilt34), 0.0f, half, half);
    CheckDirection(turn.GetForward(0.0f), 0.0f, 0.0f, -1.0f);
    CheckDirection(turn.GetUp(0.0f), 0.0f, 1.0f, 0.0f);
  }

  TEST_CASE("half a window to the side is a quarter turn, and the map follows the hand")
  {
    CommandTurn turn;
    turn.Move(c_tilt34, 0.5f, 0.0f);
    // the camera went to the left, so it looks to the right
    CHECK(turn.GetForward(c_tilt34).x > 0.7f);
    CHECK(turn.GetForward(c_tilt34).y == doctest::Approx(0.0f).epsilon(0.001));
    CheckSquare(turn, c_tilt34);
    turn.Move(c_tilt34, -0.5f, 0.0f);
    CHECK(turn.GetForward(c_tilt34).y > 0.7f);
  }

  TEST_CASE("it tilts from straight down to straight up from under it, and no further")
  {
    CommandTurn turn;
    turn.Move(c_tilt34, 0.0f, 0.25f);
    CheckDirection(turn.GetForward(c_tilt34), 0.0f, 1.0f, 0.0f);    // along the plane
    turn.Move(c_tilt34, 0.0f, 5.0f);
    CheckDirection(turn.GetForward(c_tilt34), 0.0f, 0.0f, 1.0f);
    CheckSquare(turn, c_tilt34);
    turn.Move(c_tilt34, 0.0f, -5.0f);
    CheckDirection(turn.GetForward(c_tilt34), 0.0f, 0.0f, -1.0f);
    // it comes back at once, however far the mouse went beyond the end
    turn.Move(c_tilt34, 0.0f, 0.25f);
    CHECK(turn.GetForward(c_tilt34).y > 0.7f);
  }

  TEST_CASE("many turns, and back to the start")
  {
    CommandTurn turn;
    for (int i = 0; i < 1000; i++)
      turn.Move(c_tilt34, 0.37f, i % 2 ? 0.1f : -0.1f);
    CheckSquare(turn, c_tilt34);
    turn.Reset();
    CheckDirection(turn.GetUp(0.0f), 0.0f, 1.0f, 0.0f);
  }
}
