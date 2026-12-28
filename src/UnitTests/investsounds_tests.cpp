// Investment sounds (item 30).
#include "investsounds.h"
#include "doctest/doctest.h"

TEST_SUITE("Investment sounds")
{
  TEST_CASE("investment sounds start on")
  {
    CHECK(c_bInvestSounds);
  }

  TEST_CASE("entering a new row ticks once")
  {
    CHECK(InvestTick(-1, 7, true, true));
    CHECK(InvestTick(6, 7, true, true));
    CHECK_FALSE(InvestTick(7, 7, true, true));
    CHECK_FALSE(InvestTick(7, 7, false, true));
    CHECK_FALSE(InvestTick(6, 7, false, true));
    CHECK_FALSE(InvestTick(7, -1, true, true));
  }

  TEST_CASE("only money spent makes the payment sound")
  {
    CHECK(InvestCoins(1, true));
    CHECK(InvestCoins(1330, true));
    CHECK_FALSE(InvestCoins(0, true));
    CHECK_FALSE(InvestCoins(-1, true));
  }

  TEST_CASE("a watched count must rise from a known count to finish")
  {
    CHECK(InvestFinished(2, 3, true, false));
    CHECK_FALSE(InvestFinished(3, 3, true, false));
    CHECK_FALSE(InvestFinished(3, 2, true, false));
    CHECK_FALSE(InvestFinished(-1, 1, true, false));
  }

  TEST_CASE("unwatched investments and research give no new finish")
  {
    CHECK_FALSE(InvestFinished(2, 3, false, false));
    CHECK_FALSE(InvestFinished(2, 3, true, true));
  }

  TEST_CASE("the wait cannot end before a constructor comes and goes")
  {
    ConstructorWatch watch;
    CHECK_FALSE(watch.IsOver(60.0f));
    CHECK_FALSE(watch.Follow(false));
    CHECK_FALSE(watch.Follow(false));
    CHECK_FALSE(watch.IsOver(60.0f));
    CHECK_FALSE(watch.Follow(true));
    CHECK_FALSE(watch.Follow(true));
    CHECK_FALSE(watch.IsOver(60.0f));
  }

  TEST_CASE("each constructor starts one wait when it goes")
  {
    ConstructorWatch watch;
    CHECK_FALSE(watch.Follow(true));
    CHECK(watch.Follow(false));
    CHECK_FALSE(watch.Follow(false));
    CHECK_FALSE(watch.IsOver(0.0f));
    CHECK(ConstructorWatch::c_wait == 2.0f);
    CHECK_FALSE(watch.IsOver(ConstructorWatch::c_wait));
    CHECK(watch.IsOver(ConstructorWatch::c_wait + 0.001f));

    CHECK_FALSE(watch.Follow(true));
    CHECK_FALSE(watch.IsOver(60.0f));
    CHECK(watch.Follow(false));
    CHECK_FALSE(watch.IsOver(0.0f));
    CHECK_FALSE(watch.Follow(false));
    CHECK(watch.IsOver(3.0f));
  }

  TEST_CASE("a paid base appears half a second after its constructor goes")
  {
    ConstructorWatch watch;
    CHECK_FALSE(watch.Follow(true));
    CHECK(watch.Follow(false));
    CHECK_FALSE(InvestFinished(1, 1, !watch.IsOver(0.0f), false));

    CHECK_FALSE(watch.Follow(false));
    CHECK(InvestFinished(1, 2, !watch.IsOver(0.5f), false));
    CHECK_FALSE(watch.Follow(false));
    CHECK_FALSE(InvestFinished(2, 2, !watch.IsOver(0.6f), false));
  }

  TEST_CASE("a base captured a minute after the constructor was destroyed stays silent")
  {
    ConstructorWatch watch;
    CHECK_FALSE(watch.Follow(true));
    CHECK(watch.Follow(false));
    CHECK_FALSE(watch.Follow(false));
    CHECK(watch.IsOver(60.0f));
    CHECK_FALSE(InvestFinished(1, 2, !watch.IsOver(60.0f), false));
  }

  using News = BaseArrival::News;

  TEST_CASE("an Outpost captured while the constructor flies stays silent when the constructor is destroyed")
  {
    BaseArrival base;
    CHECK(base.Follow(true, {}, 0.0f) == News::Wait);
    CHECK(base.Follow(true, { 7 }, 1.0f) == News::Wait);
    CHECK(base.Follow(false, { 7 }, 5.0f) == News::Wait);
    CHECK(base.Follow(false, { 7 }, 7.0f) == News::Wait);
    CHECK(base.Follow(false, { 7 }, 7.1f) == News::Over);
  }

  TEST_CASE("research upgrades Outposts while the constructor flies and our better base is ready")
  {
    BaseArrival base;
    CHECK(base.Follow(true, {}, 0.0f) == News::Wait);
    CHECK(base.Follow(false, {}, 1.0f) == News::Wait);
    // The panel includes bases of the better type in the ids.
    CHECK(base.Follow(false, { 9 }, 1.5f) == News::Ready);
  }

  TEST_CASE("after a capture in flight our own base is ready one second after the constructor goes")
  {
    BaseArrival base;
    CHECK(base.Follow(true, {}, 0.0f) == News::Wait);
    CHECK(base.Follow(true, { 7 }, 1.0f) == News::Wait);
    CHECK(base.Follow(false, { 7 }, 2.0f) == News::Wait);
    CHECK(base.Follow(false, { 7, 9 }, 3.0f) == News::Ready);
  }

  TEST_CASE("a new id as the constructor goes is ready once even if another base was lost")
  {
    BaseArrival base;
    CHECK(base.Follow(true, { 7 }, 0.0f) == News::Wait);
    CHECK(base.Follow(false, { 9 }, 1.0f) == News::Ready);
    CHECK(base.Follow(false, { 9 }, 1.1f) == News::Over);
    CHECK(base.Follow(false, { 9, 10 }, 1.2f) == News::Over);
    CHECK(base.Follow(true, { 9, 10 }, 2.0f) == News::Wait);
    CHECK(base.Follow(false, { 9, 10 }, 3.0f) == News::Wait);
    CHECK(base.Follow(false, { 9, 10, 11 }, 5.0f) == News::Ready);
  }

  TEST_CASE("the wait ends just past two seconds and only another constructor starts it again")
  {
    BaseArrival base;
    CHECK(BaseArrival::c_wait == 2.0f);
    CHECK(base.Follow(true, {}, 0.0f) == News::Wait);
    CHECK(base.Follow(false, {}, 10.0f) == News::Wait);
    CHECK(base.Follow(false, {}, 11.0f) == News::Wait);
    CHECK(base.Follow(false, {}, 12.0f) == News::Wait);
    CHECK(base.Follow(false, {}, 12.001f) == News::Over);
    CHECK(base.Follow(false, { 7 }, 13.0f) == News::Over);
    CHECK(base.Follow(true, { 7 }, 14.0f) == News::Wait);
    CHECK(base.Follow(false, { 7 }, 15.0f) == News::Wait);
    CHECK(base.Follow(false, { 7, 9 }, 16.0f) == News::Ready);
  }

  TEST_CASE("without a constructor the first ids count and the wait has no time limit")
  {
    BaseArrival base;
    CHECK(base.Follow(false, { 3, 7 }, 1.0f) == News::Wait);
    CHECK(base.Follow(false, { 7, 3, 7 }, 2.0f) == News::Wait);
    CHECK(base.Follow(false, { 3 }, 60.0f) == News::Wait);
    CHECK(base.Follow(false, { 7, 3 }, 90.0f) == News::Wait);
    CHECK(base.Follow(false, { 9, 9 }, 100.0f) == News::Ready);
    CHECK(base.Follow(false, { 10 }, 101.0f) == News::Over);
  }

  TEST_CASE("only the last ids in flight count despite losses, duplicates and changes of order")
  {
    BaseArrival base;
    CHECK(base.Follow(true, { 1, 3 }, 0.0f) == News::Wait);
    CHECK(base.Follow(true, { 3, 7, 7 }, 1.0f) == News::Wait);
    CHECK(base.Follow(false, { 7, 3 }, 2.0f) == News::Wait);
    CHECK(base.Follow(false, { 3 }, 2.5f) == News::Wait);
    CHECK(base.Follow(false, { 3, 7, 3, 7 }, 3.0f) == News::Wait);
    CHECK(base.Follow(false, { 1, 7 }, 3.5f) == News::Ready);
  }

  TEST_CASE("only a finish gives a voice")
  {
    CHECK(InvestVoice(true, true));
    CHECK_FALSE(InvestVoice(false, true));
  }

  TEST_CASE("either switch silences all three sounds")
  {
    CHECK_FALSE(InvestTick(6, 7, true, false, true));
    CHECK_FALSE(InvestCoins(1, false, true));
    CHECK_FALSE(InvestVoice(true, false, true));

    CHECK_FALSE(InvestTick(6, 7, true, true, false));
    CHECK_FALSE(InvestCoins(1, true, false));
    CHECK_FALSE(InvestVoice(true, true, false));
  }
}
