#ifndef _PILOTUPGRADES_H_
#define _PILOTUPGRADES_H_

/*
 Pilot upgrades: a tech tree for each pilot, separate from the team's. Only the server knows who owns what.

 - Bonus cash pays for them (CFSPlayer::GetBonusMoney), then looted cash the player chose to keep (CFSShip::GetKeptLoot).
   Payday money never does.
 - A pilot owns at most c_cPilotUpgradesMax at once.
 - They survive being podded, and are lost when the pilot is killed, like the kill bonus.
 - Upgrades and unspent money for them are gone when the match ends or the player leaves the team.

 An upgrade adds a new mechanic, never better stats. Code for one asks CFSPlayer::HasPilotUpgrade.
*/
enum PilotUpgradeID
{
  c_puidCashMagnet,

  // These do nothing. They exist only on a private test server, to test the rules.
  c_puidTestA,
  c_puidTestB,
  c_puidTestC,

  c_cPilotUpgradeTypes
};

const int c_cPilotUpgradesMax = 3;

struct PilotUpgradeType
{
  const char* szName;
  Money       price;
  int         requires;   // the PilotUpgradeID that has to be owned first, or NA
  bool        bTestOnly;
};

const PilotUpgradeType& GetPilotUpgradeType(PilotUpgradeID puid);

// By name, whatever the case. Returns false if this server has no such upgrade.
bool FindPilotUpgrade(const char* szName, PilotUpgradeID* ppuid);

class PilotUpgrades
{
public:
  bool    Has(PilotUpgradeID puid) const { return m_rgbOwned[puid]; }
  int     GetCount() const;
  ZString GetNames() const;               // "none", or separated by commas

  // With this much bonus cash and kept loot. Says how much of each the caller has to take, bonus cash first.
  // Returns why not, and changes nothing, if the rules don't allow it. Otherwise empty.
  ZString Buy(PilotUpgradeID puid, Money moneyBonus, Money moneyLoot, Money* pmoneyBonusPaid, Money* pmoneyLootPaid);

  void    LoseAll() { *this = PilotUpgrades(); }

private:
  bool    m_rgbOwned[c_cPilotUpgradeTypes] = {};
};

#endif
