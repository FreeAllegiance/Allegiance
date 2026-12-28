#include "pch.h"
#include "trekmdl.h"
#include "teamcolor.h"
#include "trekctrls.h"
#include "sectormap.h"
#include "symbolpictures.h"
#include "drawshape.h"
#include "teleportpane.h"
#include <baselook.h>
#include <mapclick.h>
#include <sectoricons.h>
#include <sectorlook.h>

const Color c_rgColorNeutral(0.5f, 0.5f, 0.5f);

//Xynth #208 The colour a marked sector flashes in on the minimap
static Color GetHighlightColor(ClusterHighlight ch)
{
    return (ch == c_chDanger) ? Color::Red() : Color::Cyan();
}

void GetClusterOwners(IclusterIGC*    pcluster, SideID& sideOwner, SideID& sideSecondaryOwner)
{
    assert (c_cSidesMax == 6);
    int nStations[c_cSidesMax] = {0, 0, 0, 0, 0, 0};

    // count the stations by side
    for (StationLinkIGC*    psl = pcluster->GetStations()->first();
         (psl != NULL);
         psl = psl->next())
    {
        if (!psl->data()->GetStationType()->HasCapability(c_sabmPedestal))
            nStations[psl->data()->GetSide()->GetObjectID()]++;
    }

    // the owner is the one with the most stations
    int     nStationsOwner = 0;
    int     nStationsSecondaryOwner = 0;
    sideOwner = NA;
    sideSecondaryOwner = NA;
    SideID  sideID;
    for (sideID = 0; sideID < c_cSidesMax; sideID++)
    {
        if (nStations[sideID] > nStationsOwner)
        {
            // demote the current top owner
            sideSecondaryOwner = sideOwner;
            nStationsSecondaryOwner = nStationsOwner;

            // track the new top owner
            sideOwner = sideID;
            nStationsOwner = nStations[sideID];
        }
        else if (nStations[sideID] > nStationsSecondaryOwner)
        {
            sideSecondaryOwner = sideID;
            nStationsSecondaryOwner = nStations[sideID];
        }
    }
}

int GetClusterPopulation(IclusterIGC*   pcluster, IsideIGC*  pside)
{
    int n = 0;

    SectorID    sectorID = pcluster->GetObjectID();

    for (ShipLinkIGC*   psl = pside->GetShips()->first(); (psl != NULL); psl = psl->next())
    {
        IshipIGC*   pship = psl->data();

        if (pship->GetSide() == pside)
        {
            PlayerInfo* ppi = (PlayerInfo*)(pship->GetPrivateData());
            if (ppi && (ppi->LastSeenSector() == sectorID) && (ppi->StatusIsCurrent()))
            {
                if (ppi->LastSeenState() != c_ssObserver && ppi->LastSeenState() != c_ssTurret)
                {
                    IhullTypeIGC* pht = trekClient.GetCore()->GetHullType(ppi->LastSeenShipType());

                    if (pht != NULL && !(pht->GetCapabilities() & c_habmLifepod))
                        n++;
                }
            }
        }
    }

    return n;
}

bool IsClusterKnown(IclusterIGC* pcluster)
{
    return pcluster->GetModels()->n() != 0;
}

bool IsClusterOnMaps(IclusterIGC* pcluster)
{
    SectorLookFacts facts;
    facts.bMatchRunning = trekClient.MyMission() && trekClient.MyMission()->GetStage() == STAGE_STARTED;
    facts.bOnTeam = trekClient.GetSideID() >= 0;
    facts.bSectorExists = true;
    return ShowsSectorOnMaps(GetWindow()->ShowsOtherSectors(), facts, IsClusterKnown(pcluster));
}

bool HasFoundNothing(IclusterIGC* pcluster)
{
    if (!GetWindow()->ShowsOtherSectors())
        return false; // then only sectors that our team knows are on the maps, and orders work as they always did

    // An order makes a buoy where it goes, also one that was typed, so a buoy doesn't mean that anybody was there
    for (ModelLinkIGC* plink = pcluster->GetModels()->first(); plink != NULL; plink = plink->next())
        if (plink->data()->GetObjectType() != OT_buoy)
            return false;
    return true;
}

// The object of a teammate far away still has the hull that we last saw it with. The server tells us the one it has now.
static IhullTypeIGC* GetHullNow(IshipIGC* pship)
{
    if (pship == trekClient.GetShip())
        return pship->GetBaseHullType();
    PlayerInfo* ppi = (PlayerInfo*)(pship->GetPrivateData());
    return ppi ? trekClient.m_pCoreIGC->GetHullType(ppi->LastSeenShipType()) : NULL;
}

// The sectors with a ship that this one can ripcord to
static std::vector<IclusterIGC*> GetSectorsWithRipcordShip(IshipIGC* pshipSource)
{
    std::vector<IclusterIGC*> clusters;
    IhullTypeIGC* phtSource = GetHullNow(pshipSource);
    const HullAbilityBitMask habm = (phtSource && phtSource->HasCapability(c_habmCanLtRipcord))
        ? (c_habmIsRipcordTarget | c_habmIsLtRipcordTarget)
        : c_habmIsRipcordTarget;

    IsideIGC* pside = trekClient.GetSide();
    const bool bAllies = trekClient.MyMission()->GetMissionParams().bAllowAlliedRip;
    const ShipListIGC* pships = bAllies ? trekClient.m_pCoreIGC->GetShips() : pside->GetShips();
    for (ShipLinkIGC* psl = pships->first(); psl != NULL; psl = psl->next())
    {
        IshipIGC* pship = psl->data();
        if (pship == pshipSource || (bAllies && !pship->GetSide()->AlliedSides(pside, pship->GetSide())))
            continue;
        IclusterIGC* pcluster = trekClient.GetRipcordCluster(pship, habm);
        if (pcluster)
            clusters.push_back(pcluster);
    }
    return clusters;
}

bool HasNoWay(IclusterIGC* pcluster, IshipIGC* pship)
{
    if (!HasFoundNothing(pcluster))
        return false;

    // As CshipIGC::bShouldUseRipcord has it. A miner never ripcords to a ship.
    if (pship->GetPilotType() < c_ptPlayer || pship->GetFlag() != NA)
        return true;
    IshipIGC* pshipSource = pship->GetSourceShip();
    IhullTypeIGC* pht = GetHullNow(pshipSource);
    if (pht && pht->HasCapability(c_habmNoRipcord))
        return true;
    const std::vector<IclusterIGC*> clusters = GetSectorsWithRipcordShip(pshipSource);
    return std::find(clusters.begin(), clusters.end(), pcluster) == clusters.end();
}

void TellNoWay(IclusterIGC* pcluster)
{
    debugf("Map: no way to %s\n", pcluster->GetName());
    trekClient.PostText(false, "%s.", GetNoWayText(pcluster->GetName()).c_str());
    trekClient.PlaySoundEffect(errorSound);
}

ClusterWarning GetClusterWarning(IclusterIGC* pcluster)
{
    return GetClusterWarning(pcluster->GetClusterSite()->GetClusterAssetMask(),
        trekClient.MyMission()->GetMissionParams().bInvulnerableStations);
}

bool IsClusterWarningMarked(ClusterWarning cw)
{
    return cw >= c_cwCombatInCluster;
}

WarningMark GetWarningMark(ClusterWarning cw)
{
    return cw >= c_cwStationThreatened ? WarningMark::Station
        : cw >= c_cwCapitalInCluster ? WarningMark::Capital
        : cw >= c_cwBomberInCluster ? WarningMark::Bomber
        : cw >= c_cwMinerThreatened ? WarningMark::Miner
        : cw >= c_cwCombatInCluster ? WarningMark::Combat
        : WarningMark::None;
}

std::vector<ClusterAsset> GetClusterAssets(IclusterIGC* pcluster)
{
    std::vector<ClusterAsset> assets;

    for (StationLinkIGC*    psl = pcluster->GetStations()->first(); (psl != NULL); psl = psl->next())
    {
        IstationIGC*    pstation = psl->data();
        if (!pstation->GetStationType()->HasCapability(c_sabmPedestal))
            assets.push_back({ pstation->GetIcon(), pstation->GetName(), pstation->GetSide(), true, NA });
    }

    SectorID    sid = pcluster->GetObjectID();
    for (ShipLinkIGC*       psl = trekClient.m_pCoreIGC->GetShips()->first(); (psl != NULL); psl = psl->next())
    {
        PlayerInfo* ppi = (PlayerInfo*)(psl->data()->GetPrivateData());
        if (ppi &&
            ppi->StatusIsCurrent() &&
            (ppi->LastSeenState() == c_ssFlying) &&
            (ppi->LastSeenSector() == sid))
        {
            HullID          hid = ppi->LastSeenShipType();
            IhullTypeIGC*   pht = trekClient.m_pCoreIGC->GetHullType(hid);
            if (pht)
                assets.push_back({ pht->GetIcon(), pht->GetName(), psl->data()->GetSide(), false, hid });
        }
    }

    return assets;
}

std::vector<ClusterIcon> GetClusterIcons(IclusterIGC* pcluster, bool bNewRow)
{
    std::vector<ClusterIcon> icons;
    IsideIGC* psideMe = trekClient.GetSide();
    for (const ClusterAsset& asset : GetClusterAssets(pcluster))
    {
        AddMapIcon(icons, (Surface*)asset.picon, asset.pside, GetMapIconOrder(
            bNewRow, asset.bStation, asset.pside == psideMe, asset.pside->GetObjectID(), c_cSidesMax, asset.sortOrder));
    }
    return icons;
}

std::vector<SpecialAsteroids> GetSpecialAsteroids(IclusterIGC* pcluster)
{
    // the highest capabilities first
    std::map<AsteroidAbilityBitMask, SpecialAsteroids, std::greater<AsteroidAbilityBitMask>> kinds;
    for (AsteroidLinkIGC* plink = pcluster->GetAsteroids()->first(); plink != NULL; plink = plink->next())
    {
        const AsteroidAbilityBitMask aabm = plink->data()->GetCapabilities();

        // if this asteroid has any special capabilities besides being buildable
        if ((aabm & ~c_aabmBuildable) != 0)
        {
            SpecialAsteroids& asteroids = kinds[aabm];
            ++asteroids.count;
            asteroids.psurfaceIcon = (Surface*)plink->data()->GetIcon();
            asteroids.bHelium = (aabm & (c_aabmMineHe3 | c_aabmMineLotsHe3)) != 0;
        }
    }

    std::vector<SpecialAsteroids> result;
    for (const auto& kind : kinds)
        result.push_back(kind.second);
    return result;
}

int GetProbesInCluster(IclusterIGC* pcluster)
{
    int probeCount = 0;
    for (ProbeLinkIGC*  ppl = pcluster->GetProbes()->first(); (ppl != NULL); ppl = ppl->next())
    {
        IprobeIGC*  pprobe = ppl->data();
        if (pprobe->GetSide() == trekClient.GetShip()->GetSide() &&
            (pprobe->GetProbeType()->GetCapabilities() == 0 || pprobe->GetProbeType()->GetCapabilities() >= c_eabmRescue)) //Imago 8/10
            probeCount++;
    }
    return probeCount;
}

float GetHeliumInCluster(IclusterIGC* pcluster)
{
    float fOre = 0;
    IsideIGC*   psideMine = trekClient.GetShip()->GetSide();
    for (AsteroidLinkIGC* asteriodLink = pcluster->GetAsteroids()->first();
        asteriodLink != NULL; asteriodLink = asteriodLink->next())
    {
        AsteroidAbilityBitMask aabm = asteriodLink->data()->GetCapabilities();

        // if we can mine helium at this asteroid
        if ((aabm & c_aabmMineHe3) != 0)
        {
            // count it.
            //Xynth #100 7/2010
            //fOre += asteriodLink->data()->GetOre();
            fOre += asteriodLink->data()->GetOreSeenBySide(psideMine);
        }
    }

    return fOre;
}

bool HasOtherBase(IclusterIGC* pcluster)
{
    // a lesson has no server that moves us
    IstationIGC* pstation = trekClient.m_fm.IsConnected() ? trekClient.GetShip()->GetStation() : NULL;
    return pstation != NULL && pstation->GetCluster() != pcluster && FindLaunchBase(pcluster) != NULL;
}

static bool HasBuildableAsteroid(IclusterIGC*           pcluster,
                                 AsteroidAbilityBitMask aabm1,
                                 AsteroidAbilityBitMask aabm2)
{
    AsteroidAbilityBitMask  aabm = (aabm1 != 0) ? aabm1 : aabm2;
    if ((aabm & ~c_aabmBuildable) != 0)
    {
        aabm &= ~c_aabmBuildable;
        for (AsteroidLinkIGC*   pal = pcluster->GetAsteroids()->first(); (pal != NULL); pal = pal->next())
        {
            if (pal->data()->HasCapability(aabm))
                return true;
        }
    }
    else if (aabm == c_aabmBuildable)
    {
        for (AsteroidLinkIGC*   pal = pcluster->GetAsteroids()->first(); (pal != NULL); pal = pal->next())
        {
            if (pal->data()->HasCapability(aabm))
                return true;
        }
    }

    return false;
}

bool IsClusterPickable(IclusterIGC* pcluster)
{
    if ((GetWindow()->GetOverlayFlags() & ofTeleportPane) && !(c_bBaseLooks && trekClient.GetShip()->GetStation()))
    {
        return HasOtherBase(pcluster);
    }

    return HasBuildableAsteroid(pcluster,
                                GetWindow()->GetCommandAsteroid(),
                                GetWindow()->GetInvestAsteroid());
}

// A base or a probe there that we can ripcord to
static bool HasRipcordStation(IclusterIGC* pcluster, IsideIGC* pside)
{
    const bool bAllies = trekClient.MyMission()->GetMissionParams().bAllowAlliedRip;
    auto fnIsFriendly = [pside, bAllies](IsideIGC* psideOther) {
        return psideOther == pside || (bAllies && psideOther->AlliedSides(pside, psideOther));
    };

    for (StationLinkIGC* psl = pcluster->GetStations()->first(); psl != NULL; psl = psl->next())
    {
        IstationIGC* pstation = psl->data();
        if (pstation->GetStationType()->HasCapability(c_sabmRipcord) && fnIsFriendly(pstation->GetSide()))
            return true;
    }

    IshipIGC* pshipSource = trekClient.GetShip()->GetSourceShip();
    const float ripcordSpeed = pshipSource->GetBaseHullType() ? pshipSource->GetHullType()->GetRipcordSpeed() : -1.0f;
    for (ProbeLinkIGC* ppl = pcluster->GetProbes()->first(); ppl != NULL; ppl = ppl->next())
    {
        IprobeIGC* pprobe = ppl->data();
        if (fnIsFriendly(pprobe->GetSide()) && pprobe->GetCanRipcord(ripcordSpeed))
            return true;
    }
    return false;
}

RipcordMarks::RipcordMarks() :
    m_pmodel(trekClient.GetShip()->GetRipcordModel())
{
    if (!m_pmodel)
        return;

    m_clustersWithShip = GetSectorsWithRipcordShip(trekClient.GetShip()->GetSourceShip());
    m_pclusterGoal = m_pmodel->GetCluster();
    if ((m_pclusterGoal == NULL) && (m_pmodel->GetObjectType() == OT_ship))
    {
        PlayerInfo* ppi = (PlayerInfo*)(((IshipIGC*)m_pmodel)->GetPrivateData());
        if (ppi->StatusIsCurrent())
            m_pclusterGoal = trekClient.m_pCoreIGC->GetCluster(ppi->LastSeenSector());
    }
}

RipcordMark RipcordMarks::Get(IclusterIGC* pcluster) const
{
    if (!m_pmodel)
        return IsClusterPickable(pcluster) ? RipcordMark::CanShip : RipcordMark::None;
    if (pcluster == m_pclusterGoal)
        return m_pmodel->GetObjectType() == OT_ship ? RipcordMark::ToShip : RipcordMark::ToBase;
    if (HasRipcordStation(pcluster, trekClient.GetSide()))
        return RipcordMark::CanBase;
    return std::find(m_clustersWithShip.begin(), m_clustersWithShip.end(), pcluster) != m_clustersWithShip.end()
        ? RipcordMark::CanShip : RipcordMark::None;
}

bool HasCommandTarget(IclusterIGC* pCluster, Command cmd)
{
    ImodelIGC* ptarget = trekClient.GetShip()->GetCommandTarget(cmd);

    if (ptarget)
    {
        if (ptarget->GetCluster() == pCluster)
            return true;
        else if (ptarget->GetObjectType() == OT_ship)
        {
            IshipIGC*   pship = (IshipIGC*)ptarget;
            PlayerInfo* ppi = (PlayerInfo*)(pship->GetPrivateData());
            if (ppi->LastSeenSector() == pCluster->GetObjectID())
                return true;
        }
    }

    return false;
}

static void AttemptTeleportTo(IclusterIGC* pcluster)
{
    // try teleporting to that station
    IstationIGC* pstation = FindLaunchBase(pcluster);

    if (NULL == trekClient.GetShip()->GetStation())
    {
        // race condition?
    }
    else if (!trekClient.m_fm.IsConnected())
    {
        // nobody would answer, and the player would stay locked down
        trekClient.PostText(false, "You can't teleport in a lesson.");
        trekClient.PlaySoundEffect(errorSound);
    }
    else if (trekClient.GetShip()->GetStation()->GetCluster() == pcluster)
    {
        trekClient.PostText(false, "You are already in this cluster.");
        trekClient.PlaySoundEffect(errorSound);
    }
    else if (pstation == NULL)
    {
        trekClient.PostText(false, "You do not have an appropriate station in this cluster.");
        trekClient.PlaySoundEffect(errorSound);
    }
    else if (trekClient.GetShip()->GetParentShip() != NULL)
    {
        trekClient.DisembarkAndTeleport(pstation);

        GetWindow()->TurnOffOverlayFlags(ofTeleportPane);
    }
    else
    {
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmDocked, C, DOCKED)
        END_PFM_CREATE

        pfmDocked->stationID = pstation->GetObjectID();

        trekClient.StartLockDown(
            "Teleporting to " + ZString(pstation->GetName()) + "....",
            BaseClient::lockdownTeleporting);

        GetWindow()->TurnOffOverlayFlags(ofTeleportPane);
    }
}

// The sector is the one under the mouse, or null
FlightMapFacts GetFlightMapFacts(IclusterIGC* pcluster)
{
    IshipIGC* pship = trekClient.GetShip();
    FlightMapFacts facts;
    facts.bLooks = (GetWindow()->GetViewMode() == TrekWindow::vmCommand || GetWindow()->IsMapInWindow()) && GetWindow()->ShowsOtherSectors();
    facts.bAwake = pship->GetCluster() || pship->GetStation();
    facts.bRipcording = pship->fRipcordActive() && !pship->GetAutopilot();
    facts.bOwnSector = pcluster && pcluster == pship->GetCluster();
    facts.bNoWay = pcluster && pship->GetCluster() && HasNoWay(pcluster, pship);
    return facts;
}

const char* GetClusterCursor(IclusterIGC* pcluster)
{
    ConsoleData* pconsole = GetWindow()->GetConsoleImage()->GetConsoleData();
    if (pconsole->IsComposingCommand() ? pconsole->HasOrderNoWay(pcluster) : HasNoWay(pcluster, trekClient.GetShip()))
        return AWF_CURSOR_DEFAULT;

    // In F3 in flight a click only looks, so the pointer says nothing about flying there
    if (GetFlightMapFacts(NULL).bLooks && !trekClient.GetShip()->GetStation() && !pconsole->IsComposingCommand())
        return AWF_CURSOR_DEFAULT;

    if (trekClient.GetShip()->fRipcordActive()
            || (GetWindow()->GetOverlayFlags() & ofTeleportPane))
        return AWF_CURSOR_DEFAULT;
    else if (pconsole->IsComposingCommand() || trekClient.GetShip()->GetCluster() != NULL)
        return "goto";
    else
        return AWF_CURSOR_DEFAULT;
}

void MarkCluster(IclusterIGC* pcluster)
{
	SideID sidMe = trekClient.GetSideID();

	if (trekClient.GetPlayerInfo()->IsTeamLeader())
	{  //commanders cycle none -> important -> danger and forward to team
		ClusterHighlight newHighlight =
			(ClusterHighlight)((pcluster->GetHighlight(sidMe) + 1) % c_chMax);
		pcluster->SetHighlight(sidMe, newHighlight);

		trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
		BEGIN_PFM_CREATE(trekClient.m_fm, pfmhighlight, CS, HIGHLIGHT_CLUSTER)
		END_PFM_CREATE
		pfmhighlight->clusterID = pcluster->GetObjectID();
		pfmhighlight->highlight = newHighlight;

	}
	else
		pcluster->SetHighlight(sidMe, c_chNone);  //Only let players turn off highlight
}

// bBaseThere: whether there is a base to move to
static DockedMapClick GetDockedClick(bool bBaseThere)
{
    IshipIGC* pship = trekClient.GetShip();
    DockedMapFacts facts;
    facts.bBaseThere = bBaseThere;
    facts.bConnected = trekClient.m_fm.IsConnected();
    facts.bAboard = pship->GetParentShip() != NULL;
    facts.bNoLivesLeft = pship->IsGhost();
    facts.bPickingRock = GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid();
    facts.bInCommand = GetWindow()->GetViewMode() == TrekWindow::vmCommand;
    facts.bLockedDown = trekClient.IsLockedDown();
    return GetDockedMapClick(facts);
}

IstationIGC* GetClickedBase(IclusterIGC* pcluster)
{
    return !c_bBaseLooks && trekClient.GetShip()->GetStation() && GetDockedClick(HasOtherBase(pcluster)) == DockedMapClick::Move
        ? FindLaunchBase(pcluster) : NULL;
}

ZString GetClickProblem(IclusterIGC* pcluster)
{
    if (c_bBaseLooks && trekClient.GetShip()->GetStation())
        return ZString();
    const bool bWouldMove = (GetWindow()->GetOverlayFlags() & ofTeleportPane) || GetDockedClick(true) != DockedMapClick::Look;
    return trekClient.GetShip()->GetStation() && bWouldMove ? GetNoLaunchText(pcluster) : ZString();
}

// The same as with the Teleport list open
static void MoveToBaseIn(IclusterIGC* pcluster)
{
    debugf("Map: a click moves us to our base in %s\n", pcluster->GetName());

    // that list opens over the hangar too. The loadout is about the base we leave
    if (GetWindow()->GetViewMode() == TrekWindow::vmLoadout)
        GetWindow()->SetViewMode(TrekWindow::vmHangar);
    AttemptTeleportTo(pcluster);
}

// Shows a docked player the sector, behind the live hangar or else in the command view. The problem is why we don't move there, or empty
static void LookAt(IclusterIGC* pcluster, const ZString& strProblem)
{
    if (!strProblem.IsEmpty())
        trekClient.PostText(false, "%s. This only shows you %s.", (PCC)strProblem, pcluster->GetName());
    if (GetWindow()->LookFromBase(pcluster))
        return;
    trekClient.RequestViewCluster(pcluster);
    GetWindow()->SetViewMode(TrekWindow::vmCommand);
}

void ChooseCluster(IclusterIGC* pcluster, bool order)
{
    FlightMapFacts facts = GetFlightMapFacts(pcluster);
    if (order && trekClient.GetShip()->GetCluster())
        facts.bLooks = false;
    if (!facts.bAwake)
        return; // our ship was destroyed, and there is no base to look from yet
    IstationIGC* pstation = trekClient.GetShip()->GetStation();
    const BaseMapUse use = GetBaseMapUse(pstation != NULL, trekClient.IsLockedDown(), pstation && pstation->GetCluster() == pcluster);
    if (use == BaseMapUse::Ignore)
        return;
    if (use == BaseMapUse::Home || use == BaseMapUse::Look)
    {
        LookAt(pcluster, ZString());
        return;
    }

    if (GetFlightMapClick(facts) == FlightMapClick::NoWay)
    {
        TellNoWay(pcluster);
        return;
    }

    // if we are ripcording, set the target ripcord cluster
    if (trekClient.GetShip()->fRipcordActive() && !trekClient.GetShip()->GetAutopilot())
    {
        trekClient.RequestRipcord(trekClient.GetShip(), pcluster);
    }
    // if we are teleporting, try to teleport to a station in
    // the selected station.
    else if (GetWindow()->GetOverlayFlags() & ofTeleportPane)
    {
        const ZString strProblem = GetClickProblem(pcluster);
        if (strProblem.IsEmpty())
            AttemptTeleportTo(pcluster);
        else
        {
            GetWindow()->TurnOffOverlayFlags(ofTeleportPane);
            LookAt(pcluster, strProblem);
        }
    }
    else
    {
        // if we are in a station, move to our base there, or else change the view cluster
        if (trekClient.GetShip()->GetCluster() == NULL)
        {
            ZAssert(trekClient.GetShip()->GetStation() != NULL);
            const DockedMapClick click = GetDockedClick(HasOtherBase(pcluster));
            if (click == DockedMapClick::Move)
            {
                MoveToBaseIn(pcluster);
            }
            else if (click == DockedMapClick::Look)
            {
                LookAt(pcluster, GetClickProblem(pcluster));
            }
        }
        else if (GetFlightMapClick(facts) == FlightMapClick::Home)
        {
            trekClient.LookAtSector(NULL);
        }
        else if (GetFlightMapClick(facts) == FlightMapClick::Look)
        {
            // the ship flies on, and whatever flies it goes on doing that
            debugf("Map: looking at %s\n", pcluster->GetName());
            trekClient.LookAtSector(pcluster);
        }
        else if (pcluster == trekClient.GetShip()->GetCluster())
        {
            // do nothing - users find anything else confusing.
        }
        else if (true)//!TrekWindow::CommandCamera(GetWindow()->GetCameraMode()))
        {
            // give the player a command to goto that sector
            DataBuoyIGC db;

            db.position = Vector(0, 0, 0);
            db.clusterID = pcluster->GetObjectID();
            db.type = c_buoyCluster;
            db.buoyID = trekClient.m_pCoreIGC->GenerateProvisionalBuoyID();  //The server stamps the real one

            IbuoyIGC*   b = (IbuoyIGC*)(trekClient.m_pCoreIGC->CreateObject(trekClient.m_now, OT_buoy, &db, sizeof(db)));
            assert (b);
            b->AddConsumer();

            trekClient.SendChat(trekClient.GetShip(),
                CHAT_INDIVIDUAL, trekClient.GetShipID(),
                NA, NULL,
                c_cidGoto, OT_buoy, b->GetObjectID(), b);

            b->ReleaseConsumer();
            b->Release();
        }
    }
}

void PickCluster(IclusterIGC* pcluster)
{
    TrekWindow* pWindow = GetWindow ();
    pWindow->GetConsoleImage()->GetConsoleData()->PickCluster(pcluster, 1);
    pWindow->GetInput ()->SetFocus (false);
}

// The sector that the older map marks. In F3 in flight it can be another one than our own, or there is none: then our ship was destroyed.
static IclusterIGC* GetMarkedCluster()
{
    if (GetWindow()->IsLooking())
        return trekClient.GetLookCluster();
    return !(trekClient.GetShip()->GetCluster() || trekClient.GetShip()->GetStation())
        ? GetWindow()->GetSceneCluster() : trekClient.GetChatCluster();
}

//////////////////////////////////////////////////////////////////////////////
//
// SectorMapView
//
//////////////////////////////////////////////////////////////////////////////

void SectorMapView::Fit(const std::vector<Point>& sectors, float fDesiredAspectRatio, float fMaxStretch)
{
    if (sectors.empty())
        return;

    m_pointClusterMin = m_pointClusterMax = sectors[0];
    for (const Point& point : sectors)
    {
        m_pointClusterMin = Point(std::min(m_pointClusterMin.X(), point.X()), std::min(m_pointClusterMin.Y(), point.Y()));
        m_pointClusterMax = Point(std::max(m_pointClusterMax.X(), point.X()), std::max(m_pointClusterMax.Y(), point.Y()));
    }

    const Point pointRange = m_pointClusterMax - m_pointClusterMin;
    const float c_bfr = 0.1f * std::max(0.0001f, std::max(pointRange.X(), pointRange.Y()));
    m_pointClusterMin = m_pointClusterMin - Point(c_bfr, c_bfr);
    m_pointClusterMax = m_pointClusterMax + Point(c_bfr, c_bfr);

    // figure out the minimum and maximum screen coordinates
    float xMin = m_pointClusterMin.X();
    float xMax = m_pointClusterMax.X();
    float yMin = m_pointClusterMin.Y();
    float yMax = m_pointClusterMax.Y();

    // scale it so that a map with height 2 will fit exactly
    const float fMapmakerHeight = 2.2f; // 10% fudge factor
    const float fMaxHeight = fMapmakerHeight;
    const float fMaxWidth = fMaxHeight * fDesiredAspectRatio;

    // if the map is bigger than we want to display, clip the view to the max size
    m_bCanDrag = xMax - xMin > fMaxWidth || yMax - yMin > fMaxHeight;
    if (m_bCanDrag)
    {
        xMax = xMin + std::min(xMax - xMin, fMaxWidth);
        yMax = yMin + std::min(yMax - yMin, fMaxHeight);
    }

    //Preserve the aspect ratio, except for the stretch
    const float fAspectRatio = (xMax - xMin) / (yMax - yMin);

    if (fAspectRatio < fDesiredAspectRatio)
    {
        // grow the X size to correct the aspect ratio
        const float fXGrowth = (std::max(1.0f, fDesiredAspectRatio / fAspectRatio / fMaxStretch) - 1) * (xMax - xMin);
        xMax += fXGrowth / 2;
        xMin -= fXGrowth / 2;
    }
    else if (fAspectRatio > fDesiredAspectRatio)
    {
        // grow the Y size to correct the aspect ratio
        const float fYGrowth = (std::max(1.0f, fAspectRatio / fDesiredAspectRatio / fMaxStretch) - 1) * (yMax - yMin);
        yMax += fYGrowth / 2;
        yMin -= fYGrowth / 2;
    }

    // translate by the current drag offset
    m_pointMin = Point(xMin, yMin) + m_pointDrag;
    m_pointMax = Point(xMax, yMax) + m_pointDrag;
}

Point SectorMapView::GetFraction(const Point& point) const
{
    const Point pointSize = GetSize();
    return Point((point.X() - m_pointMin.X()) / pointSize.X(), (point.Y() - m_pointMin.Y()) / pointSize.Y());
}

void SectorMapView::Drag(const Point& pointDelta)
{
    // make sure we don't drag the map off of the screen
    const Point pointHidden = m_pointClusterMax - m_pointClusterMin - GetSize();
    m_pointDrag = Point(
        std::max(std::min(pointHidden.X(), m_pointDrag.X() + pointDelta.X()), 0.0f),
        std::max(std::min(pointHidden.Y(), m_pointDrag.Y() + pointDelta.Y()), 0.0f)
    );
}

//////////////////////////////////////////////////////////////////////////////
//
// SectorInfoPane
//
//////////////////////////////////////////////////////////////////////////////
class SectorInfoPane : public Image
{
private:

    TRef<Image>             m_pimageBkgnd;
    TRef<Image>             m_pimageSmallBkgnd;
    TRef<Image>             m_pimageLargeBkgnd;
    TRef<Image>             m_pimageExpand;

    TRef<IclusterIGC>       m_pClusterSel;
    TRef<IclusterIGC>       m_pClusterMouseOver;
	TRef<Surface>			m_pprobeIcon;

public:

    SectorInfoPane()
    {
        m_pimageSmallBkgnd = GetModeler()->LoadImage("consectorinfobmp", true);
        m_pimageLargeBkgnd = GetModeler()->LoadImage("conesectorinfobmp", true);
        m_pimageExpand = GetModeler()->LoadImage("consectorexpandbmp", true);

		// The minimap has an open and closed view. The selected background image controls which view is shown.
		m_pimageBkgnd = m_pimageLargeBkgnd;

		m_pprobeIcon = (Surface *)trekClient.LoadRadarIcon("probe");
    }

    void CalcBounds()
    {
        m_bounds = m_pimageBkgnd->GetBounds();
    }

    void ClearCluster(void)
    {
        m_pClusterSel = NULL;
        m_pClusterMouseOver = NULL;
    }

    void SelectCluster(IclusterIGC* pClusterSel)
    {
        m_pClusterSel = pClusterSel;
        Changed();
    }

    void SelectMouseOverCluster(IclusterIGC* pClusterMouseOver)
    {
        m_pClusterMouseOver = pClusterMouseOver;
        Changed();
    }

    MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured)
    {
        Surface* psurfaceBackground = m_pimageBkgnd->GetSurface();
        Surface* psurfaceExpand = m_pimageExpand->GetSurface();
        WinPoint pntButton = psurfaceBackground->GetSize() - psurfaceExpand->GetSize();
        pntButton = pntButton - WinPoint(16, 4);
        if (point.X() > pntButton.X() && point.Y() > pntButton.Y()
            && point.X() < psurfaceBackground->GetSize().X()
            && point.Y() < psurfaceBackground->GetSize().Y())
        {
            return MouseResultHit();
        }

        return m_pimageBkgnd->HitTest(pprovider, point, bCaptured);
    }

    WinPoint GetButtonOffset()
    {
        Surface* psurfaceBackground = m_pimageBkgnd->GetSurface();
        Surface* psurfaceExpand = m_pimageExpand->GetSurface();
        WinPoint pntButton = psurfaceBackground->GetSize() - psurfaceExpand->GetSize();
        return pntButton - WinPoint(16, 4);
    }

    MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown)
    {
        if (button == 0 && !bDown)
        {
            WinPoint pntButton = GetButtonOffset();

            if (point.X() > pntButton.X() && point.Y() > pntButton.Y())
            {
                if (m_pimageBkgnd == m_pimageSmallBkgnd)
                {
                    m_pimageBkgnd = m_pimageLargeBkgnd;
                }
                else
                {
                    m_pimageBkgnd = m_pimageSmallBkgnd;
                }

                Changed();
            }
        }

        return MouseResult();
    }

    /*
    void DrawStationIconsOfClass(Context* pcontext, IclusterIGC* pcluster,
        Point& ptNext, StationClassID classID)
    {
        const StationListIGC* stationList = pcluster->GetStations();

        for (StationLinkIGC* stationLink = (stationList ? stationList->first() : NULL);
            stationLink; stationLink=stationLink->next())
        {
            IstationIGC* pstation = stationLink->data();

            // if this station is in the correct class of station
            if (pstation->GetBaseStationType()->GetClassID() == classID)
            {
                // draw this station icon
                Surface* psurfaceIcon = (Surface*)(pstation->GetIcon());

                if (ptNext.X() < GetButtonOffset().X())
                {
                    pcontext->DrawImage3D(psurfaceIcon, GetTeamColor(pstation->GetSide()), false, ptNext);
                    ptNext += Point(psurfaceIcon->GetSize().X(), 0);
                }
            }
        }
    }

    void DrawStationIcons(Context* pcontext, IclusterIGC* pcluster,
        const Point& ptStations)
    {
        Point ptNext = ptStations;

        // draw the station icons in order of importance
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scStarbase);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scGarrison);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scShipyard);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scRipcord);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scResearch);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scOrdinance);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scElectronics);
        DrawStationIconsOfClass(pcontext, pcluster, ptNext, c_scMining);
    }
    */

    void DrawAsteroidIcons(Context* pcontext, IEngineFont* pfont, IclusterIGC* pcluster,
        const Point& ptAsteroids)
    {
        Point ptNext = ptAsteroids;

        for (const SpecialAsteroids& asteroids : GetSpecialAsteroids(pcluster))
        {
            pcontext->DrawImage3D(asteroids.psurfaceIcon, Color::White(), false, ptNext);
            pcontext->DrawString(
                pfont,
                Color::White(),
                ptNext + Point(asteroids.psurfaceIcon->GetSize().X() + 4, 0),
                ZString(asteroids.count)
            );

            ptNext = ptNext - Point(0, asteroids.psurfaceIcon->GetSize().Y());
        }

		//Xynth #129 7/2010 Number of probes in sector
		int probeCount = GetProbesInCluster(pcluster);
		//Imago 8/10
		pcontext->DrawImage3D(m_pprobeIcon, GetTeamColor(trekClient.GetSide()), false, ptNext);
		pcontext->DrawString(
                pfont,
                Color::White(),
                ptNext + Point(m_pprobeIcon->GetSize().X() + 4, 0),
                ZString(probeCount)
				);


    }


	//Xynth #104 7/2010  Returns true if at least one He3 is eyed
	bool HeliumAsteroidVisibileInCluster(IclusterIGC* pcluster)
	{
		bool HeSpotted = false;
		IsideIGC*   psideMine = trekClient.GetShip()->GetSide();
        for (AsteroidLinkIGC* asteriodLink = pcluster->GetAsteroids()->first();
            asteriodLink != NULL; asteriodLink = asteriodLink->next())
        {
            AsteroidAbilityBitMask aabm = asteriodLink->data()->GetCapabilities();

            // if we can mine helium at this asteroid
            if ((aabm & c_aabmMineHe3) != 0)
            {
                if (asteriodLink->data()->GetAsteroidCurrentEye(psideMine))
					HeSpotted = true;
            }
        }
		return HeSpotted;
	}  //End #104 function

    void Render(Context* pcontext)
    {
		pcontext->SetBlendMode(BlendModeSourceAlpha); //Imago 7/15/09

        // draw the background
        Surface* psurfaceBackground = m_pimageBkgnd->GetSurface();
        pcontext->DrawImage(psurfaceBackground);

        // set font

        TRef<IEngineFont> pfont = TrekResources::SmallFont();

        // draw the resize button
        Surface* psurfaceExpand = m_pimageExpand->GetSurface();
        pcontext->DrawImage(psurfaceExpand, false,
            Point::Cast(psurfaceBackground->GetSize() - psurfaceExpand->GetSize() - WinPoint(16, 4)));

        if (m_pClusterSel)
        {
            const int xBorder = 4;
            float yTop = m_pimageBkgnd->GetBounds().GetRect().YSize();
            Point ptSectorName(xBorder + 20, yTop - 13);
            Point ptStations(xBorder, yTop - 26);

            // draw sectorname
            pcontext->DrawString(
                pfont,
                Color::White(),
                ptSectorName,
                ZString(m_pClusterSel->GetName()) + " Sector"
            );

            // draw station icons c_cSidesMax
            {
                Point ptNext = ptStations;

                for (const ClusterIcon& icon : GetClusterIcons(m_pClusterSel, false)) //ALLYTD? VISIBILITY
                {
                    if (ptNext.X() < GetButtonOffset().X())
                    {
                        // The old drawings with sharp edges, in the size of the old picture
                        const RadarSymbolInfo mark = GetFleetSymbolFor(icon.picture);
                        if (mark.symbol != RadarSymbol::None)
                        {
                            const float width = float(icon.picture->GetSize().X()), height = float(icon.picture->GetSize().Y());
                            DrawShape(pcontext, RadarSymbolShape::Make(mark, std::fmin(width, height), MakeShapeColor(GetTeamColor(icon.side)),
                                ShapeColor{ 0.0f, 0.0f, 0.0f, 0.6f }), ptNext + Point(width / 2, height / 2));
                        }
                        else
                            pcontext->DrawImage3D(icon.picture, GetTeamColor(icon.side), false, ptNext);
                        ptNext += Point(icon.picture->GetSize().X(), 0);

                        if (icon.count > 1)
                        {
                            TRef<IEngineFont> pfont = TrekResources::SmallFont();
                            ZString strCount = icon.count;
                            WinPoint pt = pfont->GetTextExtent(strCount);
                            pcontext->DrawString(pfont, Color::White(),
                                ptNext + Point(0, (icon.picture->GetSize().Y() - pt.Y())/2),
                                strCount);
                            ptNext += Point(pt.X() + 2, 0);
                        }
                    }
                }
            }
            //DrawStationIcons(pcontext, m_pClusterSel, ptStations);

            if (m_pimageBkgnd == m_pimageLargeBkgnd)
            {
                const int xSecondColumn = m_pimageSmallBkgnd->GetBounds().GetRect().XSize() + xBorder - 15;
                Point ptHelium(xSecondColumn, yTop - 45);
                Point ptAsteroids(xSecondColumn, yTop - 60);

				//Xynth #104 7/2010
				//Function not reliable for this purpose
				Color color;
				//if (HeliumAsteroidVisibileInCluster(m_pClusterSel))
					color = Color::White();
				//else
				//	color = Color::Gray();

                // draw the helium count
                pcontext->DrawString(
                    pfont,
                    color, //Xynth #104 7/2010 Color::White(),
                    ptHelium,
                    "He3: " + ZString(int(GetHeliumInCluster(m_pClusterSel)))
                );

                // draw asteroids
                DrawAsteroidIcons(pcontext, pfont, m_pClusterSel, ptAsteroids);
            }

            if (m_pClusterMouseOver)
            {
                assert(m_pClusterMouseOver == m_pClusterSel);

                // draw the cluster warning
                ClusterWarning cw = GetClusterWarning(m_pClusterMouseOver);

                if (cw > c_cwNoThreat)
                {
                    pcontext->DrawString(
                        pfont,
                        Color::White(),
                        Point(0,0),
                        GetClusterWarningText(cw)
                    );
                }
            }
        }
    }
};

TRef<IObject> SectorInfoPaneFactory::Apply(ObjectStack& stack)
{
    TRef<SectorInfoPane> psectorinfo = new SectorInfoPane();
    return (Value*)psectorinfo;
}

//////////////////////////////////////////////////////////////////////////////
//
// SectorMapPane
//
//////////////////////////////////////////////////////////////////////////////


class SectorMapPane : public Image, public IEventSink, public TrekClientEventSink
{
private:
    TRef<Image>             m_pimageSectorEmpty;
    TRef<Image>             m_pimageOwnerHighlight;
    TRef<Image>             m_pimageSecondaryOwnerHighlight;
    TRef<Image>             m_pimageBkgnd;
    TRef<Image>             m_pimageSectorHighlight;
    TRef<Image>             m_pimageSectorTargetHighlight;
    TRef<Image>             m_pimageSectorSel;
    TRef<Image>             m_pimageSectorPickable;
    TRef<Image>             m_pimageSectorPickTarget;
    TRef<Image>             m_pimageSectorPickableStation;
    TRef<Image>             m_pimageSectorPickStationTarget;
    TRef<Image>             m_pimageSectorQueued;
    TRef<Image>             m_pimageCapitalWarning;
    TRef<Image>             m_pimageSectorEnemy;
    TRef<Image>             m_pimageSectorMiner;
    TRef<Image>             m_pimageSectorWarning;
    TRef<Image>             m_pimageBomberWarning;
    TRef<Image>             m_pimageSectorCombat;
    TRef<IclusterIGC>       m_pClusterSel;
    TRef<IEventSink>        m_peventSinkTimer;
    TRef<SectorInfoPane>    m_pSectorInfoPane;
    SectorMapView           m_view;

    bool                    m_bVisible;
    int                     m_nMaskModeActive;
    bool                    m_bDragging;
    bool                    m_bHovering;
    Point                   m_pointLastDrag;
    WinRect                 m_rectMap;

    bool                    m_bFlashFrame;
    ReadyShapes             m_marks;

public:

    enum { c_nXBorder = 4, c_nYBorder = 4 };

    SectorMapPane(SectorInfoPane* pSectorInfoPane, Number* pvalueMode, int nMaskModeActive) :
        Image(pvalueMode),
        m_nMaskModeActive(nMaskModeActive),
        m_pSectorInfoPane(pSectorInfoPane),
        m_bVisible(false),
        m_bDragging(false),
        m_bHovering(false),
        m_bFlashFrame(true)
    {
        pvalueMode->Update();

        Modeler* pmodeler = GetModeler();
		// BUILD_DX9
        //m_pimageBkgnd = pmodeler->LoadImage("sectormapbkgndbmp", true);  //imago 7/15/09

        m_pimageBkgnd = pmodeler->LoadImage("sectormapbkgndbmp", false);
		// BUILD_DX9
        m_pimageSectorHighlight = pmodeler->LoadImage("sectorhighlightbmp", true);
        m_pimageSectorTargetHighlight = pmodeler->LoadImage("sectortargetbmp", true);
        m_pimageSectorSel = pmodeler->LoadImage("sectorselbmp", true);

        m_peventSinkTimer = IEventSink::CreateDelegate(this);
        //GetWindow()->GetTimer()->AddSink(m_peventSinkTimer, 1.0f);

        m_rectMap = WinRect::Cast(m_pimageBkgnd->GetBounds().GetRect());

        m_pimageSectorEmpty = pmodeler->LoadImage("sectoremptybmp", true);
        m_pimageOwnerHighlight = pmodeler->LoadImage("sectorownerbmp", true);
        m_pimageSecondaryOwnerHighlight = pmodeler->LoadImage("sectorinvaderbmp", true);

        m_pimageSectorPickable = pmodeler->LoadImage("sectorripcordbmp", true);
        m_pimageSectorPickTarget = pmodeler->LoadImage("sectorripcordtargetbmp", true);
        m_pimageSectorPickableStation = pmodeler->LoadImage("sectorripcordstationbmp", true);
        m_pimageSectorPickStationTarget = pmodeler->LoadImage("sectorripcordstationtargetbmp", true);
        m_pimageSectorQueued = pmodeler->LoadImage("sectorqueuedbmp", true);
        m_pimageCapitalWarning = pmodeler->LoadImage("sectorcapitalbmp", true);
        m_pimageSectorCombat = pmodeler->LoadImage("sectorcombatbmp", true);
        m_pimageSectorWarning = pmodeler->LoadImage("sectorwarningbmp", true);
        m_pimageBomberWarning = pmodeler->LoadImage("sectorbomberbmp", true);
        m_pimageSectorMiner = pmodeler->LoadImage("sectorminerbmp", true);
        m_pimageSectorEnemy = pmodeler->LoadImage("sectorenemybmp", true);
    }

    ~SectorMapPane()
    {
        SetVisible(false);
    }

    void CalcBounds()
    {
        m_bounds = m_pimageBkgnd->GetBounds();
    }

    MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured)
    {
        return m_pimageBkgnd->HitTest(pprovider, point, bCaptured);
    }

    // <NKM>
    // Don't belive this is called? - comment out and just declare it - see if
    // we get unresolved symbol.
  //  void OnSessionLost(char * szReason, Time lastUpdate, Time now);
//    {
//        SetVisible(false);
//        //Clear the selected cluster without sending the advise
//        m_pClusterSel = NULL;
//        m_pSectorInfoPane->ClearCluster();
//    }

    void OnDelPlayer(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo, QuitSideReason reason, const char* szMessageParam)
    {
        if (pPlayerInfo == trekClient.GetPlayerInfo())
        {
            SetVisible(false);

            //Clear the selected cluster without sending the advise
            m_pClusterSel = NULL;
            m_pSectorInfoPane->ClearCluster();
        }
    }

    void SelectCluster(IclusterIGC* pClusterSel)
    {
        if (pClusterSel == NULL)
        {
            IstationIGC*    pstation = trekClient.GetShip()->GetStation();
            if (pstation)
                pClusterSel = pstation->GetCluster();
        }

        if (pClusterSel != m_pClusterSel)
        {
            m_pClusterSel = pClusterSel;
            ZAssert(m_pSectorInfoPane);
            m_pSectorInfoPane->SelectCluster(pClusterSel);
            Changed();
        }
    }

    void SetVisible(bool bVisible)
    {
        if (m_bVisible != bVisible)
        {
            m_bVisible = bVisible;

            if (bVisible)
            {
                GetWindow()->GetTimer()->AddSink(m_peventSinkTimer, 0.2f);

                SelectCluster(GetMarkedCluster());
                m_pSectorInfoPane->SelectMouseOverCluster(NULL);
            }
            else
            {
                m_pClusterSel = NULL;
                ZAssert(m_pSectorInfoPane);
                m_pSectorInfoPane->SelectCluster(NULL);
                m_pSectorInfoPane->SelectMouseOverCluster(NULL);
                GetWindow()->GetTimer()->RemoveSink(m_peventSinkTimer);
            }
        }
    }

    bool OnEvent(IEventSource* pevent)
    {
        Changed();
        const int cDivisor = 2;
        static int nTick = 0;
        ++nTick;
        if (nTick == cDivisor)
        {
            m_bFlashFrame = !m_bFlashFrame;
            nTick = 0;
        }
        return true;
    }

    void CalculateScreenMinAndMax()
    {
        std::vector<Point> sectors;
        const ClusterListIGC* clusters = trekClient.m_pCoreIGC->GetClusters();
        for (ClusterLinkIGC* cLink = clusters->first(); cLink != NULL; cLink = cLink->next())
        {
            if (IsClusterKnown(cLink->data()))
                sectors.push_back(Point(cLink->data()->GetScreenX(), cLink->data()->GetScreenY()));
        }

        m_view.Fit(sectors, float(m_rectMap.XSize() - 2*c_nXBorder)/(m_rectMap.YSize() - 2*c_nYBorder));
    }

    void Render(Context* pcontext)
    {
        pcontext->SetShadeMode(ShadeModeFlat);

        Rect rectClip = m_bounds.GetRect();
        rectClip.Expand(-1);
        pcontext->Clip(rectClip);
        CalculateScreenMinAndMax();

        // draw the background
        pcontext->DrawImage(m_pimageBkgnd->GetSurface());

        // draw all the connecting lines for warps
        {
            const WarpListIGC* warps =  trekClient.m_pCoreIGC->GetWarps();
            TVector<VertexL>    vertices(warps->n(), 0);
            TVector<WORD>       indices(warps->n(), 0);

            for (WarpLinkIGC* warpLink = warps->first(); warpLink != NULL; warpLink = warpLink->next())
            {
                IwarpIGC* pWarp = warpLink->data();
                IwarpIGC* pwarpDestination = pWarp->GetDestination();
				if (trekClient.MyMission()->GetMissionParams().bAllowAlliedViz && pwarpDestination == NULL) {  //ally VISIBILITY 7/11/09 imago
					continue;
				} else {
					assert (pwarpDestination != NULL);
				}

                if (pWarp->GetObjectID() > pwarpDestination->GetObjectID())
                {
                    Color colorWarp = 0.5f * Color::White();
                    WinPoint point1 = GetClusterPoint(pWarp->GetCluster());
                    WinPoint point2 = GetClusterPoint(pwarpDestination->GetCluster());

                    indices.PushEnd(vertices.GetCount());
                    vertices.PushEnd(VertexL(Vector(point1.x, point1.y, 0), colorWarp));
                    indices.PushEnd(vertices.GetCount());
                    vertices.PushEnd(VertexL(Vector(point2.x, point2.y, 0), colorWarp));
                }
            }

            if (vertices.GetCount() != 0)
            {
                pcontext->SetLineWidth(1.0f);
                pcontext->DrawLines(vertices, indices);
            }
        }

        const RipcordMarks marksRipcord;

        // draw the data for each sector
        const ClusterListIGC* clusters = trekClient.m_pCoreIGC->GetClusters();
        for (ClusterLinkIGC* cLink = clusters->first(); cLink != NULL; cLink = cLink->next())
        {
            IclusterIGC* pCluster = cLink->data();
            if (IsClusterKnown(pCluster))
            {
                Point    xy = Point::Cast(GetClusterPoint(pCluster));

                // Draw the sector outline. A marked sector flashes instead: cyan if it is
                // marked important, red if it is marked dangerous.
				ClusterHighlight highlight = pCluster->GetHighlight(trekClient.GetSideID());

				if (c_bSharpSectorIcons) {
					const auto paint = [&](int id, const Color& color) {
						if (id)
							DrawShape(pcontext, m_marks.Get({ (float)id, color.R(), color.G(), color.B(), color.A() },
								[&]() { return GetSectorShape(id, 1.0f, MakeShapeColor(color)); }), xy);
					};
					const bool lit = highlight != c_chNone && !m_bFlashFrame;
					const Color white = Color::White();
					paint(1, lit ? GetHighlightColor(highlight) : white);
					paint(GetSectorWarningId(int(GetWarningMark(GetClusterWarning(pCluster))), m_bFlashFrame), white);
					if (GetMarkedCluster() == pCluster)
						paint(GetWindow()->IsLooking() ? 3 : 2, white);
					else if (GetWindow()->IsLooking() && trekClient.GetShip()->GetCluster() == pCluster)
						paint(2, white);
					else if (m_pClusterSel == pCluster)
						paint(3, white);
					if (HasCommandTarget(pCluster, c_cmdAccepted))
						paint(4, white);
					else if (HasCommandTarget(pCluster, c_cmdQueued))
						paint(5, white);
					paint(GetSectorRipId(int(marksRipcord.Get(pCluster)), m_bFlashFrame), white);
					SideID first, second;
					GetClusterOwners(pCluster, first, second);
					if (first != NA)
						paint(15, GetTeamColor(trekClient.GetCore()->GetSide(first)));
					if (second != NA)
						paint(16, GetTeamColor(trekClient.GetCore()->GetSide(second)));
					if (HasQuestionMark(pCluster))
						paint(17, white);
					if (lit)
						paint(16, GetHighlightColor(highlight));
				} else {
				if ((highlight != c_chNone) && !m_bFlashFrame)
					pcontext->DrawImage3D(m_pimageSectorEmpty->GetSurface(), GetHighlightColor(highlight), true, xy);
				else
					pcontext->DrawImage3D(m_pimageSectorEmpty->GetSurface(), Color::White(), true, xy);

                // color it by the owner(s), if any
                SideID sideOwner;
                SideID sideSecondaryOwner;
                GetClusterOwners(pCluster, sideOwner, sideSecondaryOwner);

                // draw the conflict state
                ClusterWarning warn = GetClusterWarning(pCluster);

                Image* pimageWarning = NULL;
                switch (GetWarningMark(warn))
                {
                case WarningMark::Station:  pimageWarning = m_pimageSectorWarning; break;
                case WarningMark::Capital:  pimageWarning = m_pimageCapitalWarning; break;
                case WarningMark::Bomber:   pimageWarning = m_pimageBomberWarning; break;
                case WarningMark::Miner:    pimageWarning = m_pimageSectorMiner; break;
                case WarningMark::Combat:   pimageWarning = m_pimageSectorCombat; break;
                default:                    break;
                }
                if (pimageWarning && m_bFlashFrame)
                    pcontext->DrawImage3D(pimageWarning->GetSurface(), Color::White(), true, xy);
                /*
                else if (warn >= c_cwEnemyMinerInCluster)
                {
                    pcontext->DrawImage3D(m_pimageSectorMiner->GetSurface(), Color::White(), true, xy);
                }
                else if (warn > c_cwNoThreat)
                {
                    pcontext->DrawImage3D(m_pimageSectorEnemy->GetSurface(), Color::White(), true, xy);
                }
                */

                // highlight it if it is ours
                if (GetMarkedCluster() == pCluster)
                    pcontext->DrawImage3D(m_pimageSectorHighlight->GetSurface(), Color::White(), true, xy);
                else if (GetWindow()->IsLooking() && trekClient.GetShip()->GetCluster() == pCluster)
                    pcontext->DrawImage3D(m_pimageSectorHighlight->GetSurface(), Color(0.0f, 0.7f, 0.7f), true, xy); // our ship is there
                else if (m_pClusterSel == pCluster)
                    pcontext->DrawImage3D(m_pimageSectorSel->GetSurface(), Color::White(), true, xy);

                // highlight it if it contains our current or queued command target
                bool bHasCurrentCommand = HasCommandTarget(pCluster, c_cmdAccepted);
                bool bHasQueuedCommand = HasCommandTarget(pCluster, c_cmdQueued);

                if (bHasCurrentCommand)
                    pcontext->DrawImage3D(m_pimageSectorTargetHighlight->GetSurface(), Color::White(), true, xy);
                else if (bHasQueuedCommand)
                    pcontext->DrawImage3D(m_pimageSectorQueued->GetSurface(), Color::White(), true, xy);

                // overlay the ripcord info if we are ripcording. The goal flashes
                Image* pimageRipcord = NULL;
                switch (marksRipcord.Get(pCluster))
                {
                case RipcordMark::ToShip:   pimageRipcord = m_bFlashFrame ? m_pimageSectorPickTarget : m_pimageSectorPickable; break;
                case RipcordMark::ToBase:   pimageRipcord = m_bFlashFrame ? m_pimageSectorPickStationTarget : m_pimageSectorPickableStation; break;
                case RipcordMark::CanShip:  pimageRipcord = m_pimageSectorPickable; break;
                case RipcordMark::CanBase:  pimageRipcord = m_pimageSectorPickableStation; break;
                default:                    break;
                }
                if (pimageRipcord)
                    pcontext->DrawImage3D(pimageRipcord->GetSurface(), Color::White(), true, xy);

                if (sideOwner != NA)
                {
                    pcontext->DrawImage3D(
                        m_pimageOwnerHighlight->GetSurface(),
                        GetTeamColor(trekClient.GetCore()->GetSide(sideOwner)),
                        true,
                        xy
                    );
                }

                if (sideSecondaryOwner != NA)
                {
                    pcontext->DrawImage3D(
                        m_pimageSecondaryOwnerHighlight->GetSurface(),
                        GetTeamColor(trekClient.GetCore()->GetSide(sideSecondaryOwner)),
                        true,
                        xy
                    );
                }

                // nobody of our team was there yet
                if (HasQuestionMark(pCluster))
                {
                    TRef<IEngineFont> pfont = TrekResources::SmallFont();
                    const WinPoint size = pfont->GetTextExtent("?");
                    pcontext->DrawString(pfont, Color::White(), Point(float(int(xy.X()) - size.X() / 2), float(int(xy.Y()) - size.Y() / 2)), "?");
                }

				if ((highlight != c_chNone) && !m_bFlashFrame)  //Xynth #208 8/2010
				{  //Color center of circle for highlight effect
					pcontext->DrawImage3D(
                        m_pimageSecondaryOwnerHighlight->GetSurface(),
                        GetHighlightColor(highlight),
                        true,
                        xy
                    );
				}

				}

                // draw the dots for the ships
                {
                    int vnSidePopCount[c_cSidesMax];
                    int nSidesPresent = 0;

                    // count the population and sides in the sector
                    {
                        for (SideLinkIGC*   psl = trekClient.m_pCoreIGC->GetSides()->first();
                             (psl != NULL);
                             psl = psl->next())
                        {
                            SideID sideID = psl->data()->GetObjectID();

                            vnSidePopCount[sideID] = GetClusterPopulation(pCluster, psl->data());

                            if (vnSidePopCount[sideID] != 0)
                                ++nSidesPresent;
                        }
                    }


                    // draw the rows of dots
                    if (nSidesPresent > 0)
                    {
                        const int nDotHeight = 2;
                        const int nDotWidth = 2;
                        const int nShipWidth = 1;
                        const int nDotPitch = 1;
                        const int nRowPitch = 1;
                        const int nMaxPop = 7;

                        int nY = xy.Y() - (nSidesPresent * (nDotHeight + nDotPitch) - nRowPitch)/2;

                        for (SideLinkIGC*   psl = trekClient.m_pCoreIGC->GetSides()->first();
                             (psl != NULL);
                             psl = psl->next())
                        {
                            int nPopulation = std::min(nMaxPop, vnSidePopCount[psl->data()->GetObjectID()]);
                            int nX = xy.X() + 6;

                            if (nPopulation > 0)
                            {
                                while (nPopulation > 0)
                                {
                                    int nDotPopulation = std::min(nPopulation, nDotWidth/nShipWidth);

                                    pcontext->FillRect(
                                        WinRect(
                                            nX,
                                            nY,
                                            nX + nDotPopulation * nShipWidth,
                                            nY + nDotHeight
                                        ),
                                        GetTeamColor(psl->data())
                                    );

                                    nX += nDotWidth + nDotPitch;
                                    nPopulation -= nDotPopulation;
                                }
                                nY += nDotHeight + nRowPitch;
                            }
                        }
                    }
                }

                /*
                // draw the bars for the ships
                {
                    int nX = xy.X() + 6;
                    int nMaxPlayers = 32;
                    const int nMaxBarHeight = 8;
                    const int nBarWidth = (trekClient.m_pCoreIGC->GetSides()->n() > 2) ? 1 : 2;

                    for (SideLinkIGC*   psl = trekClient.m_pCoreIGC->GetSides()->first();
                         (psl != NULL);
                         psl = psl->next())
                    {
                        IsideIGC*   pside = psl->data();
                        SideID      sideID = pside->GetObjectID();
                        int nPopulation = GetClusterPopulation(pCluster, pside);
                        if (nPopulation > 0)
                        {
                            // draw bars for ships
                            int nBarHeight = std::min(std::min(nPopulation, nMaxBarHeight), std::max(1,
                                (int)((nMaxBarHeight - 1) * log((float)nPopulation)/log((float)nMaxPlayers))+ 1));

                            pcontext->FillRect(
                                WinRect(
                                    nX,
                                    xy.Y() - nMaxBarHeight/2,
                                    nX + nBarWidth,
                                    xy.Y() - nMaxBarHeight/2 + nBarHeight
                                ),
                                GetTeamColor(pside)
                            );

                            nX += nBarWidth + 1;
                        }
                    }
                }
                */
            }
        }
    }


private:

    WinPoint GetClusterPoint(IclusterIGC* pcluster)
    {
        const Point pointFraction = m_view.GetFraction(Point(pcluster->GetScreenX(), pcluster->GetScreenY()));
        WinPoint pt = WinPoint(
            (int)(m_rectMap.XMin() + pointFraction.X()*(m_rectMap.XSize() - 2*c_nXBorder) + c_nXBorder),
            (int)(m_rectMap.YMin() + pointFraction.Y()*(m_rectMap.YSize() - 2*c_nYBorder) + c_nYBorder)
            );

        return pt;
    }

    IclusterIGC* GetClusterAtPoint(const Point& point)
    {
        const ClusterListIGC* clusters = trekClient.m_pCoreIGC->GetClusters();
        IclusterIGC*  pClusterFound = NULL;
        int nMinDistance = 15;

        for (ClusterLinkIGC* cLink = clusters->first(); cLink != NULL; cLink = cLink->next())
        {
            IclusterIGC* pCluster = cLink->data();

            // if we know about this cluster...
            if (IsClusterKnown(pCluster))
            {
                WinPoint    xy = GetClusterPoint(pCluster);

                Point pointSector((float)xy.X(), (float)xy.Y());
                Point offset = point - pointSector;

                int nDistance = sqrt(offset.LengthSquared());
                if (nDistance < nMinDistance)
                {
                    pClusterFound = pCluster;
                    nMinDistance = nDistance;
                }
            }
        }

        return pClusterFound;
    }

    void ChildChanged(Value* pvalue, Value* pvalueNew)
    {
        ZAssert(NULL == pvalueNew);
        ZAssert(GetChild(0) == pvalue);
        pvalue->Update();
        if (trekClient.GetShip()->GetCluster() || trekClient.GetShip()->GetStation())
            SetVisible((((int)Number::Cast(pvalue)->GetValue()) & m_nMaskModeActive) != 0);
    }

    void MouseMove(IInputProvider* pprovider, const Point& point, bool bCaptured, bool bInside)
    {
        if (bCaptured)
        {
            ZAssert(m_bDragging && m_view.CanDrag());

            float fScale = m_view.GetSize().X()/m_rectMap.XSize();

            m_view.Drag(Point(fScale * (m_pointLastDrag.X() - point.X()), fScale * (m_pointLastDrag.Y() - point.Y())));

            m_pointLastDrag = point;
            GetWindow()->SetCursor(AWF_CURSOR_DRAG);
            Changed();
        }
        else
        {
            IclusterIGC*  pClusterFound = GetClusterAtPoint(point);

            m_pSectorInfoPane->SelectMouseOverCluster(pClusterFound);

            if (pClusterFound)
            {
                m_bHovering = true;

                if (m_pClusterSel != pClusterFound)
                    trekClient.PlaySoundEffect(mouseoverSound);

                SelectCluster(pClusterFound);
                GetWindow()->SetCursor(GetClusterCursor(pClusterFound));

                /*
                AssetMask am = pClusterFound->GetClusterSite()->GetClusterAssetMask();
                ClusterWarning cw = GetClusterWarning(am,
                    trekClient.MyMission()->GetMissionParams().bInvulnerableStations);
                trekClient.PostText(false, GetClusterWarningText(cw));
                */
            }
            else
            {
                m_bHovering = false;
                SelectCluster(GetMarkedCluster());

                if (m_view.CanDrag())
                {
                    GetWindow()->SetCursor(AWF_CURSOR_DRAG);
                }
                else
                {
                    GetWindow()->SetCursor(AWF_CURSOR_DEFAULT);
                }
            }
        }

        Changed();
    }

    virtual void MouseLeave(IInputProvider* pprovider)
    {
        m_bHovering = false;
        SelectCluster(GetMarkedCluster());
        m_pSectorInfoPane->SelectMouseOverCluster(NULL);

        if (!m_bDragging)
            GetWindow()->SetCursor(AWF_CURSOR_DEFAULT);

        Changed();
    }

    MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown)
    {
        IclusterIGC*  pClusterFound = GetClusterAtPoint(point);

        if (bDown)
        {
			if (((GetKeyState(VK_CONTROL) & 0x8000) !=0) && (1 == button))  //Xynth #208 8/2010  Ctrl-Right click to highlight
			{
				if (pClusterFound)
				{
					MarkCluster(pClusterFound);
				}
			}
            else if (0 == button)
            {
				// mmf 11/08 Don't allow pilots in a turret to do any of this (as in the below, namely changing viewed cluster).
				//           This addresses (until a better fix) the bug of eyeing enemy ships when in base, in a turret, and
				//           bomber pilot swtiches viewed sector
				//          added && (trekClient.GetShip()->GetParentShip() == NULL)
				//TheRock 4-1-2010 reverted, fixed on the server side.
                if (pClusterFound)
                {
                    trekClient.PlaySoundEffect(mouseclickSound);
                    SelectCluster(pClusterFound);

                    ChooseCluster(pClusterFound);
                }
                else if (m_view.CanDrag())
                {
                    // start a drag
                    m_bDragging = true;
                    m_pointLastDrag = point;
                    GetWindow()->SetCursor(AWF_CURSOR_DRAG);
                    Changed();
                    return MouseResultCapture();
                }
            }
            else if (1 == button && pClusterFound && GetFlightMapFacts(pClusterFound).bAwake)
            {
                // let the console handle this
                trekClient.PlaySoundEffect(mouseclickSound);
                PickCluster(pClusterFound);
            }
        }
        else
        {
            if (m_bDragging && 0 == button)
            {
                m_bDragging = false;

                if (pClusterFound)
                {
                    GetWindow()->SetCursor(GetClusterCursor(pClusterFound));
                }
                else if (!bInside)
                {
                    GetWindow()->SetCursor(AWF_CURSOR_DEFAULT);
                }
                else
                {
                    GetWindow()->SetCursor(AWF_CURSOR_DRAG);
                }

                Changed();
                return MouseResultRelease();
            }
        }

        Changed();
        return MouseResult();
    }

    void OnClusterChanged(IclusterIGC* pcluster)
    {
        if (!m_bHovering)
        {
            SelectCluster(pcluster);
        }
    }
};

TRef<IObject> SectorMapPaneFactory::Apply(ObjectStack& stack)
{
    TRef<SectorInfoPane> pinfoPane; CastTo(pinfoPane, (Pane*)(IObject*)stack.Pop());
    TRef<Number> pnumberMode; CastTo(pnumberMode, (IObject*)stack.Pop());
    TRef<Number> pnumberMaskModeActive; CastTo(pnumberMaskModeActive, (IObject*)stack.Pop());
    TRef<Image> psectormap = new SectorMapPane(pinfoPane, pnumberMode, (int)pnumberMaskModeActive->GetValue());

    return (Value*)psectormap;
}
