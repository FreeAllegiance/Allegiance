#include "hangarbuttons.h"
#include "doctest/doctest.h"

TEST_SUITE("Hangar buttons")
{
  TEST_CASE("only a real match with the count turned on starts in the hangar")
  {
    CHECK(UsesHangarStart(true, false, false, true));
    CHECK_FALSE(UsesHangarStart(false, false, false, true));
    CHECK_FALSE(UsesHangarStart(true, true, false, true));
    CHECK_FALSE(UsesHangarStart(true, false, true, true));
    CHECK_FALSE(UsesHangarStart(true, false, false, false));
  }

  TEST_CASE("Launch stays shut while the hangar shows 3, 2, 1")
  {
    for (int played = 0; played < 5; ++played)
    {
      CAPTURE(played);
      const float secondsLeft = GetSecondsToLaunch(true, (float)played);
      CHECK(GetVisibleHangarNumber(secondsLeft, true, true, false) == std::min(3, 5 - played));
      CHECK_FALSE(HangarLaunchOpen(secondsLeft));
    }
  }

  TEST_CASE("only the server allows a quarter of a second between clocks")
  {
    for (float secondsLeft : { 0.25f, 0.01f })
    {
      CAPTURE(secondsLeft);
      CHECK(GetVisibleHangarNumber(secondsLeft, true, true, false) == 1);
      CHECK_FALSE(HangarLaunchOpen(secondsLeft));
    }
  }

  TEST_CASE("at zero and after, the number goes away and Launch opens")
  {
    for (float secondsLeft : { GetSecondsToLaunch(true, 5.0f), GetSecondsToLaunch(true, 600.0f), -1.0f })
    {
      CAPTURE(secondsLeft);
      CHECK(GetVisibleHangarNumber(secondsLeft, true, true, false) == 0);
      CHECK(HangarLaunchOpen(secondsLeft));
    }
  }

  TEST_CASE("arriving late, leaving the hangar or covering it hides the count and keeps Launch shut")
  {
    CHECK(GetVisibleHangarNumber(2.0f, false, true, false) == 0);
    CHECK(GetVisibleHangarNumber(2.0f, true, false, false) == 0);
    CHECK(GetVisibleHangarNumber(2.0f, true, true, true) == 0);
    CHECK_FALSE(HangarLaunchOpen(2.0f));
  }

  TEST_CASE("without the count Launch opens at once and no number shows")
  {
    const float secondsLeft = GetSecondsToLaunch(false, 0.0f);
    CHECK(HangarLaunchOpen(secondsLeft));
    CHECK(GetVisibleHangarNumber(secondsLeft, true, true, false) == 0);
  }

  TEST_CASE("only Launch and the two launch buttons count as launch actions")
  {
    CHECK(IsHangarLaunchAction("launch"));
    CHECK(IsHangarLaunchAction("live.launch.1"));
    CHECK(IsHangarLaunchAction("live.launch.2"));
    CHECK_FALSE(IsHangarLaunchAction("live.launch.3"));
    CHECK_FALSE(IsHangarLaunchAction("door.2"));
    CHECK_FALSE(IsHangarLaunchAction("buy"));
    CHECK_FALSE(IsHangarLaunchAction("open.briefing"));
    CHECK_FALSE(IsHangarLaunchAction(""));
  }
}
