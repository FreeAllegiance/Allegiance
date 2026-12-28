#include "pch.h"
#include "teamplan.h"
#include "serverrules.h"

// In a waiting room, players pick a team of the match after it, or the team of a friend, or any. A commander can accept each
// player who picks their team, and can refuse anyone. What somebody picked is kept in CFSMission::m_picks until the match starts.
// Commanders come from UpdateCommanders (fsmission.cpp), which calls UpdatePicks after every change.
//
// tools/team-choice-test.ps1 checks the "Team pick: " lines in the log.


CFSMission::TeamPick* CFSMission::FindPick(ShipID shipID)
{
  for (TeamPick& pick : m_picks)
  {
    if (shipID != NA && pick.shipID == shipID)
      return &pick;
  }
  return NULL;
}

// Not valid any more once anyone else's is made.
CFSMission::TeamPick& CFSMission::GetPick(CFSPlayer* pfsPlayer)
{
  if (TeamPick* ppick = FindPick(pfsPlayer->GetShipID()))
    return *ppick;

  TeamPick pick;
  strncpy(pick.szName, pfsPlayer->GetName(), sizeof(pick.szName) - 1);
  pick.szName[sizeof(pick.szName) - 1] = '\0';
  pick.shipID = pfsPlayer->GetShipID();
  m_picks.push_back(pick);
  return m_picks.back();
}

SideID CFSMission::GetPickedSide(ShipID shipID)
{
  const TeamPick* ppick = FindPick(shipID);
  return ppick ? ppick->sideID : NA;
}

// Who commands a team of the match so far, NULL if nobody does.
CFSPlayer* CFSMission::GetPickCommander(SideID sideID)
{
  if (CFSPlayer* pfsVolunteer = FindPlayer(m_rgshipidCommanders[sideID]))
    return pfsVolunteer;
  CFSPlayer* pfsLeader = sideID == 0 ? GetLeader(0) : NULL;
  return pfsLeader && GetCommandSide(pfsLeader) == 0 ? pfsLeader : NULL;
}

bool CFSMission::IsRefused(CFSPlayer* pfsPlayer, SideID sideID)
{
  const TeamPick* ppick = FindPick(pfsPlayer->GetShipID());
  return ppick && sideID != NA && (ppick->refused & SideMask(sideID));
}

// serverrules.h
bool PickHasToBeAccepted(bool bAutoAccept, bool bAcceptedOnThatTeam, bool bOtherCommander)
{
  if (bAutoAccept)
    return false;
  if (bAcceptedOnThatTeam)
    return false;
  return bOtherCommander;
}

PickRefusal GetPickRefusal(SideID sideID, SideID sideCommands, bool bLocked, bool bOpen, bool bRefused, int cPickedByOthers,
                           int nMaxPlayersPerTeam)
{
  if (sideCommands != NA)
    return sideCommands == sideID ? c_prCommandsIt : c_prCommandsAnother;
  if (bLocked)
    return c_prLocked;
  if (sideID != NA)
  {
    if (!bOpen)
      return c_prClosed;
    if (bRefused)
      return c_prRefused;
    if (cPickedByOthers >= nMaxPlayersPerTeam)
      return c_prFull;
  }
  return c_prNone;
}

bool PickAcceptChanges(bool bWasRefused, bool bPicked, bool bAccepted)
{
  return bWasRefused || (bPicked && !bAccepted);
}

bool HasOtherTeamLeft(SideID sideID, const bool rgbOpen[c_cSidesMax], unsigned char refused)
{
  bool bAnyLeft = false;
  for (SideID sideOther = 0; sideOther < c_cSidesMax; sideOther++)
    bAnyLeft |= sideOther != sideID && rgbOpen[sideOther] && !(refused & SideMask(sideOther));
  return bAnyLeft;
}

PickRejection GetPickRejection(bool bOtherTeamLeft, bool bOwner)
{
  if (!bOtherTeamLeft && bOwner)
    return c_prjRefused;
  return bOtherTeamLeft ? c_prjRejected : c_prjRejectedAndLeaves;
}


// Would this player have to wait for the commander if they picked this team now?
bool CFSMission::HasToBeAccepted(CFSPlayer* pfsPlayer, SideID sideID)
{
  if (sideID == NA)
    return false;
  const TeamPick* ppick = FindPick(pfsPlayer->GetShipID());
  CFSPlayer* pfsCommander = GetPickCommander(sideID);
  return PickHasToBeAccepted(m_rgfPickAutoAccept[sideID], ppick && ppick->sideID == sideID && ppick->bAccepted,
                             pfsCommander && pfsCommander != pfsPlayer);
}

// Can this player pick this team, or NA for any? Tells them if not.
bool CFSMission::CheckPick(CFSPlayer* pfsPlayer, SideID sideID)
{
  const ShipID shipID = pfsPlayer->GetShipID();
  if (pfsPlayer->GetSide()->GetObjectID() < 0)
    return false; // still joining

  const SideID sideCommands = GetVolunteerSide(shipID);
  int cPicked = 0;
  for (const TeamPick& pick : m_picks)
    cPicked += pick.shipID != NA && pick.shipID != shipID && pick.sideID == sideID ? 1 : 0;
  const bool bOpen = sideID != NA && IsCommandSideOpen(sideID);
  const bool bRefused = bOpen && IsRefused(pfsPlayer, sideID);   // as before, only for an open team

  const char* szWhy = NULL;
  ZString strMessage;
  switch (GetPickRefusal(sideID, sideCommands, GetLockSides(), bOpen, bRefused, cPicked, m_setup.misparms.nMaxPlayersPerTeam))
  {
  case c_prNone:
    return true;
  case c_prCommandsIt:
    return false;
  case c_prCommandsAnother:
    szWhy = "commands a team";
    strMessage = ZString("You command ") + m_setup.rgszName[sideCommands] + ". Choose \"I won't command\" first.";
    break;
  case c_prLocked:
    szWhy = "the teams are locked";
    strMessage = "The owner locked the teams.";
    break;
  case c_prClosed:
    szWhy = "closed";
    strMessage = "That team isn't open.";
    break;
  case c_prRefused:
    szWhy = "refused";
    strMessage = ZString("The commander of ") + m_setup.rgszName[sideID] + " refused you. Pick another team.";
    break;
  case c_prFull:
    szWhy = "full";
    strMessage = ZString(m_setup.rgszName[sideID]) + " is full.";
    break;
  }

  debugf("Team pick: %s can't have side %d, %s, mission=%x\n", pfsPlayer->GetName(), sideID, szWhy, GetCookie());
  GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, strMessage);
  return false;
}


/*-------------------------------------------------------------------------
 * SetPick
 *-------------------------------------------------------------------------
 * Purpose:
 *    Change what a player picked, and the same for everyone who follows them. Tells them and everyone's game. shipidFriend is
 *    who they follow from now on, who has the same team.
 */
void CFSMission::SetPick(CFSPlayer* pfsPlayer, SideID sideID, ShipID shipidFriend, bool bAccepted)
{
  const ShipID shipID = pfsPlayer->GetShipID();
  {
    TeamPick& pick = GetPick(pfsPlayer);
    if (sideID == NA)
      bAccepted = true;
    if (pick.sideID == sideID && pick.shipidFriend == shipidFriend && pick.bAccepted == bAccepted)
      return;
    pick.sideID = sideID;
    pick.shipidFriend = shipidFriend;
    pick.bAccepted = bAccepted;
    if (sideID != NA && bAccepted)
      pick.refused &= ~SideMask(sideID);
    SendPick(GetGroupMission(), pick);
  }

  CFSPlayer* pfsFriend = FindPlayer(shipidFriend);
  CFSPlayer* pfsCommander = sideID == NA ? NULL : GetPickCommander(sideID);
  const char* szFriend = pfsFriend ? pfsFriend->GetName() : "nobody";
  IIgcSite* psite = GetSite();
  if (!bAccepted && pfsCommander)
  {
    debugf("Team pick: %s asks for side %d, with %s, and waits for %s, mission=%x\n", pfsPlayer->GetName(), sideID, szFriend,
            pfsCommander->GetName(), GetCookie());
    psite->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "Waiting for %s to accept you on %s.", pfsCommander->GetName(), m_setup.rgszName[sideID]);
    psite->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsCommander->GetShipID(), NA,
            "%s wants to play on %s. Press Esc, then C, to answer.", pfsPlayer->GetName(), m_setup.rgszName[sideID]);
  }
  else
  {
    debugf("Team pick: %s has side %d, with %s, mission=%x\n", pfsPlayer->GetName(), sideID, szFriend, GetCookie());
    if (sideID == NA && pfsFriend)
      psite->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "You will play on the same team as %s, if the teams can be balanced.", szFriend);
    else if (sideID == NA)
      psite->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "You will play on any team.");
    else if (pfsCommander != pfsPlayer)
      psite->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "You will play on %s, if the teams can be balanced.", m_setup.rgszName[sideID]);
  }

  // Who follows them. Nobody is changed twice, as this one already has the team.
  for (size_t i = 0; i < m_picks.size(); i++)
  {
    if (m_picks[i].shipID == NA || m_picks[i].shipidFriend != shipID || m_picks[i].sideID == sideID)
      continue;
    CFSPlayer* pfsFollower = FindPlayer(m_picks[i].shipID);
    if (!pfsFollower || GetVolunteerSide(m_picks[i].shipID) != NA)
    {
      m_picks[i].shipidFriend = NA;
      SendPick(GetGroupMission(), m_picks[i]);
    }
    else if (IsRefused(pfsFollower, sideID))
    {
      psite->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsFollower->GetShipID(), NA, "You can't follow %s, as the commander of %s refused you.",
              pfsPlayer->GetName(), m_setup.rgszName[sideID]);
      SetPick(pfsFollower, NA, NA, true);
    }
    else
      SetPick(pfsFollower, sideID, shipID, !HasToBeAccepted(pfsFollower, sideID));
  }
}


void CFSMission::PickTeam(CFSPlayer* pfsPlayer, SideID sideID)
{
  assert(IsWaitingRoom());
  if (!CheckPick(pfsPlayer, sideID))
    return;
  SetPick(pfsPlayer, sideID, NA, !HasToBeAccepted(pfsPlayer, sideID));
  UpdateCommanders(); // if they lead the first team
}

void CFSMission::JoinFriend(CFSPlayer* pfsPlayer, CFSPlayer* pfsFriend)
{
  assert(IsWaitingRoom());
  if (pfsFriend == pfsPlayer)
    return;
  // the friend may command a team without having picked it
  const SideID sideCommands = pfsFriend->GetSide()->GetObjectID() < 0 ? NA : GetCommandSide(pfsFriend);
  const SideID sidePicked = GetPickedSide(pfsFriend->GetShipID());
  const SideID sideID = sidePicked != NA ? sidePicked : sideCommands;
  if (!CheckPick(pfsPlayer, sideID))
    return;
  if (sidePicked != sideID)
    SetPick(pfsFriend, sideID, NA, true);
  SetPick(pfsPlayer, sideID, pfsFriend->GetShipID(), !HasToBeAccepted(pfsPlayer, sideID));
  UpdateCommanders();
}


/*-------------------------------------------------------------------------
 * AnswerPick
 *-------------------------------------------------------------------------
 * Purpose:
 *    A commander accepts a player on their team, or doesn't want them there, also if they had a place already.
 */
void CFSMission::AnswerPick(CFSPlayer* pfsCommander, CFSPlayer* pfsPlayer, bool bAccept)
{
  assert(IsWaitingRoom());
  const SideID sideID = GetCommandSide(pfsCommander);
  if (sideID == NA || pfsPlayer == pfsCommander || pfsPlayer->GetSide()->GetObjectID() < 0)
    return;

  const ShipID shipID = pfsPlayer->GetShipID();
  const char* szTeam = m_setup.rgszName[sideID];
  const bool bPicked = GetPickedSide(shipID) == sideID;
  if (bAccept)
  {
    const bool bWasRefused = IsRefused(pfsPlayer, sideID);
    if (!PickAcceptChanges(bWasRefused, bPicked, bPicked && GetPick(pfsPlayer).bAccepted))
      return; // they changed their mind just before
    debugf("Team pick: %s accepts %s on side %d, mission=%x\n", pfsCommander->GetName(), pfsPlayer->GetName(), sideID, GetCookie());
    if (bPicked)
      SetPick(pfsPlayer, sideID, GetPick(pfsPlayer).shipidFriend, true);
    else
    {
      TeamPick& pick = GetPick(pfsPlayer);
      pick.refused &= ~SideMask(sideID);
      SendPick(GetGroupMission(), pick);
      GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "%s would have you on %s now.", pfsCommander->GetName(), szTeam);
    }
    return;
  }

  if (IsRefused(pfsPlayer, sideID))
    return;

  // As in any game, who is off every team is out of the game. That can't happen to the owner.
  bool rgbOpen[c_cSidesMax];
  for (SideID sideOther = 0; sideOther < c_cSidesMax; sideOther++)
    rgbOpen[sideOther] = IsCommandSideOpen(sideOther);
  const TeamPick* ppickNow = FindPick(shipID);
  const bool bAnyLeft = HasOtherTeamLeft(sideID, rgbOpen, ppickNow ? ppickNow->refused : (unsigned char)0);
  const PickRejection rejection = GetPickRejection(bAnyLeft, !bAnyLeft && pfsPlayer == GetOwner());
  if (rejection == c_prjRefused)
  {
    GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsCommander->GetShipID(), NA,
            "%s owns the game, and no other team would have them.", pfsPlayer->GetName());
    return;
  }

  debugf("Team pick: %s rejects %s from side %d, mission=%x\n", pfsCommander->GetName(), pfsPlayer->GetName(), sideID, GetCookie());
  {
    TeamPick& pick = GetPick(pfsPlayer);
    pick.refused |= SideMask(sideID);
    SendPick(GetGroupMission(), pick);
  }
  GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "%s doesn't want you on %s.", pfsCommander->GetName(), szTeam);
  GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsCommander->GetShipID(), NA, "%s won't play on %s.", pfsPlayer->GetName(), szTeam);
  if (bPicked)
    SetPick(pfsPlayer, NA, NA, true);

  if (rejection == c_prjRejectedAndLeaves)
  {
    debugf("Team pick: no team wants %s, so they leave the game, mission=%x\n", pfsPlayer->GetName(), GetCookie());
    RemovePlayerFromMission(pfsPlayer, QSR_LeaderBooted);
  }
}


void CFSMission::SetPickAutoAccept(CFSPlayer* pfsCommander, bool bAccept)
{
  assert(IsWaitingRoom());
  const SideID sideID = GetCommandSide(pfsCommander);
  if (sideID == NA || m_rgfPickAutoAccept[sideID] == bAccept)
    return;

  m_rgfPickAutoAccept[sideID] = bAccept;
  debugf("Team pick: %s turns auto accept %s for side %d, mission=%x\n", pfsCommander->GetName(), bAccept ? "on" : "off", sideID, GetCookie());
  GetSite()->SendChatf(NULL, CHAT_EVERYONE, NA, NA, bAccept ? "%s lets everyone join %s." : "%s accepts players on %s one by one now.",
          pfsCommander->GetName(), m_setup.rgszName[sideID]);
  UpdateCommanders();
}


/*-------------------------------------------------------------------------
 * UpdatePicks
 *-------------------------------------------------------------------------
 * Purpose:
 *    After the commanders or the teams of the match changed: commanders have their own team, nobody has a team that was
 *    closed, and nobody waits for a commander who isn't there or accepts everyone.
 */
void CFSMission::UpdatePicks()
{
  for (SideID sideID = 0; sideID < c_cSidesMax; sideID++)
  {
    CFSPlayer* pfsCommander = GetPickCommander(sideID);
    if (!pfsCommander)
      m_rgfPickAutoAccept[sideID] = true;
    else if (m_rgshipidCommanders[sideID] != NA)
      SetPick(pfsCommander, sideID, NA, true);
    else if (IsRefused(pfsCommander, sideID))
    {
      // the first team's leader left, and it was their turn
      TeamPick& pick = GetPick(pfsCommander);
      pick.refused &= ~SideMask(sideID);
      SendPick(GetGroupMission(), pick);
    }
  }

  for (size_t i = 0; i < m_picks.size(); i++)
  {
    CFSPlayer* pfsPlayer = m_picks[i].sideID == NA ? NULL : FindPlayer(m_picks[i].shipID);
    if (!pfsPlayer)
      continue;
    if (!IsCommandSideOpen(m_picks[i].sideID))
    {
      GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, m_picks[i].shipID, NA, "The team you picked was closed.");
      SetPick(pfsPlayer, NA, NA, true);
    }
    else if (!m_picks[i].bAccepted && !HasToBeAccepted(pfsPlayer, m_picks[i].sideID))
      SetPick(pfsPlayer, m_picks[i].sideID, m_picks[i].shipidFriend, true);
  }
}

// A player joined the waiting room. If they were in it before, a commander who refused them still does.
void CFSMission::RestorePick(CFSPlayer* pfsPlayer)
{
  for (TeamPick& pick : m_picks)
  {
    if (pick.shipID == NA && _stricmp(pick.szName, pfsPlayer->GetName()) == 0)
    {
      pick.shipID = pfsPlayer->GetShipID();
      SendPick(GetGroupMission(), pick);
      return;
    }
  }
}

// A player left the waiting room.
void CFSMission::ForgetPick(CFSPlayer* pfsPlayer)
{
  const ShipID shipID = pfsPlayer->GetShipID();
  for (TeamPick& pick : m_picks)
  {
    if (pick.shipID != NA && pick.shipidFriend == shipID)
    {
      pick.shipidFriend = NA; // they keep the team
      SendPick(GetGroupMission(), pick);
    }
  }

  for (auto it = m_picks.begin(); it != m_picks.end(); ++it)
  {
    if (it->shipID != shipID)
      continue;
    TeamPick none;
    none.shipID = shipID;
    SendPick(GetGroupMission(), none);

    it->shipID = it->shipidFriend = NA;
    it->sideID = NA;
    it->bAccepted = true;
    if (it->refused == 0)
      m_picks.erase(it);
    return;
  }
}

void CFSMission::SendPick(CFMRecipient* precipient, const TeamPick& pick)
{
  g.fm.SetDefaultRecipient(precipient, FM_GUARANTEED);
  BEGIN_PFM_CREATE(g.fm, pfmTeamPick, S, TEAM_PICK)
  END_PFM_CREATE
  pfmTeamPick->shipID       = pick.shipID;
  pfmTeamPick->sideID       = pick.sideID;
  pfmTeamPick->shipidFriend = pick.shipidFriend;
  pfmTeamPick->bAccepted    = pick.bAccepted;
  pfmTeamPick->refused      = pick.refused;
  g.fm.SendMessages(precipient, FM_GUARANTEED, FM_FLUSH);
}

void CFSMission::SendPicks(CFMRecipient* precipient)
{
  for (const TeamPick& pick : m_picks)
  {
    if (pick.shipID != NA)
      SendPick(precipient, pick);
  }
}


/*-------------------------------------------------------------------------
 * DoTeamCommand
 *-------------------------------------------------------------------------
 * Purpose:
 *    The chat commands of a waiting room about teams. The main menu has all of them as well.
 */
bool CFSMission::DoTeamCommand(CFSPlayer* pfsPlayer, const char* szCommand)
{
  assert(IsWaitingRoom());
  const ShipID shipID = pfsPlayer->GetShipID();
  const SideID sideCommands = pfsPlayer->GetSide()->GetObjectID() < 0 ? NA : GetCommandSide(pfsPlayer);

  if (_stricmp(szCommand, "#autoaccept") == 0)
  {
    if (sideCommands == NA)
      GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "Only a commander can do that.");
    else
      SetPickAutoAccept(pfsPlayer, !m_rgfPickAutoAccept[sideCommands]);
    return true;
  }

  if (_strnicmp(szCommand, "#team ", 6) == 0)
  {
    const char* szTeam = szCommand + 6;
    if (_stricmp(szTeam, "any") == 0)
    {
      PickTeam(pfsPlayer, NA);
      return true;
    }
    for (SideID sideID = 0; sideID < m_setup.misparms.nTeams; sideID++)
    {
      if (_stricmp(szTeam, m_setup.rgszName[sideID]) == 0 || (szTeam[0] == '1' + sideID && szTeam[1] == '\0'))
      {
        PickTeam(pfsPlayer, sideID);
        return true;
      }
    }
    GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "There is no team %.40s. Use its number or name, or any.", szTeam);
    return true;
  }

  const bool bJoin = _strnicmp(szCommand, "#join ", 6) == 0;
  const bool bAccept = _strnicmp(szCommand, "#accept ", 8) == 0;
  const bool bReject = _strnicmp(szCommand, "#reject ", 8) == 0;
  if (!bJoin && !bAccept && !bReject)
    return false;

  // the whole name, or a part of it that only one player has
  ZString strName = szCommand + (bJoin ? 6 : 8);
  CFSPlayer* pfsOther = FindPlayer((const char*)strName);
  int cFound = pfsOther ? 1 : 0;
  if (!pfsOther && !strName.IsEmpty())
  {
    const ZString strPart = strName.ToUpper();
    for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
    {
      if (!ISPLAYER(psl->data()) || !psl->data()->GetSide() || !strstr(ZString(psl->data()->GetName()).ToUpper(), strPart))
        continue;
      pfsOther = ((CFSShip*)(psl->data()->GetPrivateData()))->GetPlayer();
      cFound++;
    }
  }

  if (cFound != 1)
    GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA,
            cFound == 0 ? "Nobody in this game is called %.40s." : "More than one player is called %.40s. Use the whole name.", (const char*)strName);
  else if (bJoin)
    JoinFriend(pfsPlayer, pfsOther);
  else if (sideCommands == NA)
    GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "Only a commander can do that.");
  else
    AnswerPick(pfsPlayer, pfsOther, bAccept);
  return true;
}


// Does whoever leads the first team also play on it in the match?
bool CFSMission::StaysOnFirstTeam(CFSPlayer* pfsLeader)
{
  const SideID sideCommands = GetVolunteerSide(pfsLeader->GetShipID());
  const SideID sidePicked = GetPickedSide(pfsLeader->GetShipID());
  return (sideCommands == NA || sideCommands == 0) && (sidePicked == NA || sidePicked == 0);
}


/*-------------------------------------------------------------------------
 * PlanPicks
 *-------------------------------------------------------------------------
 * Purpose:
 *    Which team each of these players gets with these settings, for PlacePicks and before that for GetMatchBlockers. Changes nothing.
 *
 * Parameters:
 *    all: by rank, the highest first
 *    pfsStays: the leader of the first team if they stay on it, or NULL
 */
std::vector<TeamPlanPlayer> CFSMission::PlanPicks(const std::vector<CFSPlayer*>& all, CFSPlayer* pfsStays, const MissionParams& mp, const char* rgfOpen,
                                                  int rankThreshold)
{
  std::vector<TeamPlanPlayer> plan(all.size());
  for (size_t i = 0; i < all.size(); i++)
  {
    const ShipID shipID = all[i]->GetShipID();
    const SideID sideCommands = all[i] == pfsStays ? 0 : GetVolunteerSide(shipID);
    plan[i].rank = std::max(1, (int)all[i]->GetPersistPlayerScore(NA)->GetRank());
    if (sideCommands != NA && sideCommands < mp.nTeams && rgfOpen[sideCommands])
    {
      plan[i].kind = c_tpkFixed;
      plan[i].side = sideCommands;
    }
    if (const TeamPick* ppick = FindPick(shipID))
    {
      plan[i].refused = ppick->refused;
      if (plan[i].kind != c_tpkFixed && ppick->sideID != NA && ppick->bAccepted)
      {
        plan[i].kind = c_tpkPick;
        plan[i].side = ppick->sideID;
      }
      for (size_t j = 0; j < all.size(); j++)
      {
        if (ppick->shipidFriend != NA && all[j]->GetShipID() == ppick->shipidFriend)
          plan[i].friendIndex = (int)j;
      }
    }
  }

  const int imbalance = mp.iMaxImbalance; // 0x7ffe: by rank, 0x7fff: no limit
  TeamPlanRules rules;
  static_assert(sizeof(rules.rgbOpen) / sizeof(rules.rgbOpen[0]) >= c_cSidesMax, "room for every team");
  rules.nTeams = mp.nTeams;
  for (SideID sideID = 0; sideID < rules.nTeams; sideID++)
    rules.rgbOpen[sideID] = !!rgfOpen[sideID];
  rules.nMaxPlayers = mp.nMaxPlayersPerTeam;
  rules.nMinPlayers = mp.nMinPlayersPerTeam;
  rules.maxDifference = imbalance < 0x7ffe ? imbalance : -1;
  rules.maxRankGap = imbalance == 0x7ffe ? rankThreshold : -1;
  MakeTeamPlan(plan, rules);
  return plan;
}


/*-------------------------------------------------------------------------
 * PlacePicks
 *-------------------------------------------------------------------------
 * Purpose:
 *    A waiting room's match starts: give everyone their team, for RandomizeSides. Commanders get their own, and then everyone
 *    the one they or their friend picked, as far as the teams' sizes and ranks allow (teamplan.h). Who picked nothing, or
 *    was never accepted, goes where the teams need them. A commander who refused a player keeps them off the team in the match.
 *
 * Parameters:
 *    players: by rank, the highest first. They are in the team lobby now
 *    pfsStays: the leader of the first team if they are still on it, or NULL
 */
void CFSMission::PlacePicks(const std::vector<CFSPlayer*>& players, CFSPlayer* pfsStays)
{
  auto GetRank = [](CFSPlayer* pfs) { return std::max(1, (int)pfs->GetPersistPlayerScore(NA)->GetRank()); };

  std::vector<CFSPlayer*> all = players;
  if (pfsStays)
  {
    all.insert(all.begin(), pfsStays);
    std::stable_sort(all.begin(), all.end(), [&](CFSPlayer* pfsA, CFSPlayer* pfsB) { return GetRank(pfsA) > GetRank(pfsB); });
  }

  const std::vector<TeamPlanPlayer> plan = PlanPicks(all, pfsStays, m_misdef.misparms, m_misdef.rgfActive, GetRankThreshold());

  // Whoever is the first on a team leads it, so commanders come first
  for (const bool bCommanders : { true, false })
  {
    for (size_t i = 0; i < all.size(); i++)
    {
      CFSPlayer* pfsPlayer = all[i];
      const SideID sideID = plan[i].side < 0 ? SIDE_TEAMLOBBY : (SideID)plan[i].side;
      if ((plan[i].kind == c_tpkFixed) != bCommanders)
        continue;

      if (!bCommanders)
        debugf("Rebalancing: player %s, rank %d%s, goes to side %d, mission=%x\n", pfsPlayer->GetName(),
                (int)pfsPlayer->GetPersistPlayerScore(NA)->GetRank(), pfsPlayer->GetReady() ? "" : ", away", sideID, GetCookie());
      if (const TeamPick* ppick = FindPick(pfsPlayer->GetShipID()))
      {
        CFSPlayer* pfsFriend = FindPlayer(ppick->shipidFriend);
        const bool bMoved = ppick->sideID != NA && ppick->bAccepted && ppick->sideID != sideID;
        debugf("Team pick: %s had side %d%s, with %s, refused by teams %x, and plays on side %d, %s, mission=%x\n", pfsPlayer->GetName(),
                ppick->sideID, ppick->bAccepted ? "" : " but wasn't accepted", pfsFriend ? pfsFriend->GetName() : "nobody", ppick->refused, sideID,
                bMoved ? "moved to balance the teams" : ppick->sideID == sideID ? "as picked" : "as any team would do", GetCookie());
        if (bMoved && sideID != SIDE_TEAMLOBBY)
          GetSite()->SendChatf(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsPlayer->GetShipID(), NA,
                  "The teams had to be balanced, so you play on %s.", m_misdef.rgszName[sideID]);
        pfsPlayer->SetBannedSideMask(ppick->refused);
      }

      if (sideID == SIDE_TEAMLOBBY)
        GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, pfsPlayer->GetShipID(), NA, "No team has a place for you.");
      else if (pfsPlayer != pfsStays)
        AddPlayerToSide(pfsPlayer, m_pMission->GetSide(sideID), true); // a commander may have named it
    }
  }
}
