#include "hudstarts.h"
#include "doctest/doctest.h"

TEST_SUITE("Starting looks for Your screen")
{
  const HudStartValues commander = { 6, 75, 70, { 10, 10, 10, 10, 10, 100, 100, 10, 0, 10, 10 } };

  TEST_CASE("Pilot starts with all grounds at 100")
  {
    const HudStartValues start = GetHudStart(HudStart::Pilot);
    CHECK(start.style == 6);
    CHECK(start.size == 100);
    CHECK(start.bars == 100);
    CHECK(start.grounds == std::vector<int>(11, 100));
  }

  TEST_CASE("Commander starts with smaller frames and bars and a ground for each part")
  {
    const HudStartValues start = GetHudStart(HudStart::Commander);
    CHECK(start.style == commander.style);
    CHECK(start.size == commander.size);
    CHECK(start.bars == commander.bars);
    CHECK(start.grounds == commander.grounds);
  }

  TEST_CASE("Classic starts with all grounds at 0")
  {
    const HudStartValues start = GetHudStart(HudStart::Classic);
    CHECK(start.style == 0);
    CHECK(start.size == 100);
    CHECK(start.bars == 100);
    CHECK(start.grounds == std::vector<int>(11, 0));
  }

  TEST_CASE("when disabled no starting look matches even its own values")
  {
    for (HudStart look : { HudStart::Pilot, HudStart::Commander, HudStart::Classic }) {
      const HudStartValues start = GetHudStart(look, false);
      CHECK(start.style == -1);
      CHECK(start.size == 0);
      CHECK(start.bars == 0);
      CHECK(start.grounds.empty());
      CHECK_FALSE(MatchesHudStart(start, -1, {}, 0, {}));
      CHECK_FALSE(MatchesHudStart(start, -1, { 0 }, 0, {}));
    }
  }

  TEST_CASE("Commander matches two frames at 75 or no frames")
  {
    CHECK(MatchesHudStart(commander, 6, { 75, 75 }, 70, commander.grounds));
    CHECK(MatchesHudStart(commander, 6, {}, 70, commander.grounds));
  }

  TEST_CASE("one changed value or a missing ground breaks the match")
  {
    CHECK_FALSE(MatchesHudStart(commander, 6, { 76 }, 70, commander.grounds));
    CHECK_FALSE(MatchesHudStart(commander, 6, { 75, 76 }, 70, commander.grounds));
    CHECK_FALSE(MatchesHudStart(commander, 0, { 75, 75 }, 70, commander.grounds));
    CHECK_FALSE(MatchesHudStart(commander, 6, { 75, 75 }, 71, commander.grounds));

    std::vector<int> grounds = commander.grounds;
    grounds.back() = 11;
    CHECK_FALSE(MatchesHudStart(commander, 6, { 75, 75 }, 70, grounds));
    grounds.pop_back();
    CHECK_FALSE(MatchesHudStart(commander, 6, { 75, 75 }, 70, grounds));
  }
}
