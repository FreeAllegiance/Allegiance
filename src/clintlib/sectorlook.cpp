/*-------------------------------------------------------------------------
 * sectorlook.cpp
 *
 * The game's side of looking at other sectors: the sector that is alive beside our own one, the marks of ships that slipped out of our
 * team's sight, where our team has radar, asking for a probe and "look here". The rules are in ..\Inc\sectorlook.h, and the server's side
 * is FedSrv\sectorlooks.cpp.
 *
 * The ships of a sector that we only look at come from S_LOOK_SHIPS and from nothing else. It has every ship there that our team sees, so
 * one that isn't in it leaves. The sector that we are in works as it always did.
 *-----------------------------------------------------------------------*/

#include "pch.h"
#include <localteam.h>

void BaseClient::LookAtSector(IclusterIGC* pcluster)
{
    if (!m_fm.IsConnected())
        return; // training has no server to ask

    if (pcluster == m_lookWanted)
    {
        if (pcluster)
            ShowLookInBase();
        return;
    }
    if (m_lookWanted != m_lookCluster && m_lookWanted != m_viewCluster)
        TakeShipsAway(m_lookWanted); // they stayed for an answer that doesn't matter now
    m_lookWanted = pcluster;
    m_lookRequest++;

    SetMessageType(c_mtGuaranteed);
    BEGIN_PFM_CREATE(m_fm, pfmLook, C, LOOK_SECTOR)
    END_PFM_CREATE
    pfmLook->sectorID = pcluster ? pcluster->GetObjectID() : NA;
    pfmLook->request  = m_lookRequest;

    // The sector before stays until the answer comes, so the screen is never empty in between
    if (!pcluster)
        EndLook();
}

// The look at that sector is over. If we are there ourselves, its ships stay.
void BaseClient::TakeShipsAway(IclusterIGC* pcluster)
{
    std::vector<IshipIGC*> ships;
    for (ShipLinkIGC* psl = pcluster ? pcluster->GetShips()->first() : NULL; psl; psl = psl->next())
    {
        ShipStaysFacts facts = GetShipStaysFacts(psl->data());
        facts.bWhereWeLook = false;
        if (!ShipStays(facts) && psl->data()->GetParentShip() == NULL) // gunners go with their ship
            ships.push_back(psl->data());
    }
    for (IshipIGC* pship : ships)
        SetShipClusterKeepRipcord(pship, NULL);
}

void BaseClient::ShowLookInBase()
{
    // If it is the view cluster already, setting it again would move the camera
    if (m_lookCluster && m_lookCluster != m_viewCluster && m_ship->GetStation() && !ShowsOurLoss())
        SetViewCluster(m_lookCluster);
}

void BaseClient::EndLook()
{
    if (!m_lookCluster)
        return;
    const bool bView = m_lookCluster == m_viewCluster; // in a base
    SetLookCluster(NULL);
    if (bView)
        SetViewCluster(NULL); // the server tells us nothing about it any more
    m_pClientEventSource->OnLookChanged(NULL);
}

void BaseClient::SetLookCluster(IclusterIGC* pcluster)
{
    if (pcluster == m_lookCluster)
        return;

    TakeShipsAway(m_lookCluster);
    m_lookCluster = pcluster;
    m_lookNumber = 0;
    m_lookShips.clear();
}

void BaseClient::ForgetSectorLooks()
{
    EndLook();
    m_lookWanted = NULL;
    m_lookRequest++; // an answer that is still on its way is about the match before
    m_shipMarks.clear();
    m_teamRadar.clear();
    m_lookHereMarks.clear();
    m_podCalls.Clear();
    m_launchDoors.clear();
}

void BaseClient::OnLookSectorMsg(FEDMESSAGE* pfm)
{
    CASTPFM(pfmLook, S, LOOK_SECTOR, pfm);
    if (!IsInGame() || pfmLook->request != m_lookRequest)
        return; // we asked for something else since

    IclusterIGC* pcluster = pfmLook->sectorID == NA ? NULL : m_pCoreIGC->GetCluster(pfmLook->sectorID);
    if (!pcluster && m_lookWanted != m_lookCluster)
        TakeShipsAway(m_lookWanted);
    m_lookWanted = pcluster;
    if (!pcluster)
    {
        EndLook();
        return;
    }
    SetLookCluster(pcluster);
    m_lookNumber = 0;
    ShowLookInBase();
    m_pClientEventSource->OnLookChanged(pcluster);
}

void BaseClient::OnLookShipsMsg(FEDMESSAGE* pfm)
{
    CASTPFM(pfmShips, S, LOOK_SHIPS, pfm);
    if (!IsInGame() || pfmShips->request != m_lookRequest || !m_lookCluster || m_lookCluster->GetObjectID() != pfmShips->sectorID)
        return;
    if (!IsOnlyLookedAt(m_lookCluster))
        return; // we are in it by now, and the server doesn't know yet
    if (m_lookNumber != 0 && int(pfmShips->number - m_lookNumber) <= 0)
        return; // an older one that came late
    const bool bFirst = m_lookNumber == 0;
    m_lookNumber = pfmShips->number;

    std::set<ShipID> shipsBefore;
    shipsBefore.swap(m_lookShips);
    const LookShip* pls = (const LookShip*)(FM_VAR_REF(pfmShips, rgShips));
    const int cShips = pls ? pfmShips->cbrgShips / sizeof(LookShip) : 0; // whole ones only
    for (int i = 0; i < cShips; i++)
    {
        ServerSingleShipUpdate update = pls[i];
        IshipIGC*     pship = m_pCoreIGC->GetShip(update.shipID);
        IhullTypeIGC* pht = m_pCoreIGC->GetHullType(pls[i].hullID);
        if (!pship || !pht || !MayLookHereAt(update.position.LengthSquared()))
            continue;
        // Our own ship and the one we are aboard come from elsewhere. A ship in our sector stays there until the server says that it left
        if (pship == m_ship || pship == m_ship->GetParentShip() || pship->GetParentShip() ||
            (m_ship->GetCluster() && pship->GetCluster() == m_ship->GetCluster()))
            continue;

        if (pship->GetBaseHullType() != pht)
        {
            PartLinkIGC* ppl;
            while ((ppl = pship->GetParts()->first()) != NULL)
                ppl->data()->Terminate();
            pship->SetBaseHullType(pht);
        }

        m_lookShips.insert(update.shipID);

        // As for S_SINGLE_SHIP_UPDATE: the sector's time first, so that the update counts whatever the ship's own time was
        const Time time = m_lookCluster->GetLastUpdate();
        pship->SetLastUpdate(time);
        update.time = ClientTimeFromServerTime(update.time);
        pship->ProcessShipUpdate(update);
        if (pship->GetCluster() != m_lookCluster)
        {
            if (pship->GetThingSite())
                pship->GetThingSite()->SetTrailColor(LocalTeamColor(pship->GetSide()));
            SetShipClusterKeepRipcord(pship, m_lookCluster);
            pship->SetLastUpdate(time);
        }
    }

    // Whatever isn't in it is out of our team's sight
    std::vector<IshipIGC*> hidden;
    for (ShipLinkIGC* psl = m_lookCluster->GetShips()->first(); psl; psl = psl->next())
    {
        if (psl->data()->GetParentShip() == NULL && !IsShownByLook(psl->data(), m_lookCluster))
            hidden.push_back(psl->data());
    }
    for (IshipIGC* pship : hidden)
        SetShipClusterKeepRipcord(pship, NULL);

    if (bFirst || m_lookShips != shipsBefore)
    {
        // For the log: what the server sent, whatever the screen shows
        std::string strShips;
        for (ShipID shipID : m_lookShips)
            strShips += std::string(" ") + m_pCoreIGC->GetShip(shipID)->GetName();
        debugf("Look: %d ships in %s:%s\n", (int)m_lookShips.size(), m_lookCluster->GetName(), strShips.substr(0, 400).c_str());
    }

    if (bFirst)
        OnLookShown();
}

void BaseClient::OnShipMarkMsg(FEDMESSAGE* pfm)
{
    CASTPFM(pfmMark, S, SHIP_MARK, pfm);
    if (!m_pMissionInfo)
        return;

    SectorID sectorID = pfmMark->sectorID;
    if (sectorID == NA)
    {
        const auto it = m_shipMarks.find(pfmMark->markID);
        if (it == m_shipMarks.end())
            return;
        sectorID = it->second.sectorID;
        m_shipMarks.erase(it);
    }
    else
    {
        ShipMark& mark = m_shipMarks[pfmMark->markID];
        mark.shipID   = pfmMark->shipID;
        mark.sideID   = pfmMark->sideID;
        mark.hullID   = pfmMark->hullID;
        mark.sectorID = sectorID;
        mark.position = pfmMark->position;
        mark.time     = ClientTimeFromServerTime(pfmMark->timeSeen);
    }
    if (IclusterIGC* pcluster = m_pCoreIGC->GetCluster(sectorID))
    {
        debugf("Look: mark %d %s in %s\n", pfmMark->markID, pfmMark->sectorID == NA ? "went" : "came", pcluster->GetName());
        m_pClientEventSource->OnMarksChanged(pcluster);
    }
}

void BaseClient::OnTeamRadarMsg(FEDMESSAGE* pfm)
{
    CASTPFM(pfmRadar, S, TEAM_RADAR, pfm);
    if (!m_pMissionInfo)
        return;
    m_teamRadar[pfmRadar->sectorID] = std::make_pair(pfmRadar->bRadar, pfmRadar->bVisited);
    if (IclusterIGC* pcluster = m_pCoreIGC->GetCluster(pfmRadar->sectorID))
    {
        debugf("Look: our radar in %s is %s\n", pcluster->GetName(), pfmRadar->bRadar ? "on" : "off");
        m_pClientEventSource->OnRadarChanged(pcluster);
    }
}

void BaseClient::OnLookHereMsg(FEDMESSAGE* pfm, Time now)
{
    CASTPFM(pfmLookHere, S, LOOK_HERE, pfm);
    if (!IsInGame() || !m_pCoreIGC->GetCluster(pfmLookHere->sectorID) || !MayLookHereAt(pfmLookHere->position.LengthSquared()) ||
        !(pfmLookHere->secondsLeft > 0.0f && pfmLookHere->secondsLeft <= c_secondsLookHere))
        return;

    // Nothing comes from somebody who is muted, as in the chat
    PlayerInfo* psender = FindPlayer(pfmLookHere->shipID);
    if (psender && psender->GetMute())
        return;

    LookHereMark mark;
    mark.shipID     = pfmLookHere->shipID;
    mark.sectorID   = pfmLookHere->sectorID;
    mark.position   = pfmLookHere->position;
    mark.bCommander = pfmLookHere->bCommander;
    mark.timeEnd    = now + pfmLookHere->secondsLeft;

    // One for each player, and none that's over
    std::vector<LookHereMark> marks;
    for (const LookHereMark& old : m_lookHereMarks)
    {
        if (old.shipID != mark.shipID && old.timeEnd - now > 0.0f)
            marks.push_back(old);
    }
    marks.push_back(mark);
    m_lookHereMarks.swap(marks);
    m_pClientEventSource->OnLookHere(mark);
}

bool BaseClient::HasRadar(IclusterIGC* pcluster) const
{
    const auto it = pcluster ? m_teamRadar.find(pcluster->GetObjectID()) : m_teamRadar.end();
    return it != m_teamRadar.end() && it->second.first;
}

bool BaseClient::WasVisited(IclusterIGC* pcluster) const
{
    const auto it = pcluster ? m_teamRadar.find(pcluster->GetObjectID()) : m_teamRadar.end();
    return it != m_teamRadar.end() && it->second.second;
}

float BaseClient::GetMarkAge(const ShipMark& mark, Time now)
{
    const float seconds = now - mark.time;
    return seconds > 0.0f ? seconds : 0.0f; // the two clocks can differ a little
}

void BaseClient::GetShownMarks(IclusterIGC* pcluster, Time now, std::vector<ShipMark>& marks) const
{
    marks.clear();
    if (!pcluster)
        return;
    const bool bRadar = HasRadar(pcluster);
    for (const auto& mark : m_shipMarks)
    {
        if (mark.second.sectorID == pcluster->GetObjectID() && ShowsShipMark(bRadar, GetMarkAge(mark.second, now)))
            marks.push_back(mark.second);
    }
}

void BaseClient::GetLookHereMarks(IclusterIGC* pcluster, Time now, std::vector<LookHereMark>& marks) const
{
    marks.clear();
    for (const LookHereMark& mark : m_lookHereMarks)
    {
        if (pcluster && mark.sectorID == pcluster->GetObjectID() && mark.timeEnd - now > 0.0f)
            marks.push_back(mark);
    }
}

bool BaseClient::AskForProbe(IclusterIGC* pcluster)
{
    if (!pcluster || !m_fm.IsConnected() || !m_limitAskProbe.Allow(Time::Now().clock()))
        return false;
    SetMessageType(c_mtGuaranteed);
    BEGIN_PFM_CREATE(m_fm, pfmAskProbe, C, ASK_PROBE)
    END_PFM_CREATE
    pfmAskProbe->sectorID = pcluster->GetObjectID();
    return true;
}

bool BaseClient::LookHere(IclusterIGC* pcluster, const Vector& position)
{
    if (!pcluster || !m_fm.IsConnected() || !MayLookHereAt(position.LengthSquared()) || !m_limitLookHere.Allow(Time::Now().clock()))
        return false;
    SetMessageType(c_mtGuaranteed);
    BEGIN_PFM_CREATE(m_fm, pfmLookHere, C, LOOK_HERE)
    END_PFM_CREATE
    pfmLookHere->sectorID = pcluster->GetObjectID();
    pfmLookHere->position = position;
    return true;
}
