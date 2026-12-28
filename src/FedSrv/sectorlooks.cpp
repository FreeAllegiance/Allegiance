/*-------------------------------------------------------------------------
 * sectorlooks.cpp
 *
 * Implementation of SectorLooks, see sectorlooks.h
 *-----------------------------------------------------------------------*/

#include "pch.h"
#include "looktest.h"

static TeamSightFacts GetSightFacts(IsideIGC* pside, IsideIGC* psideOther)
{
  TeamSightFacts facts;
  facts.bOwn         = pside == psideOther;
  facts.bAllied      = pside->AlliedSides(pside, psideOther);
  facts.bMatchShares = pside->GetMission()->GetMissionParams()->bAllowAlliedViz;
  return facts;
}

// Whether a team always knows where that team's ships are: its own, and an ally's if the match shares what they see
static bool SharesSight(IsideIGC* pside, IsideIGC* psideOther)
{
  return SharesSight(GetSightFacts(pside, psideOther));
}

// Whether the team sees that ship, base, probe or asteroid, with its own radar or that of an ally who shares it. A model only knows which
// teams' own radar shows it. bNow is false to ask for what the team saw at some time, which for a ship is the same.
static bool TeamSees(ImodelIGC* pmodel, IsideIGC* pside, bool bNow = true)
{
  const bool bAskEye = bNow && pmodel->GetObjectType() != OT_ship;
  for (SideLinkIGC* psl = pside->GetMission()->GetSides()->first(); psl; psl = psl->next())
  {
    TeamSightFacts facts = GetSightFacts(pside, psl->data());
    facts.bSees = bAskEye ? pmodel->GetCurrentEye(psl->data()) : pmodel->SeenBySide(psl->data());
    if (SeesForTeam(facts))
      return true;
  }
  return false;
}

// Whether that waypoint is in an order of one of the team's ships
static bool TeamUses(ImodelIGC* pbuoy, IsideIGC* pside)
{
  for (ShipLinkIGC* psl = pside->GetShips()->first(); psl; psl = psl->next())
  {
    for (Command i = 0; i < c_cmdMax; i++)
    {
      if (psl->data()->GetCommandTarget(i) == pbuoy)
        return true;
    }
  }
  return false;
}

bool MayOrderTo(IshipIGC* pshipPlayer, ImodelIGC* ptarget)
{
  IsideIGC* pside = pshipPlayer->GetSide();

  OrderTargetFacts facts;
  facts.bWaypoint = ptarget->GetObjectType() == OT_buoy;
  if (facts.bWaypoint)
    facts.bTeamUses = TeamUses(ptarget, pside);
  else
  {
    facts.bOurs     = ptarget->GetSide() && SharesSight(pside, ptarget->GetSide());
    facts.bTeamSees = TeamSees(ptarget, pside, false);
    facts.bShipSees = pshipPlayer->CanSee(ptarget);
  }
  return MayOrderTo(facts);
}

// The one place that decides for the server. The rule itself is MayLookAtSector.
static bool MayPlayerLook(CFSPlayer* pfsPlayer, SectorID sectorID)
{
  CFSMission* pfsMission = pfsPlayer->GetMission();
  IsideIGC*   pside = pfsPlayer->GetSide();

  SectorLookFacts facts;
  facts.bMatchRunning = pfsMission && pfsMission->GetStage() == STAGE_STARTED;
  facts.bOnTeam       = pside && pside->GetObjectID() >= 0;
  facts.bSectorExists = pfsMission && sectorID != NA && pfsMission->GetIGCMission()->GetCluster(sectorID);
  return MayLookAtSector(facts);
}

static bool HasScanner(IclusterIGC* pcluster, IsideIGC* pside)
{
  const ScannerListIGC* pscanners = pcluster->GetClusterSite()->GetScanners(pside->GetObjectID());
  return pscanners && pscanners->first();
}

// A ship, probe or base there
static bool HasRadarThere(IclusterIGC* pcluster, IsideIGC* pside)
{
  for (SideLinkIGC* psl = pside->GetMission()->GetSides()->first(); psl; psl = psl->next())
  {
    if (SharesSight(pside, psl->data()) && HasScanner(pcluster, psl->data()))
      return true;
  }
  return false;
}

// The things of a list that the team sees right now. What it saw before but doesn't see now may have changed, and it can't know.
template <class List, class Link>
static int CountSeenNow(const List* plist, IsideIGC* pside)
{
  int c = 0;
  for (Link* pl = plist->first(); pl; pl = pl->next())
  {
    if (TeamSees(pl->data(), pside))
      c++;
  }
  return c;
}

static void QueueStations(IclusterIGC* pcluster, IsideIGC* pside)
{
  const int c = CountSeenNow<StationListIGC, StationLinkIGC>(pcluster->GetStations(), pside);
  if (c == 0)
    return;
  BEGIN_PFM_CREATE(g.fm, pfmStations, S, STATIONS_UPDATE)
    FM_VAR_PARM(NULL, c * sizeof(StationState))
  END_PFM_CREATE
  StationState* pss = (StationState*)(FM_VAR_REF(pfmStations, rgStationStates));
  for (StationLinkIGC* psl = pss ? pcluster->GetStations()->first() : NULL; psl; psl = psl->next())
  {
    IstationIGC* pstation = psl->data();
    if (!TeamSees(pstation, pside))
      continue;
    pss->stationID            = pstation->GetObjectID();
    pss->bpHullFraction       = pstation->GetFraction();
    (pss++)->bpShieldFraction = pstation->GetShieldFraction();
  }
}

static void QueueProbes(IclusterIGC* pcluster, IsideIGC* pside)
{
  const int c = CountSeenNow<ProbeListIGC, ProbeLinkIGC>(pcluster->GetProbes(), pside);
  if (c == 0)
    return;
  BEGIN_PFM_CREATE(g.fm, pfmProbes, S, PROBES_UPDATE)
    FM_VAR_PARM(NULL, c * sizeof(ProbeState))
  END_PFM_CREATE
  ProbeState* pps = (ProbeState*)(FM_VAR_REF(pfmProbes, rgProbeStates));
  for (ProbeLinkIGC* ppl = pps ? pcluster->GetProbes()->first() : NULL; ppl; ppl = ppl->next())
  {
    IprobeIGC* pprobe = ppl->data();
    if (!TeamSees(pprobe, pside))
      continue;
    pps->probeID        = pprobe->GetObjectID();
    (pps++)->bpFraction = pprobe->GetFraction();
  }
}

static void QueueAsteroids(IclusterIGC* pcluster, IsideIGC* pside)
{
  const int c = CountSeenNow<AsteroidListIGC, AsteroidLinkIGC>(pcluster->GetAsteroids(), pside);
  if (c == 0)
    return;
  BEGIN_PFM_CREATE(g.fm, pfmAsteroids, S, ASTEROIDS_UPDATE)
    FM_VAR_PARM(NULL, c * sizeof(AsteroidState))
  END_PFM_CREATE
  AsteroidState* pas = (AsteroidState*)(FM_VAR_REF(pfmAsteroids, rgAsteroidStates));
  for (AsteroidLinkIGC* pal = pas ? pcluster->GetAsteroids()->first() : NULL; pal; pal = pal->next())
  {
    IasteroidIGC* pasteroid = pal->data();
    if (!TeamSees(pasteroid, pside))
      continue;
    pas->asteroidID     = pasteroid->GetObjectID();
    pas->ore            = short(pasteroid->GetOre());
    pas->co.Set(pasteroid->GetOrientation());
    (pas++)->bpFraction = pasteroid->GetFraction();
  }
}

// Whether a player who looks at that sector gets this ship. No other one may ever be sent. Gunners go with their ship.
static bool IsShipShown(IshipIGC* pship, IsideIGC* pside)
{
  return pship->GetParentShip() == NULL && pship->GetBaseHullType() && TeamSees(pship, pside);
}

// The same for a ship that the team saw there the last time, or not at all (null). If it jumped since then, who sees it at its new place is
// worked out first, so that its mark stays where it was last seen.
static bool IsShipStillShown(IshipIGC* pship, IsideIGC* pside, const ShipSight* psightLast)
{
  if (!IsShipShown(pship, pside))
    return false;
  if (psightLast && psightLast->sectorID == pship->GetCluster()->GetObjectID() &&
      !ShipJumped((pship->GetPosition() - psightLast->position).LengthSquared()))
    return true;
  pship->UpdateSeenBySide();
  return IsShipShown(pship, pside);
}

// The hull of another team's ship, and what can be seen working on it. Not its holds, how much it has left, or who is aboard.
static void QueueSeenLoadout(IshipIGC* pship)
{
  std::vector<ExpandedPartData> parts;
  for (PartLinkIGC* ppl = pship->GetParts()->first(); ppl; ppl = ppl->next())
  {
    IpartIGC* ppart = ppl->data();
    const EquipmentType et = ppart->GetEquipmentType();
    if (ppart->GetMountID() < 0 || (et != ET_Weapon && et != ET_Shield && et != ET_Cloak && et != ET_Afterburner))
      continue;
    ExpandedPartData part;
    part.partID          = ppart->GetPartType()->GetObjectID();
    part.mountID         = ppart->GetMountID();
    part.amount          = 0;
    part.fractionMounted = 1.0f;
    parts.push_back(part);
  }

  BEGIN_PFM_CREATE(g.fm, pfmLoadout, S, LOADOUT_CHANGE)
    FM_VAR_PARM(NULL, sizeof(ShipLoadout) + parts.size() * sizeof(ExpandedPartData))
    FM_VAR_PARM(NULL, 0)
  END_PFM_CREATE
  pfmLoadout->sidShip = pship->GetObjectID();
  ShipLoadout* ploadout = (ShipLoadout*)(FM_VAR_REF(pfmLoadout, loadout));
  if (!ploadout)
    return;
  ploadout->hullID = pship->GetBaseHullType()->GetObjectID();
  if (!parts.empty())
    memcpy(ploadout->PartData0(), &parts[0], parts.size() * sizeof(ExpandedPartData));
}

// Where one of our ships is headed, or an ally's. The team hears of its own when it changes, but a player who joined since then hasn't.
// Nobody tells them when an ally's changes, so for those "nowhere" is said too. Only a ship's own team ever gets its waypoints.
static void QueueOrders(IshipIGC* pship, IsideIGC* pside)
{
  const bool bOurs = pship->GetSide() == pside;
  for (Command cmd : { c_cmdAccepted, c_cmdPlan })
  {
    ImodelIGC* ptarget = pship->GetCommandTarget(cmd);
    const bool bWaypoint = ptarget && ptarget->GetObjectType() == OT_buoy;
    if (ptarget && (bWaypoint ? !bOurs : !TeamSees(ptarget, pside, false)))
      ptarget = NULL;
    if (!ptarget && bOurs)
      continue;
    if (bWaypoint && ptarget) // the game needs it before the order
      ExportObj(ptarget, OT_buoy, NULL);

    BEGIN_PFM_CREATE(g.fm, pfmOrder, CS, ORDER_CHANGE)
    END_PFM_CREATE
    pfmOrder->shipID     = pship->GetObjectID();
    pfmOrder->command    = cmd;
    pfmOrder->commandID  = ptarget ? pship->GetCommandID(cmd) : CommandID(c_cidNone);
    pfmOrder->objectType = ptarget ? ptarget->GetObjectType() : ObjectType(OT_invalid);
    pfmOrder->objectID   = ptarget ? ptarget->GetObjectID() : ObjectID(NA);
  }

  // The aleph that a drone chose for this leg, and a rip under way. Both decide where the route line goes.
  IwarpIGC* pwarp = pship->GetWaypointWarp();
  if (pwarp && !TeamSees(pwarp, pside, false))
    pwarp = NULL;
  if (pwarp || !bOurs)
  {
    BEGIN_PFM_CREATE(g.fm, pfmWarp, S, WARP_WAYPOINT)
    END_PFM_CREATE
    pfmWarp->shipID  = pship->GetObjectID();
    pfmWarp->oidWarp = pwarp ? pwarp->GetObjectID() : NA;
  }

  ImodelIGC* pripcord = pship->fRipcordActive() ? pship->GetRipcordModel() : NULL;
  if (pripcord)
  {
    if (!TeamSees(pripcord, pside, false))
      pripcord = pship; // it rips, but not where to
    IclusterIGC* pcluster = pripcord->GetCluster() ? pripcord->GetCluster() : pship->GetCluster();
    BEGIN_PFM_CREATE(g.fm, pfmRipcord, S, RIPCORD_ACTIVATE)
    END_PFM_CREATE
    pfmRipcord->shipidRipcord = pship->GetObjectID();
    pfmRipcord->otRipcord     = pripcord->GetObjectType();
    pfmRipcord->oidRipcord    = pripcord->GetObjectID();
    pfmRipcord->sidRipcord    = pcluster ? pcluster->GetObjectID() : NA;
  }
  else if (!bOurs)
  {
    BEGIN_PFM_CREATE(g.fm, pfmRipcord, S, RIPCORD_ABORTED)
    END_PFM_CREATE
    pfmRipcord->shipidRipcord = pship->GetObjectID();
    pfmRipcord->bLanded       = true;
  }
}

static void QueueShips(const std::vector<IshipIGC*>& ships, IclusterIGC* pcluster, IsideIGC* pside, SectorLook& look)
{
  // Those that weren't in it the last time: what they are, before where they are
  std::set<ShipID> shipIDs;
  for (IshipIGC* pship : ships)
  {
    shipIDs.insert(pship->GetObjectID());
    if (look.ships.find(pship->GetObjectID()) != look.ships.end())
      continue;
    if (SharesSight(pside, pship->GetSide()))
    {
      GETFSSHIP(pship)->QueueLoadoutChange();
      QueueOrders(pship, pside);
    }
    else
      QueueSeenLoadout(pship);
  }
  look.ships.swap(shipIDs);

  BEGIN_PFM_CREATE(g.fm, pfmShips, S, LOOK_SHIPS)
    FM_VAR_PARM(NULL, ships.size() * sizeof(LookShip))
  END_PFM_CREATE
  pfmShips->sectorID = pcluster->GetObjectID();
  pfmShips->request  = look.request;
  pfmShips->number   = ++look.number;

  LookShip* pls = (LookShip*)(FM_VAR_REF(pfmShips, rgShips));
  if (!pls)
    return;
  for (IshipIGC* pship : ships)
  {
    pship->ExportShipUpdate(static_cast<ServerSingleShipUpdate*>(pls));
    pls->hullID = pship->GetBaseHullType()->GetObjectID();
    if (!SharesSight(pside, pship->GetSide()))
    {
      // Radar doesn't tell what's in its tanks and holds
      pls->fractions.SetAmmo(1, 1);
      pls->fractions.SetFuel(1.0f, 1.0f);
      pls->fractions.SetEnergy(1.0f, 1.0f);
      pls->fractions.SetOre(1.0f, 0.0f);
    }
    pls++;
  }
}

void SectorLooks::Clear(CFSMission* pfsMission)
{
  LookTest::Begin(pfsMission);
  for (SideID sideID = 0; sideID < c_cSidesMax; sideID++)
  {
    m_rgLost[sideID].Clear();
    m_rgSectors[sideID].clear();
  }
  for (ShipLinkIGC* psl = pfsMission->GetIGCMission()->GetShips()->first(); psl; psl = psl->next())
  {
    if (ISPLAYER(psl->data()))
      GETFSSHIP(psl->data())->GetPlayer()->GetSectorLook() = SectorLook();
  }
  m_bUpdated = false;
}

void SectorLooks::Update(CFSMission* pfsMission, Time timeNow)
{
  LookTest::LogSight(pfsMission, timeNow);
  const DWORD msNow = timeNow.clock();
  if (m_bUpdated && msNow - m_msUpdated < c_msLookUpdate)
    return;
  const bool bThings = !m_bUpdated || msNow - m_msThings >= c_msThingsUpdate;
  m_bUpdated = true;
  m_msUpdated = msNow;
  if (bThings)
    m_msThings = msNow;

  ImissionIGC* pmission = pfsMission->GetIGCMission();
  for (SideLinkIGC* psl = pmission->GetSides()->first(); psl; psl = psl->next())
  {
    IsideIGC* pside = psl->data();
    if (pside->GetObjectID() < 0 || pside->GetObjectID() >= c_cSidesMax)
      continue;
    g.fm.SetDefaultRecipient(CFSSide::FromIGC(pside)->GetGroup(), FM_GUARANTEED);
    UpdateLostShips(pmission, pside, timeNow);
    UpdateRadar(pmission, pside);
    g.fm.SendMessages(NULL, FM_GUARANTEED, FM_FLUSH);
  }

  for (ShipLinkIGC* psl = pmission->GetShips()->first(); psl; psl = psl->next())
  {
    if (ISPLAYER(psl->data()) && GETFSSHIP(psl->data())->GetPlayer()->GetSectorLook().sectorID != NA)
      SendLook(GETFSSHIP(psl->data())->GetPlayer(), bThings);
  }
}

void SectorLooks::UpdateLostShips(ImissionIGC* pmission, IsideIGC* pside, Time timeNow)
{
  TeamLostShips& lost = m_rgLost[pside->GetObjectID()];
  lost.Begin();
  for (ShipLinkIGC* psl = pmission->GetShips()->first(); psl; psl = psl->next())
  {
    IshipIGC* pship = psl->data();
    IsideIGC* psideShip = pship->GetSide();
    if (!psideShip || psideShip->GetObjectID() < 0 || SharesSight(pside, psideShip))
      continue;

    IclusterIGC* pcluster = pship->GetCluster();
    if (pcluster && IsShipStillShown(pship, pside, lost.GetSeen(pship->GetObjectID())))
    {
      ShipSight sight;
      sight.sectorID = pcluster->GetObjectID();
      sight.sideID   = psideShip->GetObjectID();
      sight.hullID   = pship->GetBaseHullType()->GetObjectID();
      sight.position = pship->GetPosition();
      sight.time     = timeNow;
      // Everyone reads it when a player leaves the match, so that mark goes. Nobody tells a team about a drone.
      lost.See(pship->GetObjectID(), sight, !ISPLAYER(pship));
    }
    else
      lost.Hide(pship->GetObjectID());
  }
  lost.End();

  for (const TeamLostShips::News& news : lost.TakeNews())
  {
    TeamLostShips::Mark mark = news.mark;
    if (!news.bCame)
      mark.sight.sectorID = NA;
    QueueMark(mark);
  }
}

void SectorLooks::UpdateRadar(ImissionIGC* pmission, IsideIGC* pside)
{
  std::map<SectorID, TeamSector>& sectors = m_rgSectors[pside->GetObjectID()];
  for (ClusterLinkIGC* pcl = pmission->GetClusters()->first(); pcl; pcl = pcl->next())
  {
    TeamSector& sector = sectors[pcl->data()->GetObjectID()];
    const bool bRadar = HasRadarThere(pcl->data(), pside);
    if (bRadar == sector.bRadar)
      continue;
    sector.bRadar = bRadar;
    sector.bVisited = true;
    QueueRadar(pcl->data()->GetObjectID(), sector);
  }
}

void SectorLooks::QueueMark(const TeamLostShips::Mark& mark)
{
  BEGIN_PFM_CREATE(g.fm, pfmMark, S, SHIP_MARK)
  END_PFM_CREATE
  pfmMark->markID   = mark.id;
  pfmMark->sectorID = mark.sight.sectorID;
  pfmMark->shipID   = ShipID(mark.shipID);
  pfmMark->sideID   = mark.sight.sideID;
  pfmMark->hullID   = mark.sight.hullID;
  pfmMark->position = mark.sight.position;
  pfmMark->timeSeen = mark.sight.time;
}

void SectorLooks::QueueRadar(SectorID sectorID, const TeamSector& sector)
{
  BEGIN_PFM_CREATE(g.fm, pfmRadar, S, TEAM_RADAR)
  END_PFM_CREATE
  pfmRadar->sectorID = sectorID;
  pfmRadar->bRadar   = sector.bRadar;
  pfmRadar->bVisited = sector.bVisited;
}

void SectorLooks::QueueTeamSight(SideID sideID)
{
  if (sideID < 0 || sideID >= c_cSidesMax)
    return;
  for (const auto& sector : m_rgSectors[sideID])
  {
    if (sector.second.bVisited)
      QueueRadar(sector.first, sector.second);
  }
  for (const TeamLostShips::Mark& mark : m_rgLost[sideID].GetMarks())
    QueueMark(mark);
}

void SectorLooks::ShipLeaves(IshipIGC* pship)
{
  for (SideLinkIGC* psl = pship->GetMission()->GetSides()->first(); psl; psl = psl->next())
  {
    const SideID sideID = psl->data()->GetObjectID();
    if (sideID >= 0 && sideID < c_cSidesMax)
      m_rgLost[sideID].Leave(pship->GetObjectID(), pship->GetCluster() && TeamSees(pship, psl->data()));
  }
}

void SectorLooks::Look(CFSPlayer* pfsPlayer, SectorID sectorID, unsigned char request)
{
  SectorLook& look = pfsPlayer->GetSectorLook();
  look = SectorLook();
  look.sectorID = sectorID; // Update answers the newest one, so any number of requests costs no more than one
  look.request = request;

  if (sectorID != NA && pfsPlayer->GetMission()->GetStage() != STAGE_STARTED)
    SendLook(pfsPlayer, false); // there is no Update now
}

void SectorLooks::SendLook(CFSPlayer* pfsPlayer, bool bThings)
{
  SectorLook& look = pfsPlayer->GetSectorLook();
  const bool  bFirst = !look.bAnswered;
  if (bFirst)
  {
    if (!pfsPlayer->GetLookLimit().Allow(g.timeNow.clock()))
      return; // the next Update tries again

    // In a base, it takes the place of a sector that they viewed the older way (C_VIEW_CLUSTER)
    if (pfsPlayer->GetIGCShip()->GetStation())
      pfsPlayer->SetCluster(NULL, true);
  }

  if (!MayPlayerLook(pfsPlayer, look.sectorID)) // no such sector, or they left their team, for example
  {
    BEGIN_PFM_CREATE(g.fm, pfmLook, S, LOOK_SECTOR)
    END_PFM_CREATE
    pfmLook->sectorID = NA;
    pfmLook->request  = look.request;
    g.fm.SendMessages(pfsPlayer->GetConnection(), FM_GUARANTEED, FM_FLUSH);
    look = SectorLook();
    return;
  }

  IclusterIGC* pcluster = pfsPlayer->GetMission()->GetIGCMission()->GetCluster(look.sectorID);
  IsideIGC*    pside = pfsPlayer->GetSide();

  // Whoever is in that sector gets everything about it already
  const bool bOnlyLooks = pfsPlayer->GetIGCShip()->GetCluster() != pcluster;
  std::vector<IshipIGC*> ships;
  bool bNewShip = false;
  for (ShipLinkIGC* psl = bOnlyLooks ? pcluster->GetShips()->first() : NULL; psl; psl = psl->next())
  {
    const bool bTest = LookTest::IsRuleOff() && psl->data()->GetParentShip() == NULL && psl->data()->GetBaseHullType(); // see looktest.h
    if (!bTest && !IsShipShown(psl->data(), pside))
      continue;
    ships.push_back(psl->data());
    bNewShip = bNewShip || look.ships.find(psl->data()->GetObjectID()) == look.ships.end();
  }

  const FMGuaranteed fmg = bFirst || bNewShip ? FM_GUARANTEED : FM_NOT_GUARANTEED;
  g.fm.SetDefaultRecipient(pfsPlayer->GetConnection(), fmg);
  if (bFirst)
  {
    look.bAnswered = true;
    BEGIN_PFM_CREATE(g.fm, pfmLook, S, LOOK_SECTOR)
    END_PFM_CREATE
    pfmLook->sectorID = look.sectorID;
    pfmLook->request  = look.request;
  }

  if (bOnlyLooks)
  {
    QueueShips(ships, pcluster, pside, look);
    if (bFirst)
      QueueAsteroids(pcluster, pside);
    if (bFirst || bThings)
    {
      QueueStations(pcluster, pside);
      QueueProbes(pcluster, pside);
    }
  }
  else
    look.ships.clear();
  g.fm.SendMessages(NULL, fmg, FM_FLUSH);
}

void SectorLooks::SendMissiles(IshipIGC* pship, ImodelIGC* ptarget, const FEDMESSAGE* pfm)
{
  IclusterIGC* pcluster = pship->GetCluster();
  for (ShipLinkIGC* psl = pcluster ? pship->GetMission()->GetShips()->first() : NULL; psl; psl = psl->next())
  {
    if (!ISPLAYER(psl->data()) || psl->data()->GetCluster() == pcluster)
      continue;
    CFSPlayer* pfsPlayer = GETFSSHIP(psl->data())->GetPlayer();
    IsideIGC*  pside = pfsPlayer->GetSide();
    const SectorLook& look = pfsPlayer->GetSectorLook();
    if (look.sectorID == pcluster->GetObjectID() && look.ships.find(pship->GetObjectID()) != look.ships.end() &&
        IsShipShown(pship, pside) && (!ptarget || TeamSees(ptarget, pside)))
      g.fm.ForwardMessage(pfsPlayer->GetConnection(), pfm, FM_GUARANTEED);
  }
}

void SectorLooks::AskForProbe(CFSPlayer* pfsPlayer, SectorID sectorID)
{
  if (!MayPlayerLook(pfsPlayer, sectorID) || !pfsPlayer->GetAskProbeLimit().Allow(g.timeNow.clock()))
    return;

  CFSMission* pfsMission = pfsPlayer->GetMission();
  char szText[c_cbName + 40];
  sprintf_s(szText, "Please put a probe in %s.", pfsMission->GetIGCMission()->GetCluster(sectorID)->GetName());
  pfsMission->GetSite()->SendChat(pfsPlayer->GetIGCShip(), CHAT_TEAM, pfsPlayer->GetSide()->GetObjectID(), NA, szText);
}

void SectorLooks::LookHere(CFSPlayer* pfsPlayer, SectorID sectorID, const Vector& position)
{
  if (!MayPlayerLook(pfsPlayer, sectorID) || !MayLookHereAt(position.LengthSquared()) ||
      !pfsPlayer->GetLookHereLimit().Allow(g.timeNow.clock()))
    return;

  IsideIGC* pside = pfsPlayer->GetSide();
  BEGIN_PFM_CREATE(g.fm, pfmLookHere, S, LOOK_HERE)
  END_PFM_CREATE
  pfmLookHere->shipID      = pfsPlayer->GetShipID();
  pfmLookHere->sectorID    = sectorID;
  pfmLookHere->position    = position;
  pfmLookHere->bCommander  = pfsPlayer == pfsPlayer->GetMission()->GetLeader(pside->GetObjectID());
  pfmLookHere->secondsLeft = c_secondsLookHere;
  CFMRecipient* precipient = CFSSide::FromIGC(pside)->GetGroup();
  if (LookTest::IsRuleOff()) // see looktest.h
    precipient = pfsPlayer->GetMission()->GetGroupMission();
  g.fm.SendMessages(precipient, FM_GUARANTEED, FM_FLUSH);
}
