#include "pch.h"
#include "sectorpick.h"
#include "livebase.h"
#include "sectormap.h"

#include <sectorpick.h>

// bOpens is for the button that opens F3, which is no slip in a fight
static SectorPick GetPick(bool bOpens = false)
{
    TrekWindow* pwindow = GetWindow();
    IshipIGC* pship = trekClient.GetShip();
    if (!pwindow || !pship || !trekClient.MyMission() || !trekClient.IsInGame() || !trekClient.GetSide())
        return SectorPick::Nothing;

    // at a base of an ally we only rearm, and fly on
    IstationIGC* pstation = pship->GetStation();
    const TrekWindow::ViewMode view = pwindow->GetViewMode();
    SectorPickFacts facts;
    facts.bSetting = pwindow->ShowsOtherSectors();
    facts.bLocked = trekClient.IsLockedDown() || pwindow->IsLostInCommand();
    facts.bInBase = pstation && pstation->GetSide() == trekClient.GetSide();
    facts.bInSpace = pship->GetCluster() != NULL;
    facts.bLiveBase = pwindow->IsShowingLiveBase();
    facts.bHangar = view == TrekWindow::vmHangar;
    facts.bCommand = view == TrekWindow::vmCommand || pwindow->IsMapInWindow()   // that window is the same view, only small
        || (bOpens && view == TrekWindow::vmCombat);
    return GetSectorPick(facts);
}

bool CanPickSector()
{
    return GetPick() != SectorPick::Nothing;
}

void PickSector(IclusterIGC* pcluster)
{
    const SectorPick pick = pcluster ? GetPick() : SectorPick::Nothing;
    if (pick == SectorPick::Nothing)
        return;
    debugf("Sector pick: looking at %s\n", pcluster->GetName());
    switch (pick) {
    case SectorPick::InLiveBase:
        LiveBaseReader::AskToLook(pcluster, NULL);
        break;
    case SectorPick::OpenCommand:
        // the live hangar can be about to open, and then it shows the sector itself
        if (GetWindow()->LookFromBase(pcluster))
            break;
        trekClient.RequestViewCluster(pcluster);
        GetWindow()->SetViewMode(TrekWindow::vmCommand);
        break;
    case SectorPick::InCommand:
        trekClient.RequestViewCluster(pcluster);
        break;
    case SectorPick::InFlight:
        trekClient.LookAtSector(pcluster == trekClient.GetShip()->GetCluster() ? NULL : pcluster);
        break;
    default:
        break;
    }
}

void PickSector(int idSector)
{
    if (trekClient.m_pCoreIGC && idSector != -1)
        PickSector(trekClient.m_pCoreIGC->GetCluster(idSector));
}

bool CanOpenSector()
{
    return GetPick(true) != SectorPick::Nothing;
}

void OpenSector(int idSector)
{
    IclusterIGC* pcluster = trekClient.m_pCoreIGC && idSector != -1 ? trekClient.m_pCoreIGC->GetCluster(idSector) : NULL;
    if (!pcluster || !CanOpenSector())
        return;
    // as the F3 key does
    GetWindow()->TurnOffOverlayFlags(c_omBanishablePanes);
    if (GetWindow()->GetViewMode() == TrekWindow::vmCombat && !GetWindow()->IsMapInWindow()) {
        GetWindow()->SetViewMode(TrekWindow::vmCommand);
        GetWindow()->PositionCommandView(NULL, 2.0f);
    }
    else if (GetWindow()->IsShowingLiveBase())
        GetWindow()->SetMapAtLook(true);
    PickSector(pcluster);
}

void StepSector(bool bNext)
{
    if (!CanPickSector())
        return;

    // It can take a moment until the server shows one, and the next press goes on from there
    static int  s_idAsked = -1;
    static Time s_timeAsked;
    const float c_secondsAsked = 1.5f;

    std::vector<int> ids;
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL; plink = plink->next())
        if (IsClusterOnMaps(plink->data()) && !(GetWindow()->IsMapInWindow() && plink->data() == trekClient.GetCluster()))    // ours would close it
            ids.push_back(plink->data()->GetObjectID());

    IshipIGC* pship = trekClient.GetShip();
    IclusterIGC* pclusterNow = trekClient.GetLookWanted() ? trekClient.GetLookWanted() : GetWindow()->GetSceneCluster();
    if (!pclusterNow)
        pclusterNow = pship->GetStation() ? pship->GetStation()->GetCluster() : pship->GetCluster();
    const int idNow = s_idAsked != -1 && Time::Now() - s_timeAsked < c_secondsAsked ? s_idAsked : pclusterNow ? pclusterNow->GetObjectID() : -1;
    const int idNext = GetNextSector(ids, idNow, bNext);
    if (idNext == -1)
        return;
    s_idAsked = idNext;
    s_timeAsked = Time::Now();
    trekClient.PlaySoundEffect(mouseclickSound);
    PickSector(idNext);
}

// As ConsoleDataImpl::ResolvePick finds things in space
static IwarpIGC* FindWormhole(IclusterIGC* pcluster, const Point& pointPick)
{
    const Point point = pointPick - GetWindow()->GetViewport()->GetViewRect()->GetValue().Center();
    IwarpIGC* pwarpFound = NULL;
    float nearest = FLT_MAX;
    for (WarpLinkIGC* plink = pcluster->GetWarps()->first(); plink != NULL; plink = plink->next()) {
        ThingSite* psite = plink->data()->GetVisibleF() ? plink->data()->GetThingSite() : NULL;
        if (!psite)
            continue;
        const float dx = fabsf(psite->GetScreenPosition().X() - point.X());
        const float dy = fabsf(psite->GetScreenPosition().Y() - point.Y());
        if (dx <= psite->GetScreenRadius() && dy <= psite->GetScreenRadius() && dx * dx + dy * dy < nearest) {
            pwarpFound = plink->data();
            nearest = dx * dx + dy * dy;
        }
    }
    return pwarpFound;
}

void ClickWormhole(IclusterIGC* pcluster, const Point& pointPick)
{
    static DoubleClick s_click;
    IwarpIGC* pwarp = pcluster && CanPickSector() ? FindWormhole(pcluster, pointPick) : NULL;
    if (!s_click.Click(pwarp ? (int)pwarp->GetObjectID() : -1, ::GetTickCount(), ::GetDoubleClickTime()))
        return;
    if (IwarpIGC* pwarpExit = pwarp->GetDestination()) {
        trekClient.PlaySoundEffect(mouseclickSound);
        PickSector(pwarpExit->GetCluster());
    }
}

NamedSectors::NamedSectors()
{
    if (!trekClient.m_pCoreIGC)
        return;
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL; plink = plink->next())
        m_sectors.push_back({ plink->data()->GetObjectID(), plink->data()->GetName() });
}

int NamedSectors::Find(const ZString& strText) const
{
    return FindNamedSector((PCC)strText, m_sectors);
}
