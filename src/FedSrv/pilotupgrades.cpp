#include "pch.h"

// Prices are a first guess, to be set after weekend games.
static const PilotUpgradeType c_rgPilotUpgradeTypes[] =
{
  // name         price  requires      test only
  { "Cash magnet",  100, NA,           false },
  { "Test A",        60, NA,           true  },
  { "Test B",        90, c_puidTestA,  true  },
  { "Test C",        30, NA,           true  },
};
static_assert(sizeof(c_rgPilotUpgradeTypes) / sizeof(c_rgPilotUpgradeTypes[0]) == c_cPilotUpgradeTypes, "one for each PilotUpgradeID");


const PilotUpgradeType& GetPilotUpgradeType(PilotUpgradeID puid)
{
  assert (puid >= 0 && puid < c_cPilotUpgradeTypes);
  return c_rgPilotUpgradeTypes[puid];
}


bool FindPilotUpgrade(const char* szName, PilotUpgradeID* ppuid)
{
  for (int i = 0; i < c_cPilotUpgradeTypes; ++i)
  {
    if (_stricmp(c_rgPilotUpgradeTypes[i].szName, szName) == 0 && (!c_rgPilotUpgradeTypes[i].bTestOnly || IsLocalTestServer()))
    {
      *ppuid = (PilotUpgradeID)i;
      return true;
    }
  }
  return false;
}


int PilotUpgrades::GetCount() const
{
  return (int)std::count(m_rgbOwned, m_rgbOwned + c_cPilotUpgradeTypes, true);
}


ZString PilotUpgrades::GetNames() const
{
  ZString str;
  for (int i = 0; i < c_cPilotUpgradeTypes; ++i)
  {
    if (m_rgbOwned[i])
      str += (str.IsEmpty() ? ZString("") : ZString(", ")) + c_rgPilotUpgradeTypes[i].szName;
  }
  return str.IsEmpty() ? ZString("none") : str;
}


ZString PilotUpgrades::Buy(PilotUpgradeID puid, Money moneyBonus, Money moneyLoot, Money* pmoneyBonusPaid, Money* pmoneyLootPaid)
{
  const PilotUpgradeType& type = GetPilotUpgradeType(puid);

  if (m_rgbOwned[puid])
    return "it is already owned";
  if (GetCount() >= c_cPilotUpgradesMax)
    return "a pilot can have " + ZString(c_cPilotUpgradesMax) + " at once";
  if (type.requires != NA && !m_rgbOwned[type.requires])
    return ZString("it needs ") + c_rgPilotUpgradeTypes[type.requires].szName + " first";
  if (type.price > moneyBonus + moneyLoot)
    return "it costs $" + ZString((int)type.price) + ", more than the $" + ZString((int)moneyBonus) + " bonus cash and $"
      + ZString((int)moneyLoot) + " kept loot";

  *pmoneyBonusPaid = std::min(type.price, moneyBonus);
  *pmoneyLootPaid = type.price - *pmoneyBonusPaid;
  m_rgbOwned[puid] = true;
  return "";
}


// The cash magnet: cash in space near a ship whose pilot has it drifts to the ship. Everything is decided here, and the games are
// told the new path each time. It is only cash. Parts are left alone, as a ship without room for one throws it out again.
const float c_rangeCashMagnet = 300.0f;         // to the middle of the ship
const float c_speedCashMagnet = 40.0f;          // slow, so a ship that keeps flying leaves it behind
const float c_speedChangeCashMagnet = 30.0f;    // the most per pull, so that cash flying past turns around first
const float c_secondsPerCashPull = 0.5f;


// With what this ship has aboard, whatever is near it. Gunners have no hull of their own to fly into it.
static bool CanPullCash(IshipIGC* pship)
{
  CFSShip* pfsShip = (CFSShip*)pship->GetPrivateData();
  return pfsShip->IsPlayer() && pfsShip->GetPlayer()->HasPilotUpgrade(c_puidCashMagnet)
    && pship->GetCluster() && !pship->GetStation() && !pship->GetParentShip() && pship->GetBaseHullType()
    && pship->GetBaseHullType()->HasCapability(c_habmRescue) && !pship->GetBaseHullType()->HasCapability(c_habmLifepod)
    && pship->FindCashSlot() != NA;
}


// Cash is destroyed when it flies into a rock, a base, an aleph or a minefield, so a magnet must not pull it through one.
static bool IsWayClear(ItreasureIGC* ptreasure, IshipIGC* pship)
{
  const Vector from = ptreasure->GetPosition();
  const Vector way = pship->GetPosition() - from;
  const float lengthSquared = way.LengthSquared();
  const ModelAttributes maSolid = c_mtStatic | c_mtHitable;

  for (ModelLinkIGC* pml = ptreasure->GetCluster()->GetModels()->first(); pml; pml = pml->next())
  {
    ImodelIGC* pmodel = pml->data();
    if ((pmodel->GetAttributes() & maSolid) != maSolid || pmodel->GetObjectType() == OT_treasure)
      continue;

    const Vector toModel = pmodel->GetPosition() - from;
    const float t = lengthSquared > 0.0f ? std::min(1.0f, std::max(0.0f, (toModel * way) / lengthSquared)) : 0.0f;
    const float radius = pmodel->GetRadius() + ptreasure->GetRadius();
    if ((toModel - way * t).LengthSquared() < radius * radius)
      return false;
  }
  return true;
}


void CFSMission::UpdateCashMagnets(Time timeNow)
{
  if (timeNow - m_timeCashMagnets < c_secondsPerCashPull)
    return;
  m_timeCashMagnets = timeNow;

  std::vector<IshipIGC*> magnets;
  for (ShipLinkIGC* psl = GetIGCMission()->GetShips()->first(); psl; psl = psl->next())
  {
    if (CanPullCash(psl->data()))
      magnets.push_back(psl->data());
  }

  for (size_t i = 0; i < magnets.size(); ++i)
  {
    IclusterIGC* pcluster = magnets[i]->GetCluster();
    if (std::any_of(magnets.begin(), magnets.begin() + i, [=](IshipIGC* pship) { return pship->GetCluster() == pcluster; }))
      continue;   // done with the first one there

    for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next())
    {
      ItreasureIGC* ptreasure = ptl->data();
      if (ptreasure->GetTreasureCode() != c_tcCash)
        continue;

      // the nearest magnet gets it, whoever's it is
      IshipIGC* pshipNearest = NULL;
      float distance = c_rangeCashMagnet;
      for (IshipIGC* pship : magnets)
      {
        if (pship->GetCluster() != pcluster || ptreasure->GetThrownOutBy() == pship->GetObjectID() || !ptreasure->SeenBySide(pship->GetSide()))
          continue;
        const float d = (pship->GetPosition() - ptreasure->GetPosition()).Length();
        if (d < distance && IsWayClear(ptreasure, pship))
        {
          pshipNearest = pship;
          distance = d;
        }
      }
      if (!pshipNearest || distance < 1.0f)
        continue;

      const Vector velocity = ptreasure->GetVelocity();
      Vector change = (pshipNearest->GetPosition() - ptreasure->GetPosition()) * (c_speedCashMagnet / distance) - velocity;
      const float speedChange = change.Length();
      if (speedChange > c_speedChangeCashMagnet)
        change *= c_speedChangeCashMagnet / speedChange;

      if (velocity.LengthSquared() == 0.0f)
        debugf("Cash magnet: %s starts to pull $%d from %.0f away, treasure=%d, mission=%x\n", pshipNearest->GetName(),
          ptreasure->GetAmount(), distance, ptreasure->GetObjectID(), GetCookie());

      const Vector position = ptreasure->GetPosition();
      const Time time = ptreasure->GetLastUpdate();
      ptreasure->ChangePath(position, velocity + change, time);

      // A team that sees it for the first time later gets the path with the rest of it
      for (SideLinkIGC* psl = GetIGCMission()->GetSides()->first(); psl; psl = psl->next())
      {
        if (!ptreasure->SeenBySide(psl->data()))
          continue;
        BEGIN_PFM_CREATE(g.fm, pfmMove, S, MOVE_TREASURE)
        END_PFM_CREATE
        pfmMove->position = position;
        pfmMove->velocity = velocity + change;
        pfmMove->time = time;
        pfmMove->treasureID = ptreasure->GetObjectID();
        pfmMove->sectorID = pcluster->GetObjectID();
        g.fm.SendMessages(CFSSide::FromIGC(psl->data())->GetGroup(), FM_GUARANTEED, FM_FLUSH);
      }
    }
  }
}
