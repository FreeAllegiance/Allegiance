/*-------------------------------------------------------------------------
 * looktest.cpp
 *
 * Implementation of LookTest, see looktest.h
 *-----------------------------------------------------------------------*/

#include "pch.h"
#include "looktest.h"

namespace
{
  enum Mode { modeOff, modeLog, modeRuleOff };

  Mode ReadMode()
  {
    char sz[16] = "";
    const DWORD cch = GetEnvironmentVariableA("HELIUM_LOOK_TEST", sz, sizeof(sz));
    if (!IsLocalTestServer() || cch == 0 || cch >= sizeof(sz))
      return modeOff;
    return strcmp(sz, "rule-off") == 0 ? modeRuleOff : strcmp(sz, "log") == 0 ? modeLog : modeOff;
  }

  Mode GetMode()
  {
    static const Mode mode = ReadMode();
    return mode;
  }

  // Whether the team can see that ship, rock or whatever it is: worked out here from every radar in the sector. This must not use what the
  // server remembers of it (SeenBySide), or anything of sectorlooks.cpp, as that is what the script checks.
  bool IsInSight(ImodelIGC* pmodel, IsideIGC* pside)
  {
    IclusterIGC* pcluster = pmodel->GetCluster();
    const bool bShared = pside->GetMission()->GetMissionParams()->bAllowAlliedViz;
    for (SideLinkIGC* psl = pcluster ? pside->GetMission()->GetSides()->first() : NULL; psl; psl = psl->next())
    {
      IsideIGC* pother = psl->data();
      if (pother != pside && !(bShared && pside->AlliedSides(pside, pother)))
        continue;
      if (pmodel->GetSide() == pother)
        return true;
      const ScannerListIGC* pscanners = pcluster->GetClusterSite()->GetScanners(pother->GetObjectID());
      for (ScannerLinkIGC* pscl = pscanners ? pscanners->first() : NULL; pscl; pscl = pscl->next())
      {
        if (pscl->data()->InScannerRange(pmodel))
          return true;
      }
    }
    return false;
  }

  void AddNumber(std::string& str, int number)
  {
    if (!str.empty())
      str += ",";
    str += std::to_string(number);
  }

  // What stays on a team's map once it found it
  struct Kind
  {
    ObjectType  type;
    const char* szName;
  };
  const Kind c_rgKinds[] = { { OT_warp, "wormholes" }, { OT_asteroid, "rocks" }, { OT_station, "bases" }, { OT_probe, "probes" } };

  struct MatchLog
  {
    std::map<std::string, std::string> lines;                           // the last one of each sort, sector and side
    std::map<std::pair<SideID, ObjectType>, std::set<ObjectID>> found;
    bool bFoundLogged = false;
  };

  MatchLog& GetLog(CFSMission* pfsMission)
  {
    static std::map<DWORD, MatchLog> s_logs;
    return s_logs[pfsMission->GetCookie()];
  }

  void LogNews(CFSMission* pfsMission, Time timeNow, const std::string& strWhat, const std::string& strNow)
  {
    std::string& strLast = GetLog(pfsMission).lines[strWhat];
    if (strLast == strNow)
      return;
    strLast = strNow;
    debugf("Look test: at %u match %x %s %s\n", timeNow.clock(), pfsMission->GetCookie(), strWhat.c_str(), strNow.c_str());
  }

  bool IsPlaying(IsideIGC* pside)
  {
    return pside->GetObjectID() >= 0 && pside->GetActiveF();
  }

  // A probe of each team next to its base, as a match this short has none
  void PutProbes(CFSMission* pfsMission)
  {
    ImissionIGC* pmission = pfsMission->GetIGCMission();
    IprobeTypeIGC* ptype = NULL; // the one that lasts the longest and doesn't shoot
    for (ExpendableTypeLinkIGC* pel = pmission->GetExpendableTypes()->first(); pel; pel = pel->next())
    {
      if (pel->data()->GetObjectType() != OT_probeType)
        continue;
      IprobeTypeIGC* pother = static_cast<IprobeTypeIGC*>(pel->data());
      if (!pother->GetProjectileType() && (!ptype || pother->GetLifespan() > ptype->GetLifespan()))
        ptype = pother;
    }
    for (SideLinkIGC* psl = pmission->GetSides()->first(); psl; psl = psl->next())
    {
      IstationIGC* pstation = IsPlaying(psl->data()) ? pfsMission->GetBase(psl->data()) : NULL;
      if (!ptype || !pstation)
        continue;
      DataProbeIGC dp;
      dp.pside        = psl->data();
      dp.pship        = NULL;
      dp.pmodelTarget = NULL;
      dp.probeID      = pmission->GenerateNewProbeID();
      dp.time0        = g.timeNow;
      dp.p0           = pstation->GetPosition() + Vector(0.0f, 0.0f, pstation->GetRadius() + 400.0f);
      dp.pprobetype   = ptype;
      dp.pcluster     = pstation->GetCluster();
      dp.exportF      = false;
      if (IObject* pprobe = pmission->CreateObject(g.timeNow, OT_probe, &dp, sizeof(dp)))
        pprobe->Release();
    }
  }

  // Without the rule, everyone is told of what's in the teams' home sectors. That's where the test looks.
  void ShowHomes(ImissionIGC* pmission)
  {
    for (ClusterLinkIGC* pcl = pmission->GetClusters()->first(); pcl; pcl = pcl->next())
    {
      for (ModelLinkIGC* pml = pcl->data()->GetHomeSector() ? pcl->data()->GetModels()->first() : NULL; pml; pml = pml->next())
      {
        for (const Kind& kind : c_rgKinds)
        {
          for (SideLinkIGC* psl = pml->data()->GetObjectType() == kind.type ? pmission->GetSides()->first() : NULL; psl; psl = psl->next())
          {
            if (IsPlaying(psl->data()) && !pml->data()->SeenBySide(psl->data()))
              pml->data()->SetSideVisibility(psl->data(), true);
          }
        }
      }
    }
  }

  // Which wormholes, rocks, bases and probes each team has found. A wormhole is found with the one at its other end.
  void LogFound(CFSMission* pfsMission, Time timeNow)
  {
    MatchLog& log = GetLog(pfsMission);
    ImissionIGC* pmission = pfsMission->GetIGCMission();
    if (!log.bFoundLogged)
    {
      log.bFoundLogged = true;
      if (!pfsMission->IsWaitingRoom())
      {
        PutProbes(pfsMission);
        if (GetMode() == modeRuleOff)
          ShowHomes(pmission);
      }
    }

    for (SideLinkIGC* psl = pmission->GetSides()->first(); psl; psl = psl->next())
    {
      IsideIGC* pside = psl->data();
      if (!IsPlaying(pside))
        continue;
      for (ClusterLinkIGC* pcl = pmission->GetClusters()->first(); pcl; pcl = pcl->next())
      {
        for (ModelLinkIGC* pml = pcl->data()->GetModels()->first(); pml; pml = pml->next())
        {
          ImodelIGC* pmodel = pml->data();
          for (const Kind& kind : c_rgKinds)
          {
            if (pmodel->GetObjectType() != kind.type)
              continue;
            std::set<ObjectID>& found = log.found[std::make_pair(pside->GetObjectID(), kind.type)];
            if (found.find(pmodel->GetObjectID()) != found.end() || !IsInSight(pmodel, pside))
              continue;
            found.insert(pmodel->GetObjectID());
            if (kind.type == OT_warp)
              found.insert(static_cast<IwarpIGC*>(pmodel)->GetDestination()->GetObjectID());
          }
        }
      }

      for (ClusterLinkIGC* pcl = pmission->GetClusters()->first(); pcl; pcl = pcl->next())
      {
        for (const Kind& kind : c_rgKinds)
        {
          const std::set<ObjectID>& found = log.found[std::make_pair(pside->GetObjectID(), kind.type)];
          std::string strFound, strThere;
          for (ModelLinkIGC* pml = pcl->data()->GetModels()->first(); pml; pml = pml->next())
          {
            if (pml->data()->GetObjectType() != kind.type)
              continue;
            AddNumber(strThere, pml->data()->GetObjectID());
            if (found.find(pml->data()->GetObjectID()) != found.end())
              AddNumber(strFound, pml->data()->GetObjectID());
          }
          char szWhat[80];
          sprintf_s(szWhat, "sector %d side %d found %s", pcl->data()->GetObjectID(), pside->GetObjectID(), kind.szName);
          LogNews(pfsMission, timeNow, szWhat, "[" + strFound + "] of [" + strThere + "]");
        }
      }
    }
  }

  // Puts the other team's player where our team's radar at our base shows them, or where nothing of ours does. They stay in one sector for
  // that, so they slip out of sight as a ship does that flies away.
  void MoveOther(CFSPlayer* pfsPlayer, bool bInSight)
  {
    CFSMission* pfsMission = pfsPlayer->GetMission();
    IsideIGC*   pside = pfsPlayer->GetSide();
    IstationIGC* pstation = pfsMission->GetBase(pside);
    IshipIGC*   pship = NULL;
    for (ShipLinkIGC* psl = pfsMission->GetIGCMission()->GetShips()->first(); psl && !pship; psl = psl->next())
    {
      if (ISPLAYER(psl->data()) && psl->data()->GetSide() != pside && psl->data()->GetCluster() && !psl->data()->GetParentShip())
        pship = psl->data();
    }
    if (!pstation || !pship)
    {
      debugf("Look test: there is no base or nobody of another team in space\n");
      return;
    }

    CFSPlayer* pfsOther = GETFSSHIP(pship)->GetPlayer();
    pship->SetVelocity(Vector::GetZero());
    if (pship->GetCluster() != pstation->GetCluster())
    {
      // as through an aleph
      pfsOther->SetWarpState();
      pship->SetPosition(pstation->GetPosition() + Vector(0.0f, 0.0f, 9000.0f));
      pship->SetCluster(pstation->GetCluster());
    }

    // The first place that will do, and for out of sight another 1000 away, so that nothing at the edge of the radar matters. To the sides first:
    // up and down a sector ends at a fifth of the distance, and a ship behind that is destroyed in half a minute.
    const Vector c_rgDirections[] = { Vector(1.0f, 0.0f, 0.0f), Vector(-1.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f),
                                      Vector(0.0f, -1.0f, 0.0f), Vector(0.0f, 0.0f, 1.0f), Vector(0.0f, 0.0f, -1.0f) };
    const float radius = pstation->GetRadius() + pship->GetRadius();
    bool  bFound = false;
    float distance = bInSight ? 300.0f : 2000.0f;
    for (; !bFound && distance <= (bInSight ? 2000.0f : 20000.0f); distance += bInSight ? 100.0f : 500.0f)
    {
      for (const Vector& direction : c_rgDirections)
      {
        pship->SetPosition(pstation->GetPosition() + direction * (radius + distance));
        if (IsInSight(pship, pside) != bInSight)
          continue;
        if (!bInSight)
        {
          pship->SetPosition(pstation->GetPosition() + direction * (radius + distance + 1000.0f));
          if (IsInSight(pship, pside))
            continue;
        }
        bFound = true;
        break;
      }
    }

    // Their game has to take that place, as when the server doesn't accept where it says the ship is
    BEGIN_PFM_CREATE(g.fm, pfmReset, S, SHIP_RESET)
    END_PFM_CREATE
    pship->ExportShipUpdate(&(pfmReset->shipupdate));
    pfmReset->cookie = pfsOther->NewCookie();
    g.fm.SendMessages(pfsOther->GetConnection(), FM_GUARANTEED, FM_FLUSH);

    debugf("Look test: at %u ship %d was put %s sight of side %d, %.0f from %s%s\n", g.timeNow.clock(), pship->GetObjectID(),
      bInSight ? "in" : "out of", pside->GetObjectID(), (pship->GetPosition() - pstation->GetPosition()).Length(), pstation->GetName(),
      bFound ? "" : ", but no place would do");
  }

  // The place that a flight starts from again and again, and the pass that is written down. One player at a time.
  struct Flight
  {
    CFSPlayer*  pfsPlayer = NULL; // only to compare with
    SectorID    sectorID = NA;
    Vector      position;
    Orientation orientation;
    int         number = 0;
    bool        bLogs = false;
    Time        timeBegan;
  };
  Flight g_flight;
  const float c_secondsPass = 120.0f;

  void RememberPlace(CFSPlayer* pfsPlayer)
  {
    IshipIGC* pship = pfsPlayer->GetIGCShip();
    if (!pship->GetCluster() || pship->GetParentShip())
    {
      debugf("Flight test: no place remembered, as the ship isn't flying\n");
      return;
    }
    g_flight.pfsPlayer   = pfsPlayer;
    g_flight.sectorID    = pship->GetCluster()->GetObjectID();
    g_flight.position    = pship->GetPosition();
    g_flight.orientation = pship->GetOrientation();
    g_flight.bLogs       = false;
    debugf("Flight test: place remembered, %.2f %.2f %.2f, radius %.2f\n", g_flight.position.x, g_flight.position.y, g_flight.position.z,
      pship->GetRadius());
  }

  void BackToPlace(CFSPlayer* pfsPlayer)
  {
    IshipIGC*    pship = pfsPlayer->GetIGCShip();
    IclusterIGC* pcluster = pfsPlayer->GetMission()->GetIGCMission()->GetCluster(g_flight.sectorID);
    if (g_flight.pfsPlayer != pfsPlayer || !pcluster || !pship->GetCluster() || pship->GetParentShip())
    {
      debugf("Flight test: no pass, as no place is remembered or the ship isn't flying\n");
      return;
    }

    // As through an aleph, also in the same sector: only then does their game take the heading from the server, and not just the place
    pfsPlayer->SetWarpState();
    pship->SetVelocity(Vector::GetZero());
    for (Axis axis = c_axisYaw; axis <= c_axisRoll; axis++)
      pship->SetCurrentTurnRate(axis, 0.0f);
    pship->SetOrientation(g_flight.orientation);
    pship->SetPosition(g_flight.position);
    pship->SetCluster(pcluster);

    g_flight.number++;
    g_flight.bLogs = true;
    g_flight.timeBegan = g.timeNow;
    debugf("Flight test: pass %d begins\n", g_flight.number);
  }
}

namespace LookTest
{

bool IsRuleOff()
{
  return GetMode() == modeRuleOff;
}

void Begin(CFSMission* pfsMission)
{
  if (GetMode() == modeOff)
    return;
  GetLog(pfsMission) = MatchLog();
  debugf("Look test: at %u match %x gets a new map\n", Time::Now().clock(), pfsMission->GetCookie());
}

void LogSight(CFSMission* pfsMission, Time timeNow)
{
  if (GetMode() == modeOff)
    return;

  LogFound(pfsMission, timeNow);
  ImissionIGC* pmission = pfsMission->GetIGCMission();
  for (ClusterLinkIGC* pcl = pmission->GetClusters()->first(); pcl; pcl = pcl->next())
  {
    for (SideLinkIGC* psl = pmission->GetSides()->first(); psl; psl = psl->next())
    {
      IsideIGC* pside = psl->data();
      if (!IsPlaying(pside))
        continue;
      std::string strSeen, strThere;
      for (ShipLinkIGC* psh = pcl->data()->GetShips()->first(); psh; psh = psh->next())
      {
        if (psh->data()->GetParentShip() || !psh->data()->GetBaseHullType()) // gunners go with their ship
          continue;
        AddNumber(strThere, psh->data()->GetObjectID());
        if (IsInSight(psh->data(), pside))
          AddNumber(strSeen, psh->data()->GetObjectID());
      }
      char szWhat[80];
      sprintf_s(szWhat, "sector %d side %d sees", pcl->data()->GetObjectID(), pside->GetObjectID());
      LogNews(pfsMission, timeNow, szWhat, "[" + strSeen + "] of [" + strThere + "]");
    }
  }
}

void LogFlight(CFSPlayer* pfsPlayer, const ClientShipUpdate& update)
{
  if (!g_flight.bLogs || pfsPlayer != g_flight.pfsPlayer)
    return;
  const float seconds = update.time - g_flight.timeBegan;
  if (seconds > c_secondsPass)
  {
    g_flight.bLogs = false;
    return;
  }
  Orientation orientation;
  Vector      velocity;
  update.orientation.Export(&orientation);
  update.velocity.Export(&velocity);
  const Vector& forward = orientation.GetForward();
  debugf("Flight test: pass %d at %d ms, place %.2f %.2f %.2f, forward %.4f %.4f %.4f, speed %.2f\n", g_flight.number,
    std::max(0, int(seconds * 1000.0f)), update.position.x, update.position.y, update.position.z, forward.x, forward.y, forward.z,
    velocity.Length());
}

bool DoCommand(CFSPlayer* pfsPlayer, const char* szMessage)
{
  const bool bBack = strcmp(szMessage, "local test: back to that place") == 0;
  if (bBack || strcmp(szMessage, "local test: remember this place") == 0)
  {
    CFSMission* pfsMission = pfsPlayer->GetMission();
    if (IsLocalTestServer() && pfsMission && pfsMission->GetStage() == STAGE_STARTED)
    {
      if (bBack)
        BackToPlace(pfsPlayer);
      else
        RememberPlace(pfsPlayer);
    }
    return true;
  }

  const bool bInSight = strcmp(szMessage, "local test: put the other player in our sight") == 0;
  if (!bInSight && strcmp(szMessage, "local test: put the other player out of our sight") != 0)
    return false;
  CFSMission* pfsMission = pfsPlayer->GetMission();
  if (IsLocalTestServer() && pfsMission && pfsMission->GetStage() == STAGE_STARTED && pfsPlayer->GetSide() && pfsPlayer->GetSide()->GetObjectID() >= 0)
    MoveOther(pfsPlayer, bInSight);
  return true;
}

}
