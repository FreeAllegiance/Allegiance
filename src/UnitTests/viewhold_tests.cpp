// Hold left Alt to point at the map while the mouse steers the ship.
#include "viewhold.h"
#include "doctest/doctest.h"

#include <initializer_list>

TEST_SUITE("View hold")
{
  TEST_CASE("pressing left Alt while steering borrows the pointer")
  {
    ViewHold state;
    CHECK(StepViewHold(state, true, true, true, false, false) == HoldStep::Borrow);
    CHECK(state.borrowed);
    CHECK_FALSE(state.waitUp);
  }

  TEST_CASE("the map keeps the pointer for the next ten frames without steering")
  {
    ViewHold state;
    StepViewHold(state, true, true, true, false, false);
    for (int frame = 0; frame < 10; ++frame)
    {
      CHECK(StepViewHold(state, true, false, true, false, false) == HoldStep::None);
      CHECK(state.borrowed);
    }
  }

  TEST_CASE("letting go without a choice restores steering once")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, true, false, false, false, false) == HoldStep::Restore);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
    CHECK(StepViewHold(state, true, true, false, false, false) == HoldStep::None);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
  }

  TEST_CASE("a choice stands until and after Alt comes up")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, true, false, true, true, false) == HoldStep::Keep);
    CHECK_FALSE(state.borrowed);
    CHECK(state.waitUp);
    for (int frame = 0; frame < 2; ++frame)
    {
      CHECK(StepViewHold(state, true, true, true, false, false) == HoldStep::None);
      CHECK_FALSE(state.borrowed);
      CHECK(state.waitUp);
    }
    CHECK(StepViewHold(state, true, true, false, false, false) == HoldStep::None);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
  }

  TEST_CASE("a choice on the frame Alt comes up wins")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, true, false, false, true, false) == HoldStep::Keep);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
  }

  TEST_CASE("losing permission restores steering and waits for Alt to come up")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, false, false, true, false, false) == HoldStep::Restore);
    CHECK_FALSE(state.borrowed);
    CHECK(state.waitUp);
    CHECK(StepViewHold(state, true, true, true, false, false) == HoldStep::None);
    CHECK_FALSE(state.borrowed);
    CHECK(StepViewHold(state, true, true, false, false, false) == HoldStep::None);
    CHECK_FALSE(state.waitUp);
  }

  TEST_CASE("a blocked press cannot borrow until a new press")
  {
    ViewHold state;
    SUBCASE("not allowed")
    {
      CHECK(StepViewHold(state, false, true, true, false, false) == HoldStep::None);
    }
    SUBCASE("not steering")
    {
      CHECK(StepViewHold(state, true, false, true, false, false) == HoldStep::None);
    }
    SUBCASE("busy")
    {
      CHECK(StepViewHold(state, true, true, true, false, true) == HoldStep::None);
    }
    CHECK_FALSE(state.borrowed);
    CHECK(state.waitUp);
    CHECK(StepViewHold(state, true, true, true, false, false) == HoldStep::None);
    CHECK_FALSE(state.borrowed);
    CHECK(state.waitUp);
    CHECK(StepViewHold(state, true, true, false, false, false) == HoldStep::None);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
    CHECK(StepViewHold(state, true, true, true, false, false) == HoldStep::Borrow);
  }

  TEST_CASE("letting go while busy restores steering once the pointer is free")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, true, false, true, false, true) == HoldStep::None);
    CHECK(state.borrowed);
    CHECK(StepViewHold(state, true, false, false, false, true) == HoldStep::None);
    CHECK(state.borrowed);
    CHECK(StepViewHold(state, true, false, false, false, false) == HoldStep::Restore);
    CHECK_FALSE(state.borrowed);
    CHECK_FALSE(state.waitUp);
    CHECK(StepViewHold(state, true, true, false, false, false) == HoldStep::None);
  }

  TEST_CASE("losing permission restores steering at once even while busy")
  {
    ViewHold state{ true, false };
    CHECK(StepViewHold(state, false, false, true, false, true) == HoldStep::Restore);
    CHECK_FALSE(state.borrowed);
    CHECK(state.waitUp);
  }

  TEST_CASE("off, every input leaves a fresh state alone")
  {
    for (bool allowed : { false, true })
      for (bool steering : { false, true })
        for (bool down : { false, true })
          for (bool chose : { false, true })
            for (bool busy : { false, true })
            {
              ViewHold state;
              CHECK(StepViewHold(state, allowed, steering, down, chose, busy, false) == HoldStep::None);
              CHECK_FALSE(state.borrowed);
              CHECK_FALSE(state.waitUp);
            }
  }
}
