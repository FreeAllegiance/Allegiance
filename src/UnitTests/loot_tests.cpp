// Loot: where the cash a player docks with goes, with their loot setting on and off (GetLootBanking, src/FedSrv/serverrules.h,
// called by CFSPlayer::BankCash). tools/loot-test.ps1 checked the same in a real game: with the setting on the commander got the
// cash, with it off the player who brought it kept it.
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

TEST_SUITE("Loot")
{
  TEST_CASE("with the setting on, docked cash goes to the commander, and isn't kept loot")
  {
    const LootBanking banking = GetLootBanking(true, false);
    CHECK(banking.bToLeader);
    CHECK_FALSE(banking.bKeptLoot);
  }

  TEST_CASE("with the setting off, the player who brought it keeps it, as kept loot")
  {
    const LootBanking banking = GetLootBanking(false, false);
    CHECK_FALSE(banking.bToLeader);
    CHECK(banking.bKeptLoot);
  }

  TEST_CASE("nobody contributes in a waiting room")
  {
    const LootBanking on = GetLootBanking(true, true);
    CHECK_FALSE(on.bToLeader);
    CHECK_FALSE(on.bKeptLoot);    // the player gets it, but not as loot they chose to keep

    const LootBanking off = GetLootBanking(false, true);
    CHECK_FALSE(off.bToLeader);
    CHECK(off.bKeptLoot);
  }
}
