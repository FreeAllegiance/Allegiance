/*-------------------------------------------------------------------------
 * podcalls.cpp
 *
 * Implementation of the server's part of a pod's call for help, see podcalls.h
 *-----------------------------------------------------------------------*/

#include "pch.h"
#include "podcalls.h"
#include <podcallrules.h>

void CallForPodHelp(CFSPlayer* pfsPlayer)
{
  CFSMission*  pfsMission = pfsPlayer->GetMission();
  IshipIGC*    pship      = pfsPlayer->GetIGCShip();
  IsideIGC*    pside      = pfsPlayer->GetSide();
  if (!pfsMission || !pship || !pside || !pship->GetBaseHullType())
    return;
  IclusterIGC* pcluster   = pship->GetCluster();

  PodCaller caller;
  caller.inMatch     = pfsMission->GetStage() == STAGE_STARTED && pside->GetObjectID() >= 0;
  caller.inPod       = pship->GetBaseHullType()->HasCapability(c_habmLifepod);
  caller.inSpace     = pcluster && !pship->GetStation();
  caller.alone       = !pship->GetParentShip() && !pship->IsGhost();
  caller.secondsLeft = pship->GetEndurance() * pfsMission->GetIGCMission()->GetFloatConstant(c_fcidLifepodEndurance);
  caller.sinceLast   = pfsPlayer->HasCalledFromPod() ? g.timeNow - pfsPlayer->GetPodCallTime() : -1.0f;
  if (!MayCallPodHelp(caller))
    return; // too soon, or somebody picked them up while the call was on its way
  pfsPlayer->SetPodCallTime(g.timeNow);

  std::vector<CFSPlayer*> hearers;
  for (ShipLinkIGC* psl = pcluster->GetShips()->first(); psl; psl = psl->next())
  {
    IshipIGC* pshipOther = psl->data();
    IsideIGC* psideOther = pshipOther->GetSide();
    const IhullTypeIGC* pht = pshipOther->GetBaseHullType();
    if (!psideOther || !pht)
      continue;

    PodHearer hearer;
    hearer.human      = ISPLAYER(pshipOther);
    hearer.sameShip   = pshipOther == pship;
    hearer.friendly   = pside == psideOther || IsideIGC::AlliedSides(pside, psideOther);
    hearer.sameSector = pshipOther->GetCluster() == pcluster;
    hearer.seesPod    = pshipOther->CanSee(pship);
    hearer.seenByPod  = pship->CanSee(pshipOther);
    hearer.canRescue  = pht->HasCapability(c_habmRescue) && !pht->HasCapability(c_habmLifepod);
    hearer.alone      = !pshipOther->GetParentShip() && !pshipOther->GetStation() && !pshipOther->IsGhost();
    if (HearsPodCall(hearer))
      hearers.push_back(GETFSSHIP(pshipOther)->GetPlayer());
  }
  debugf("Pod: %s calls for help, %d can come\n", pship->GetName(), int(hearers.size()));
  if (hearers.empty())
    return;

  BEGIN_PFM_CREATE(g.fm, pfmPodHelp, S, POD_HELP)
  END_PFM_CREATE
  pfmPodHelp->serial      = pfsMission->NextPodCall();
  pfmPodHelp->shipID      = pship->GetObjectID();
  pfmPodHelp->secondsLeft = caller.secondsLeft;
  for (size_t i = 0; i < hearers.size(); i++)
    g.fm.SendMessages(hearers[i]->GetConnection(), FM_GUARANTEED, i + 1 == hearers.size() ? FM_FLUSH : FM_DONT_FLUSH);
}
