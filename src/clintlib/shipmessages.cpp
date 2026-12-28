/*-------------------------------------------------------------------------
 * shipmessages.cpp
 *
 * A list in the log of every message about ships, wormholes, rocks, bases and probes that the server sends us, with the time and what's in
 * it, whatever the game does with it. It's for a test, and off unless the setting Debug.ShipMessages is on.
 * A line is
 *
 *   Ship message 12: at 5012345 side 1 look 4 FM_S_LOOK_SHIPS in 4 ships [3,7]
 *
 * The number is the message's, as a long one has more than one line. The time is this PC's clock, which a server on the same PC has too.
 * Then our team, the sector that we look at (-1 for none), the message, the sector that it names (-1 for none) and the ships. For the
 * others it's
 *
 *   Thing message: at 5012345 side 1 look 4 FM_S_ASTEROIDS_UPDATE in -1 rocks [12,15]
 *-----------------------------------------------------------------------*/

#include "pch.h"

static const char* GetThingName(ObjectType type)
{
    switch (type)
    {
        case OT_warp:       return "wormholes";
        case OT_asteroid:   return "rocks";
        case OT_station:    return "bases";
        case OT_probe:      return "probes";
        default:            return NULL;
    }
}

static void LogThings(FEDMESSAGE* pfm, SideID sideID, SectorID lookID, ObjectType type, SectorID sectorID, const std::vector<ObjectID>& things)
{
    const char* szThing = GetThingName(type);
    for (size_t i = 0; szThing && i < things.size(); )
    {
        std::string strThings;
        for (int c = 0; c < 100 && i < things.size(); c++, i++)
            strThings += (c > 0 ? "," : "") + std::to_string(things[i]);
        debugf("Thing message: at %u side %d look %d %s in %d %s [%s]\n", Time::Now().clock(), sideID, lookID, GetMessageName(pfm->fmid),
            sectorID, szThing, strThings.c_str());
    }
}

// The numbers in one of the lists of what state things are in
template <class State, class ID>
static std::vector<ObjectID> GetStateNumbers(const State* pstates, int cb, ID State::* pid)
{
    std::vector<ObjectID> things;
    for (int i = 0; pstates && i < cb / int(sizeof(State)); i++)
    {
        const State state = pstates[i];
        things.push_back(state.*pid);
    }
    return things;
}

static void LogThingMessage(FEDMESSAGE* pfm, SideID sideID, SectorID lookID)
{
    auto log = [&](ObjectType type, SectorID sectorID, ObjectID id) { LogThings(pfm, sideID, lookID, type, sectorID, { id }); };

    switch (pfm->fmid)
    {
        case FM_S_EXPORT:
        {
            CASTPFM(pfmExport, S, EXPORT, pfm);
            const void* pdata = FM_VAR_REF(pfmExport, exportData);
            const int   cb = pfmExport->cbexportData;
            if (pfmExport->objecttype == OT_warp && cb >= int(sizeof(DataWarpIGC)))
                log(OT_warp, ((const DataWarpIGC*)pdata)->clusterID, ((const DataWarpIGC*)pdata)->warpDef.warpID);
            else if (pfmExport->objecttype == OT_asteroid && cb >= int(sizeof(DataAsteroidIGC)))
                log(OT_asteroid, ((const DataAsteroidIGC*)pdata)->clusterID, ((const DataAsteroidIGC*)pdata)->asteroidDef.asteroidID);
            else if (pfmExport->objecttype == OT_station && cb >= int(sizeof(DataStationIGC)))
                log(OT_station, ((const DataStationIGC*)pdata)->clusterID, ((const DataStationIGC*)pdata)->stationID);
            else if (pfmExport->objecttype == OT_probe && cb >= int(sizeof(DataProbeExport)))
                log(OT_probe, ((const DataProbeExport*)pdata)->clusterID, ((const DataProbeExport*)pdata)->probeID);
            break;
        }
        case FM_S_STATIONS_UPDATE:
        {
            CASTPFM(pfmStations, S, STATIONS_UPDATE, pfm);
            LogThings(pfm, sideID, lookID, OT_station, NA, GetStateNumbers((const StationState*)(FM_VAR_REF(pfmStations, rgStationStates)),
                pfmStations->cbrgStationStates, &StationState::stationID));
            break;
        }
        case FM_S_PROBES_UPDATE:
        {
            CASTPFM(pfmProbes, S, PROBES_UPDATE, pfm);
            LogThings(pfm, sideID, lookID, OT_probe, NA, GetStateNumbers((const ProbeState*)(FM_VAR_REF(pfmProbes, rgProbeStates)),
                pfmProbes->cbrgProbeStates, &ProbeState::probeID));
            break;
        }
        case FM_S_ASTEROIDS_UPDATE:
        {
            CASTPFM(pfmAsteroids, S, ASTEROIDS_UPDATE, pfm);
            LogThings(pfm, sideID, lookID, OT_asteroid, NA, GetStateNumbers((const AsteroidState*)(FM_VAR_REF(pfmAsteroids, rgAsteroidStates)),
                pfmAsteroids->cbrgAsteroidStates, &AsteroidState::asteroidID));
            break;
        }
        case FM_S_CLUSTERINFO:
        {
            // Every way between sectors at once, without numbers. Only bots may get that.
            CASTPFM(pfmInfo, S, CLUSTERINFO, pfm);
            if (pfmInfo->warpFromClusterIDs[0] != NA)
                log(OT_warp, NA, NA);
            break;
        }
        case FM_S_OBJECT_SPOTTED:
        {
            CASTPFM(pfmSpotted, S, OBJECT_SPOTTED, pfm);
            log(pfmSpotted->otObject, NA, pfmSpotted->oidObject);
            log(pfmSpotted->otSpotter, NA, pfmSpotted->oidSpotter);
            break;
        }
        case FM_S_SINGLE_SHIP_UPDATE:
        {
            // What a ship in our own sector is doing, and where it's going
            CASTPFM(pfmShip, S, SINGLE_SHIP_UPDATE, pfm);
            const std::pair<ObjectType, ObjectID> rgNamed[] = { { pfmShip->otTarget, pfmShip->oidTarget }, { pfmShip->otAccepted, pfmShip->oidAccepted },
                { pfmShip->otPlan, pfmShip->oidPlan }, { OT_warp, pfmShip->oidWaypointWarp }, { pfmShip->otRipcord, pfmShip->oidRipcord } };
            for (const auto& named : rgNamed)
            {
                if (named.second != NA)
                    log(named.first, NA, named.second);
            }
            break;
        }
        case FM_CS_FIRE_MISSILE:
        {
            CASTPFM(pfmMissile, CS, FIRE_MISSILE, pfm);
            if (pfmMissile->targetID != NA)
                log(pfmMissile->targetType, pfmMissile->clusterID, pfmMissile->targetID);
            break;
        }
        case FM_S_KILL_SHIP:
        {
            CASTPFM(pfmKill, S, KILL_SHIP, pfm);
            if (pfmKill->idCredit != NA)
                log(pfmKill->typeCredit, NA, pfmKill->idCredit);
            break;
        }
        case FM_CS_ORDER_CHANGE:
        {
            CASTPFM(pfmOrder, CS, ORDER_CHANGE, pfm);
            if (pfmOrder->objectID != NA)
                log(pfmOrder->objectType, NA, pfmOrder->objectID);
            break;
        }
        case FM_S_WARP_WAYPOINT:
        {
            CASTPFM(pfmWaypoint, S, WARP_WAYPOINT, pfm);
            if (pfmWaypoint->oidWarp != NA)
                log(OT_warp, NA, pfmWaypoint->oidWarp);
            break;
        }
        case FM_S_RIPCORD_ACTIVATE:
        {
            CASTPFM(pfmRipcord, S, RIPCORD_ACTIVATE, pfm);
            log(pfmRipcord->otRipcord, pfmRipcord->sidRipcord, pfmRipcord->oidRipcord);
            break;
        }
        case FM_S_SHIP_STATUS:
        {
            CASTPFM(pfmStatus, S, SHIP_STATUS, pfm);
            if (pfmStatus->status.GetState() == c_ssDocked && !pfmStatus->status.GetUnknown() && pfmStatus->status.GetStationID() != NA)
                log(OT_station, pfmStatus->status.GetSectorID(), pfmStatus->status.GetStationID());
            break;
        }

#define ONE_THING(NAME, TYPE, SECTOR, FIELD) \
        case FM_S_##NAME: \
        { \
            CASTPFM(pfmOne, S, NAME, pfm); \
            log(TYPE, SECTOR, pfmOne->FIELD); \
            break; \
        }
        ONE_THING(ASTEROID_MINED, OT_asteroid, pfmOne->clusterID, asteroidID)
        ONE_THING(ASTEROID_DRAINED, OT_asteroid, pfmOne->clusterID, asteroidID)
        ONE_THING(ASTEROID_DESTROYED, OT_asteroid, pfmOne->clusterID, asteroidID)
        ONE_THING(BUILDINGEFFECT_DESTROYED, OT_asteroid, NA, asteroidID)
        ONE_THING(PROBE_DESTROYED, OT_probe, pfmOne->clusterID, probeID)
        ONE_THING(STATION_DESTROYED, OT_station, NA, stationID)
        ONE_THING(STATION_CAPTURE, OT_station, NA, stationID)
        ONE_THING(WARP_BOMB, OT_warp, NA, warpidBombed)
#undef ONE_THING

        default:
            break;
    }
}

void BaseClient::LogShipMessage(FEDMESSAGE* pfm)
{
    LogThingMessage(pfm, m_ship ? GetSideID() : NA, m_lookCluster ? m_lookCluster->GetObjectID() : NA);

    std::vector<ShipID> ships;
    SectorID    sectorID = NA;
    std::string strMore;

    switch (pfm->fmid)
    {
        case FM_S_LOOK_SHIPS:
        {
            CASTPFM(pfmShips, S, LOOK_SHIPS, pfm);
            const LookShip* pls = (const LookShip*)(FM_VAR_REF(pfmShips, rgShips));
            for (int i = 0; pls && i < int(pfmShips->cbrgShips / sizeof(LookShip)); i++)
            {
                LookShip ship = pls[i];
                ships.push_back(ship.shipID);
            }
            sectorID = pfmShips->sectorID;
            break;
        }
        case FM_S_LOOK_HERE:
        {
            CASTPFM(pfmLookHere, S, LOOK_HERE, pfm);
            ships.push_back(pfmLookHere->shipID);
            sectorID = pfmLookHere->sectorID;
            break;
        }
        case FM_S_POD_HELP:
        {
            CASTPFM(pfmPodHelp, S, POD_HELP, pfm);
            ships.push_back(pfmPodHelp->shipID);
            break;
        }
        case FM_S_SHIP_MARK:
        {
            CASTPFM(pfmMark, S, SHIP_MARK, pfm);
            if (pfmMark->sectorID == NA)
                return; // the mark is gone, and the rest of it means nothing
            ships.push_back(pfmMark->shipID);
            sectorID = pfmMark->sectorID;
            strMore = " seen at " + std::to_string(pfmMark->timeSeen.clock());
            break;
        }
        case FM_S_LIGHT_SHIPS_UPDATE:
        {
            CASTPFM(pfmLight, S, LIGHT_SHIPS_UPDATE, pfm);
            const ShipID* pid = (const ShipID*)(FM_VAR_REF(pfmLight, rgInactiveTurretUpdates));
            for (int i = 0; pid && i < int(pfmLight->cbrgInactiveTurretUpdates / sizeof(ShipID)); i++)
                ships.push_back(pid[i]);
            const ServerLightShipUpdate* plsu = (const ServerLightShipUpdate*)(FM_VAR_REF(pfmLight, rgLightShipUpdates));
            for (int i = 0; plsu && i < int(pfmLight->cbrgLightShipUpdates / sizeof(ServerLightShipUpdate)); i++)
                ships.push_back(ShipID(plsu[i].shipID));
            break;
        }
        case FM_S_HEAVY_SHIPS_UPDATE:
        {
            CASTPFM(pfmHeavy, S, HEAVY_SHIPS_UPDATE, pfm);
            const ServerActiveTurretUpdate* patu = (const ServerActiveTurretUpdate*)(FM_VAR_REF(pfmHeavy, rgActiveTurretUpdates));
            for (int i = 0; patu && i < int(pfmHeavy->cbrgActiveTurretUpdates / sizeof(ServerActiveTurretUpdate)); i++)
                ships.push_back(ShipID(patu[i].shipID));
            const ServerHeavyShipUpdate* phsu = (const ServerHeavyShipUpdate*)(FM_VAR_REF(pfmHeavy, rgHeavyShipUpdates));
            for (int i = 0; phsu && i < int(pfmHeavy->cbrgHeavyShipUpdates / sizeof(ServerHeavyShipUpdate)); i++)
                ships.push_back(ShipID(phsu[i].shipID));
            break;
        }
        case FM_CS_FIRE_MISSILE:
        {
            CASTPFM(pfmMissile, CS, FIRE_MISSILE, pfm);
            ships.push_back(pfmMissile->launcherID);
            sectorID = pfmMissile->clusterID;
            break;
        }
        case FM_S_SHIP_STATUS:
        {
            CASTPFM(pfmStatus, S, SHIP_STATUS, pfm);
            ships.push_back(pfmStatus->shipID);
            sectorID = pfmStatus->status.GetSectorID();
            if (pfmStatus->status.GetUnknown())
                strMore = " out of sight"; // the sector is an old one
            break;
        }

#define ONE_SHIP(TYPE, NAME, FIELD) \
        case FM_##TYPE##_##NAME: \
        { \
            CASTPFM(pfmOne, TYPE, NAME, pfm); \
            ships.push_back(ShipID(pfmOne->FIELD)); \
            break; \
        }
        ONE_SHIP(S, SINGLE_SHIP_UPDATE, shipupdate.shipID)
        ONE_SHIP(S, LOADOUT_CHANGE, sidShip)
        ONE_SHIP(S, FIRE_EXPENDABLE, launcherID)
        ONE_SHIP(S, WARP_WAYPOINT, shipID)
        ONE_SHIP(S, RIPCORD_ACTIVATE, shipidRipcord)
        ONE_SHIP(S, RIPCORD_ABORTED, shipidRipcord)
        ONE_SHIP(S, ADD_PART, shipID)
        ONE_SHIP(S, ENTER_LIFEPOD, shipID)
        ONE_SHIP(S, EJECT, shipID)
        ONE_SHIP(S, RELAUNCH_SHIP, shipID)
        ONE_SHIP(S, KILL_SHIP, shipID)
        ONE_SHIP(S, SHIP_DELETE, shipID)
        ONE_SHIP(CS, ORDER_CHANGE, shipID)
        ONE_SHIP(CS, DROP_PART, shipID)
        ONE_SHIP(CS, SWAP_PART, shipID)
        ONE_SHIP(CS, RELOAD, shipID)
#undef ONE_SHIP

        default:
            return;
    }

    static unsigned int s_cMessages = 0;
    s_cMessages++;
    size_t i = 0;
    do
    {
        std::string strShips;
        for (int c = 0; c < 100 && i < ships.size(); c++, i++)
            strShips += (c > 0 ? "," : "") + std::to_string(ships[i]);
        debugf("Ship message %u: at %u side %d look %d %s in %d ships [%s]%s\n", s_cMessages, Time::Now().clock(), m_ship ? GetSideID() : NA,
            m_lookCluster ? m_lookCluster->GetObjectID() : NA, GetMessageName(pfm->fmid), sectorID, strShips.c_str(), strMore.c_str());
    } while (i < ships.size());
}
