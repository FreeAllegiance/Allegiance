// Pilot upgrades: the rules for buying them (PilotUpgrades, src/FedSrv/pilotupgrades.cpp and pilotupgrades.h).
// Bonus cash pays first, then kept loot. At most c_cPilotUpgradesMax at once, some need another first, and the test ones only
// exist on a private test server. tools/upgrade-test.ps1 checks the same rules in a real game.
#include "../FedSrv/pch.h"
#include "doctest/doctest.h"

#include <string>

namespace
{

std::string Str(const ZString& str)
{
  return std::string((PCC)str);
}

// HELIUM_LOCAL_SERVER, as tools/local-server.ps1 sets it, for as long as this lives
class LocalTestServer
{
public:
  explicit LocalTestServer(bool bOn) { SetEnvironmentVariableA("HELIUM_LOCAL_SERVER", bOn ? "1" : NULL); }
  ~LocalTestServer()                 { SetEnvironmentVariableA("HELIUM_LOCAL_SERVER", NULL); }
};

Money Price(PilotUpgradeID puid)
{
  return GetPilotUpgradeType(puid).price;
}

}

TEST_SUITE("Pilot upgrades")
{
  TEST_CASE("each upgrade type is described, and only the cash magnet is real")
  {
    for (int i = 0; i < c_cPilotUpgradeTypes; i++)
    {
      const PilotUpgradeType& type = GetPilotUpgradeType((PilotUpgradeID)i);
      CHECK(type.szName != nullptr);
      CHECK(type.price > 0);
      CHECK((type.requires == NA || (type.requires >= 0 && type.requires < c_cPilotUpgradeTypes && type.requires != i)));
      CHECK(type.bTestOnly == (i != c_puidCashMagnet));
    }
    CHECK(Str(GetPilotUpgradeType(c_puidCashMagnet).szName) == "Cash magnet");
    CHECK(GetPilotUpgradeType(c_puidTestB).requires == c_puidTestA);
  }

  TEST_CASE("a pilot starts with none")
  {
    PilotUpgrades upgrades;
    CHECK(upgrades.GetCount() == 0);
    CHECK(Str(upgrades.GetNames()) == "none");
    for (int i = 0; i < c_cPilotUpgradeTypes; i++)
      CHECK_FALSE(upgrades.Has((PilotUpgradeID)i));
  }

  TEST_CASE("bonus cash pays first, then kept loot")
  {
    const Money price = Price(c_puidCashMagnet);
    PilotUpgrades upgrades;
    Money bonusPaid = -1, lootPaid = -1;

    SUBCASE("all from bonus cash when there is enough")
    {
      CHECK(Str(upgrades.Buy(c_puidCashMagnet, price + 5, 1000, &bonusPaid, &lootPaid)) == "");
      CHECK(bonusPaid == price);
      CHECK(lootPaid == 0);
    }
    SUBCASE("the rest from kept loot")
    {
      CHECK(Str(upgrades.Buy(c_puidCashMagnet, price - 30, 1000, &bonusPaid, &lootPaid)) == "");
      CHECK(bonusPaid == price - 30);
      CHECK(lootPaid == 30);
    }
    SUBCASE("all from kept loot without bonus cash")
    {
      CHECK(Str(upgrades.Buy(c_puidCashMagnet, 0, price, &bonusPaid, &lootPaid)) == "");
      CHECK(bonusPaid == 0);
      CHECK(lootPaid == price);
    }
    CHECK(upgrades.Has(c_puidCashMagnet));
    CHECK(upgrades.GetCount() == 1);
    CHECK(Str(upgrades.GetNames()) == "Cash magnet");
  }

  TEST_CASE("too little money buys nothing and takes nothing")
  {
    const Money price = Price(c_puidCashMagnet);
    PilotUpgrades upgrades;
    Money bonusPaid = -1, lootPaid = -1;
    const std::string why = Str(upgrades.Buy(c_puidCashMagnet, price - 11, 10, &bonusPaid, &lootPaid));
    CHECK(why.find("it costs $" + std::to_string(price)) == 0);
    CHECK(bonusPaid == -1);
    CHECK(lootPaid == -1);
    CHECK_FALSE(upgrades.Has(c_puidCashMagnet));
    CHECK(upgrades.GetCount() == 0);
  }

  TEST_CASE("the exact price is enough")
  {
    const Money price = Price(c_puidCashMagnet);
    PilotUpgrades upgrades;
    Money bonusPaid = 0, lootPaid = 0;
    CHECK(Str(upgrades.Buy(c_puidCashMagnet, price - 1, 1, &bonusPaid, &lootPaid)) == "");
    CHECK(bonusPaid + lootPaid == price);
  }

  TEST_CASE("an upgrade can't be bought twice")
  {
    PilotUpgrades upgrades;
    Money bonusPaid = 0, lootPaid = 0;
    REQUIRE(Str(upgrades.Buy(c_puidCashMagnet, 10000, 0, &bonusPaid, &lootPaid)) == "");
    bonusPaid = lootPaid = -1;
    CHECK(Str(upgrades.Buy(c_puidCashMagnet, 10000, 0, &bonusPaid, &lootPaid)) == "it is already owned");
    CHECK(bonusPaid == -1);
    CHECK(upgrades.GetCount() == 1);
  }

  TEST_CASE("one that needs another can only be bought after it")
  {
    PilotUpgrades upgrades;
    Money bonusPaid = 0, lootPaid = 0;
    CHECK(Str(upgrades.Buy(c_puidTestB, 10000, 0, &bonusPaid, &lootPaid)) == "it needs Test A first");
    CHECK_FALSE(upgrades.Has(c_puidTestB));
    REQUIRE(Str(upgrades.Buy(c_puidTestA, 10000, 0, &bonusPaid, &lootPaid)) == "");
    CHECK(Str(upgrades.Buy(c_puidTestB, 10000, 0, &bonusPaid, &lootPaid)) == "");
    CHECK(upgrades.Has(c_puidTestB));
  }

  TEST_CASE("a pilot owns at most three at once")
  {
    REQUIRE(c_cPilotUpgradesMax == 3);
    PilotUpgrades upgrades;
    Money bonusPaid = 0, lootPaid = 0;
    REQUIRE(Str(upgrades.Buy(c_puidCashMagnet, 10000, 0, &bonusPaid, &lootPaid)) == "");
    REQUIRE(Str(upgrades.Buy(c_puidTestA, 10000, 0, &bonusPaid, &lootPaid)) == "");
    REQUIRE(Str(upgrades.Buy(c_puidTestC, 10000, 0, &bonusPaid, &lootPaid)) == "");
    CHECK(upgrades.GetCount() == 3);
    CHECK(Str(upgrades.GetNames()) == "Cash magnet, Test A, Test C");

    bonusPaid = lootPaid = -1;
    CHECK(Str(upgrades.Buy(c_puidTestB, 10000, 0, &bonusPaid, &lootPaid)) == "a pilot can have 3 at once");
    CHECK(bonusPaid == -1);
    CHECK_FALSE(upgrades.Has(c_puidTestB));
    CHECK(upgrades.GetCount() == 3);
  }

  TEST_CASE("losing them all, as when the pilot is killed, leaves none")
  {
    PilotUpgrades upgrades;
    Money bonusPaid = 0, lootPaid = 0;
    REQUIRE(Str(upgrades.Buy(c_puidCashMagnet, 10000, 0, &bonusPaid, &lootPaid)) == "");
    REQUIRE(Str(upgrades.Buy(c_puidTestA, 10000, 0, &bonusPaid, &lootPaid)) == "");
    upgrades.LoseAll();
    CHECK(upgrades.GetCount() == 0);
    CHECK(Str(upgrades.GetNames()) == "none");
    CHECK(Str(upgrades.Buy(c_puidCashMagnet, 10000, 0, &bonusPaid, &lootPaid)) == "");
  }

  // The purchases tools/upgrade-test.ps1 makes in a real game, with the same money, and what each has to take.
  TEST_CASE("the purchases of the window test, with its money")
  {
    PilotUpgrades upgrades;
    Money bonusPaid = -1, lootPaid = -1;

    // normal money pays for nothing: with no bonus cash or kept loot, the server's answer is this
    CHECK(Str(upgrades.Buy(c_puidCashMagnet, 0, 0, &bonusPaid, &lootPaid)) == "it costs $100, more than the $0 bonus cash and $0 kept loot");
    // it is a tree
    CHECK(Str(upgrades.Buy(c_puidTestB, 70, 400, &bonusPaid, &lootPaid)) == "it needs Test A first");
    // bonus cash pays first: $70 bonus cash and $30 kept loot, leaving $0 and $370
    REQUIRE(Str(upgrades.Buy(c_puidCashMagnet, 70, 400, &bonusPaid, &lootPaid)) == "");
    CHECK(bonusPaid == 70);
    CHECK(lootPaid == 30);
    // only once
    CHECK(Str(upgrades.Buy(c_puidCashMagnet, 0, 370, &bonusPaid, &lootPaid)) == "it is already owned");
    // the server knows what exists
    PilotUpgradeID puid = c_puidTestC;
    CHECK_FALSE(FindPilotUpgrade("Warp drive", &puid));
    // kept loot pays alone: $60, leaving $310
    REQUIRE(Str(upgrades.Buy(c_puidTestA, 0, 370, &bonusPaid, &lootPaid)) == "");
    CHECK(bonusPaid == 0);
    CHECK(lootPaid == 60);
    // a tree, once Test A is owned: $90, leaving $220
    REQUIRE(Str(upgrades.Buy(c_puidTestB, 0, 310, &bonusPaid, &lootPaid)) == "");
    CHECK(lootPaid == 90);
    CHECK(upgrades.GetCount() == 3);
    CHECK(Str(upgrades.GetNames()) == "Cash magnet, Test A, Test B");
    // up to 3 at once
    CHECK(Str(upgrades.Buy(c_puidTestC, 0, 220, &bonusPaid, &lootPaid)) == "a pilot can have 3 at once");
    // lost if killed in the pod, so the tree starts again
    upgrades.LoseAll();
    CHECK(Str(upgrades.Buy(c_puidTestB, 0, 220, &bonusPaid, &lootPaid)) == "it needs Test A first");
    // bonus cash pays alone: $100 of $500, leaving $400 and the $40 kept loot
    REQUIRE(Str(upgrades.Buy(c_puidCashMagnet, 500, 40, &bonusPaid, &lootPaid)) == "");
    CHECK(bonusPaid == 100);
    CHECK(lootPaid == 0);
  }

  TEST_CASE("an upgrade is found by name, whatever the case")
  {
    LocalTestServer server(false);
    PilotUpgradeID puid = c_puidTestC;
    CHECK(FindPilotUpgrade("Cash magnet", &puid));
    CHECK(puid == c_puidCashMagnet);
    puid = c_puidTestC;
    CHECK(FindPilotUpgrade("CASH MAGNET", &puid));
    CHECK(puid == c_puidCashMagnet);
    CHECK_FALSE(FindPilotUpgrade("cash", &puid));
    CHECK_FALSE(FindPilotUpgrade("", &puid));
  }

  TEST_CASE("the test upgrades exist only on a private test server")
  {
    PilotUpgradeID puid = c_puidCashMagnet;
    {
      LocalTestServer server(false);
      CHECK_FALSE(FindPilotUpgrade("Test A", &puid));
      CHECK_FALSE(FindPilotUpgrade("test b", &puid));
      CHECK(puid == c_puidCashMagnet);
    }
    {
      LocalTestServer server(true);
      CHECK(FindPilotUpgrade("Test A", &puid));
      CHECK(puid == c_puidTestA);
      CHECK(FindPilotUpgrade("test b", &puid));
      CHECK(puid == c_puidTestB);
      CHECK(FindPilotUpgrade("Cash magnet", &puid));
      CHECK(puid == c_puidCashMagnet);
    }
  }
}
