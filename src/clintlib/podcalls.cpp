/*-------------------------------------------------------------------------
 * podcalls.cpp
 *
 * Calls for help from pods, the game's side: ours goes to the server, and the ones we hear are kept until they are over. The rules are in
 * ..\Inc\podcallrules.h, the server's part is FedSrv\podcalls.cpp.
 *-----------------------------------------------------------------------*/

#include "pch.h"

bool BaseClient::CallPodHelp()
{
    if (!m_fm.IsConnected() || !IsInGame())
        return false;
    SetMessageType(c_mtGuaranteed);
    BEGIN_PFM_CREATE(m_fm, pfmPodHelp, C, POD_HELP)
    END_PFM_CREATE
    return true;
}

void BaseClient::OnPodHelpMsg(FEDMESSAGE* pfm, Time now)
{
    CASTPFM(pfmPodHelp, S, POD_HELP, pfm);
    if (!IsInGame() || pfmPodHelp->shipID == GetShipID() || !m_pCoreIGC->GetShip(pfmPodHelp->shipID))
        return;

    // Nothing comes from somebody who is muted, as in the chat
    PlayerInfo* psender = FindPlayer(pfmPodHelp->shipID);
    if (!psender || psender->GetMute())
        return;

    if (!m_podCalls.Count())
        m_timePodCalls = now;
    m_podCalls.Add(pfmPodHelp->serial, pfmPodHelp->shipID, pfmPodHelp->secondsLeft, now - m_timePodCalls);
}

void BaseClient::ForgetPodCalls(ShipID shipID)
{
    if (shipID == GetShipID())
        m_podCalls.Clear();
    else
        m_podCalls.Forget(shipID);
}

bool BaseClient::GetPodCall(unsigned int& serial, ShipID& shipID, float& secondsLeft)
{
    unsigned int serialFirst = 0;
    int          caller = NA;
    float        secondsFirst = 0.0f;
    while (m_podCalls.Count() && m_podCalls.First(Time::Now() - m_timePodCalls, serialFirst, caller, secondsFirst))
    {
        // Somebody who was picked up or destroyed keeps the pod's hull here until we see them in another ship, but they are in no sector.
        // Ships in a sector that we only look at have one too, but not that of our ship
        IshipIGC*   pship = m_pCoreIGC->GetShip(ShipID(caller));
        PlayerInfo* psender = FindPlayer(ShipID(caller));
        if (pship && pship->GetCluster() && m_ship && pship->GetCluster() == m_ship->GetCluster() &&
            pship->GetBaseHullType() && pship->GetBaseHullType()->HasCapability(c_habmLifepod) && psender && !psender->GetMute())
        {
            serial = serialFirst;
            shipID = ShipID(caller);
            secondsLeft = secondsFirst;
            return true;
        }
        m_podCalls.End(serialFirst);
    }
    return false;
}
