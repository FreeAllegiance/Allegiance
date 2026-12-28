// Kill bonus amount: the bonus cash for docking with cash that players dropped (GetKillBonusCash, src/FedSrv/serverrules.h,
// called by CFSPlayer::AddKillBonus). The numbers are those tools/kill-bonus-test.ps1 checks in a real game.
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

namespace
{

// A ship's kill bonus for this kill count, worked out as CshipIGC::GetExperienceMultiplier does, less 1 as AddKillBonus takes it
float Bonus(float kills)
{
  const float multiplier = 1.0f + 0.5f * kills / (kills + 4.0f);
  return multiplier - 1.0f;
}

}

TEST_SUITE("Kill bonus")
{
  TEST_CASE("$300 docked with 1, 4, 8 and 16 kills becomes $330, $375, $400 and $420")
  {
    CHECK(300 + GetKillBonusCash(300, Bonus(1.0f)) == 330);
    CHECK(300 + GetKillBonusCash(300, Bonus(4.0f)) == 375);
    CHECK(300 + GetKillBonusCash(300, Bonus(8.0f)) == 400);
    CHECK(300 + GetKillBonusCash(300, Bonus(16.0f)) == 420);
  }

  TEST_CASE("no kills, no bonus cash")
  {
    CHECK(GetKillBonusCash(300, Bonus(0.0f)) == 0);
    CHECK(GetKillBonusCash(300, 0.0f) == 0);
  }

  TEST_CASE("the bonus is rounded to the nearest dollar")
  {
    CHECK(GetKillBonusCash(10, 0.25f) == 3);    // $2.50
    CHECK(GetKillBonusCash(10, 0.24f) == 2);    // $2.40
    CHECK(GetKillBonusCash(7, 0.1f) == 1);      // $0.70
    CHECK(GetKillBonusCash(4, 0.1f) == 0);      // $0.40
  }

  TEST_CASE("the bonus is always less than half the player cash")
  {
    CHECK(GetKillBonusCash(1, 0.49f) == 0);
    CHECK(GetKillBonusCash(2, 0.49f) == 0);     // $0.98 would round to $1, which is half
    CHECK(GetKillBonusCash(3, 0.49f) == 1);
    for (Money cash = 1; cash <= 1000; cash++)
    {
      const Money bonus = GetKillBonusCash(cash, Bonus(1000.0f));
      CHECK(bonus >= 0);
      CHECK(2 * bonus < cash);
    }
  }

  TEST_CASE("more kills never give less")
  {
    for (Money cash : { 1, 50, 300, 1000, 30000 })
    {
      Money last = 0;
      for (int kills = 0; kills <= 50; kills++)
      {
        const Money bonus = GetKillBonusCash(cash, Bonus((float)kills));
        CHECK(bonus >= last);
        last = bonus;
      }
    }
  }
}
