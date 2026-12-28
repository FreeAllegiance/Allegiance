// Kill bonus: what a ship's kill bonus is, and which cash aboard earns it when the pilot docks (CshipIGC, src/Igc/shipIGC.h).
// CFSPlayer::AddKillBonus (src/FedSrv/fsship.cpp) turns these into bonus cash; tools/kill-bonus-test.ps1 checks that in a real game.
// This file is compiled as the Igc project compiles Igc, as it uses the ship class itself.
#include "shipIGC.h"
#include "doctest/doctest.h"

namespace
{

TRef<CshipIGC> NewShip()
{
  return new CshipIGC();
}

}

TEST_SUITE("Kill bonus")
{
  TEST_CASE("a new ship starts with one kill's worth, a bonus of 10%")
  {
    TRef<CshipIGC> pship = NewShip();
    CHECK(pship->GetExperience() == doctest::Approx(1.0f));
    CHECK(pship->GetExperienceMultiplier() == doctest::Approx(1.1f));
  }

  TEST_CASE("no kills, no bonus; four kills, 25%")
  {
    TRef<CshipIGC> pship = NewShip();
    pship->SetExperience(0.0f);
    CHECK(pship->GetExperienceMultiplier() == doctest::Approx(1.0f));
    pship->SetExperience(4.0f);
    CHECK(pship->GetExperienceMultiplier() == doctest::Approx(1.25f));
  }

  // The table that tools/kill-bonus-test.ps1 docks with: $300 becomes $330, $375, $400 and $420.
  TEST_CASE("1, 4, 8 and 16 kills give 10%, 25%, 33.3% and 40%")
  {
    TRef<CshipIGC> pship = NewShip();
    const float rgKills[] = { 1.0f, 4.0f, 8.0f, 16.0f };
    const float rgMultiplier[] = { 1.1f, 1.25f, 4.0f / 3.0f, 1.4f };
    for (int i = 0; i < 4; i++)
    {
      pship->SetExperience(rgKills[i]);
      CHECK(pship->GetExperienceMultiplier() == doctest::Approx(rgMultiplier[i]));
    }
  }

  TEST_CASE("the bonus grows with every kill, and stays below 50%")
  {
    TRef<CshipIGC> pship = NewShip();
    float last = 0.0f;
    for (int kills = 0; kills <= 1000; kills++)
    {
      pship->SetExperience((float)kills);
      const float bonus = pship->GetExperienceMultiplier() - 1.0f;
      CHECK(bonus >= 0.0f);
      CHECK(bonus < 0.5f);
      if (kills > 0)
        CHECK(bonus > last);
      last = bonus;
    }
    CHECK(last > 0.49f);
  }

  TEST_CASE("only cash that players dropped counts as player cash")
  {
    TRef<CshipIGC> pship = NewShip();
    CHECK(pship->GetCashAboard() == 0);
    CHECK(pship->GetPlayerCashAboard() == 0);

    pship->SetCash(0, 40, c_csPilot);
    pship->SetCash(1, 25, c_csMiner);
    pship->SetCash(2, 10);                  // from the map
    pship->SetCash(3, 15, c_csPilot);
    CHECK(pship->GetCashAboard() == 90);
    CHECK(pship->GetPlayerCashAboard() == 55);
    CHECK(pship->GetCashSource(0) == c_csPilot);
    CHECK(pship->GetCashSource(1) == c_csMiner);
    CHECK(pship->GetCashSource(2) == c_csMap);
  }

  TEST_CASE("an emptied slot forgets where its cash came from")
  {
    TRef<CshipIGC> pship = NewShip();
    pship->SetCash(0, 40, c_csPilot);
    pship->SetCash(0, 0, c_csPilot);
    CHECK(pship->GetCashSource(0) == c_csMap);
    CHECK(pship->GetPlayerCashAboard() == 0);
    pship->SetCash(0, 30, c_csMiner);
    CHECK(pship->GetPlayerCashAboard() == 0);
    CHECK(pship->GetCashAboard() == 30);
  }

  TEST_CASE("every cash slot counts")
  {
    TRef<CshipIGC> pship = NewShip();
    for (int i = 0; i < c_cCashSlots; i++)
      pship->SetCash(i, 1, c_csPilot);
    CHECK(pship->GetPlayerCashAboard() == c_cCashSlots);
    CHECK(pship->GetCashAboard() == c_cCashSlots);
  }
}
