#include "pch.h"
#include "serverrules.h"
#include "teamplan.h"
#include <startrules.h>
#include <setuprules.h>

// Who is ready for a match.
//
// In a waiting room, the server asks everyone on a team when the match is about to start (RequestStart), because the owner pressed
// Start or the automatic countdown ended. It starts as soon as all of them have said that they are ready, or when the time is up.
// Whoever hasn't said so by then loses their place: they are off the team when the match starts, and can join it later. The teams are
// only made after that (RandomizeSides), so they are balanced without them.
// "Starts" is a countdown of c_secondsToMatch for everyone, still in the waiting room (UpdateReadyCheck). Who comes, goes or says that
// they are ready during it still counts, and so does what the owner changes.
// Being away from the keyboard (CFSPlayer::GetReady) is something else, and doesn't count here.
//
// The match also needs teams of the sizes that the owner chose. A waiting room makes its teams at the start, so GetMatchBlockers makes
// them on paper first, before it asks who is ready and again with only those who are.
//
// In every other game, the team screen's Start has to pass GetStartBlockers. That screen works out the same for its status line.
// Somebody alone, or with only one team open, can always press Start (StartsAtAnySize). An automatic start never does it for them.
//
// Every way to start a match comes through here: PressStart (the owner's Start before a game, an administrator's), RequestStart (the
// owner's Start in a waiting room, its countdown), and GetStartBlockers itself for games that start or restart by themselves.
//
// tools/ready-check-test.ps1 checks the "Ready check: " and "Start refused: " lines in the log.

// How long players have to answer.
static const float c_secondsReadyCheck = 20.0f;

// How long the match then waits at most for the owner's changes in Game setup. Their game gives up after 5 seconds without an answer.
static const float c_secondsSave = 10.0f;

static bool HasShip(const std::vector<ShipID>& ships, ShipID shipID)
{
  return std::find(ships.begin(), ships.end(), shipID) != ships.end();
}

static void RemoveShip(std::vector<ShipID>* pships, ShipID shipID)
{
  pships->erase(std::remove(pships->begin(), pships->end(), shipID), pships->end());
}


/*-------------------------------------------------------------------------
 * GetStartBlockers
 *-------------------------------------------------------------------------
 * Purpose:
 *    Everything that keeps a game without a waiting room from starting now, for people to read. Empty if it can start.
 *
 * Parameters:
 *    bSizesOnly: don't look at who is ready
 *    bPressed:   somebody pressed Start, which works at any size alone or with one team
 */
ZString CFSMission::GetStartBlockers(bool bSizesOnly, bool bPressed)
{
  if (bPressed)
  {
    int cOpen = 0, cPlayers = 0;
    for (SideLinkIGC* psl = m_pMission->GetSides()->first(); psl; psl = psl->next())
    {
      cOpen += m_misdef.rgfActive[psl->data()->GetObjectID()] ? 1 : 0;
      cPlayers += GetCountOfPlayers(psl->data(), true);
    }
    if (StartsAtAnySize(cOpen, cPlayers))
      return ZString();
  }

  std::vector<StartTeam> teams;
  std::vector<IsideIGC*> sides;
  for (SideLinkIGC* psl = m_pMission->GetSides()->first(); psl; psl = psl->next())
  {
    IsideIGC* pside = psl->data();
    const SideID sideID = pside->GetObjectID();
    StartTeam team;
    team.strName = m_misdef.rgszName[sideID];
    team.bActive = !!m_misdef.rgfActive[sideID];
    team.cPlayers = pside->GetShips()->n();
    teams.push_back(team);
    sides.push_back(pside);
  }
  return ::GetStartBlockers(m_misdef.misparms, teams, bSizesOnly,
    [&](int i) { return GetSideRankSum(sides[i], false); },
    [&](int i) { return GetReady(sides[i]->GetObjectID()); },
    [&]() { return GetRankThreshold(); });
}


// serverrules.h
ZString GetStartBlockers(const MissionParams& mp, const std::vector<StartTeam>& teams, bool bSizesOnly,
                         const std::function<int(int)>& getRankSum, const std::function<bool(int)>& getReady,
                         const std::function<int()>& getRankThreshold)
{
  int minPlayers = mp.nMaxPlayersPerTeam;
  int maxPlayers = 0;
  int minTeamRank = 1000000;
  int maxTeamRank = 1;
  int iSmallest = -1, iLargest = -1, iLowest = -1, iHighest = -1;

  ZString strBlockers;
  auto Add = [&strBlockers](const ZString& str) { strBlockers += strBlockers.IsEmpty() ? str : "; " + str; };
  auto GetName = [&teams](int i) { return std::string(i < 0 ? "" : (PCC)teams[i].strName); };

  for (int i = 0; i < (int)teams.size(); i++)
  {
    const bool bActive = teams[i].bActive;
    const int n = teams[i].cPlayers;
    if (mp.bAllowEmptyTeams && n == 0 && !bActive)
      continue;

    if (iSmallest < 0 || n < teams[iSmallest].cPlayers)
      iSmallest = i;
    if (iLargest < 0 || n > teams[iLargest].cPlayers)
      iLargest = i;
    minPlayers = std::min(minPlayers, n);
    maxPlayers = std::max(maxPlayers, n);
    const int rank = getRankSum(i);
    if (iLowest < 0 || rank < minTeamRank)
      iLowest = i;
    if (iHighest < 0 || rank > maxTeamRank)
      iHighest = i;
    minTeamRank = std::min(minTeamRank, rank);
    maxTeamRank = std::max(maxTeamRank, rank);

    const ZString strName = teams[i].strName;
    if (n < mp.nMinPlayersPerTeam)
      Add(GetTooSmallText(GetName(i), n, mp.nMinPlayersPerTeam).c_str());
    else if (n > mp.nMaxPlayersPerTeam)
      Add(GetTooLargeText(GetName(i), n, mp.nMaxPlayersPerTeam).c_str());
    // a team that is too small is never ready
    if (!bSizesOnly && bActive && n >= mp.nMinPlayersPerTeam && !getReady(i))
      Add(strName + " is not ready");
  }

  if (minPlayers + mp.iMaxImbalance < maxPlayers)
    Add(GetUnevenText(GetName(iLargest), maxPlayers, GetName(iSmallest), minPlayers, mp.iMaxImbalance).c_str());
  else if (mp.iMaxImbalance == 0x7ffe && maxTeamRank - minTeamRank > getRankThreshold())
    Add(("the ranks on " + GetName(iHighest) + " are too far above those on " + GetName(iLowest)).c_str());
  return strBlockers;
}


/*-------------------------------------------------------------------------
 * GetMatchPlayers
 *-------------------------------------------------------------------------
 * Purpose:
 *    Who would play if the match after this waiting room started now, the highest rank first, as for RandomizeSides. Whoever the
 *    settings of the match let in no longer (SetMissionParams) isn't one of them.
 */
std::vector<CFSPlayer*> CFSMission::GetMatchPlayers(MatchPlayers who)
{
  const MissionParams& mp = m_setup.misparms;
  std::vector<CFSPlayer*> players;
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    if (!ISPLAYER(psl->data()) || !psl->data()->GetSide() || psl->data()->GetSide()->GetObjectID() < 0)
      continue;
    const ShipID shipID = psl->data()->GetObjectID();
    if ((who == c_mpReady && !HasShip(m_readyPlayers, shipID)) || (who == c_mpNotMissed && HasShip(m_missedReady, shipID)))
      continue;
    CFSPlayer* pfsPlayer = ((CFSShip*)(psl->data()->GetPrivateData()))->GetPlayer();
    const RankID rank = pfsPlayer->GetPersistPlayerScore(NA)->GetRank();
    if ((mp.iMinRank > rank || mp.iMaxRank < rank) && !pfsPlayer->CanCheat() && !IsAdministrator(pfsPlayer))
      continue;
    players.push_back(pfsPlayer);
  }
  std::stable_sort(players.begin(), players.end(), [](CFSPlayer* pfsA, CFSPlayer* pfsB)
  {
    return pfsA->GetPersistPlayerScore(NA)->GetRank() > pfsB->GetPersistPlayerScore(NA)->GetRank();
  });
  return players;
}


/*-------------------------------------------------------------------------
 * GetMatchBlockers
 *-------------------------------------------------------------------------
 * Purpose:
 *    Everything that keeps the match after this waiting room from starting with these players, for people to read. Empty if it can
 *    start. It makes the teams as RandomizeSides will, but only on paper.
 */
ZString CFSMission::GetMatchBlockers(MatchPlayers who)
{
  assert(IsWaitingRoom());
  const MissionParams& mp = m_setup.misparms;
  const std::vector<CFSPlayer*> players = GetMatchPlayers(who);
  const int cPlayers = (int)players.size(), cOpen = CountSetupTeams();
  if (StartsAtAnySize(cOpen, cPlayers))
    return ZString();

  int cReady, cInRoom;
  CountReady(&cReady, &cInRoom);
  const std::string strTooFew = GetTooFewText(cOpen, mp.nMinPlayersPerTeam, cPlayers, who == c_mpEveryone ? cPlayers : cInRoom);
  if (!strTooFew.empty())
    return strTooFew.c_str();

  // the ranks of everyone in the game count for how far those of two teams may differ, as in GetRankThreshold
  int highest = 1, sum = 0, cAll = 0;
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    if (!ISPLAYER(psl->data()))
      continue;
    const int rank = ((CFSShip*)(psl->data()->GetPrivateData()))->GetPlayer()->GetPersistPlayerScore(NA)->GetRank();
    highest = std::max(highest, rank);
    sum += rank;
    cAll++;
  }
  const int threshold = GetSetupRankThreshold(highest, sum, cAll);

  CFSPlayer* pfsLeader = GetLeader(0);
  if (pfsLeader && (!StaysOnFirstTeam(pfsLeader) || std::find(players.begin(), players.end(), pfsLeader) == players.end()))
    pfsLeader = NULL;
  const std::vector<TeamPlanPlayer> plan = PlanPicks(players, pfsLeader, mp, m_setup.rgfActive, threshold);

  std::vector<StartTeam> teams(mp.nTeams);
  std::vector<int> ranks(mp.nTeams, 0);
  for (SideID sideID = 0; sideID < mp.nTeams; sideID++)
  {
    teams[sideID].strName = m_setup.rgszName[sideID];
    teams[sideID].bActive = !!m_setup.rgfActive[sideID];
    teams[sideID].cPlayers = 0;
  }
  for (const TeamPlanPlayer& player : plan)
  {
    if (player.side >= 0)
    {
      teams[player.side].cPlayers++;
      ranks[player.side] += player.rank;
    }
  }
  return ::GetStartBlockers(mp, teams, true, [&](int i) { return ranks[i]; }, [](int) { return true; }, [&]() { return threshold; });
}


/*-------------------------------------------------------------------------
 * RefuseStart
 *-------------------------------------------------------------------------
 * Purpose:
 *    A match doesn't start: tell everyone why, or only whoever pressed Start if everyone was told just now.
 */
void CFSMission::RefuseStart(CFSPlayer* pfsStarter, const ZString& strWhy)
{
  const bool bEveryone = !pfsStarter || TellsEveryone(m_bRefusalTold ? g.timeNow - m_timeRefusalTold : -1.0f);
  debugf("Start refused: %s%s, but %s, mission=%x\n", pfsStarter ? pfsStarter->GetName() : "the server",
          pfsStarter ? " pressed it" : " was about to do it", (PCC)strWhy, GetCookie());
  GetSite()->SendChatf(NULL, bEveryone ? CHAT_EVERYONE : CHAT_INDIVIDUAL_NOFILTER, bEveryone ? NA : pfsStarter->GetShipID(), NA,
          "The match can't start yet: %.220s.", (PCC)strWhy);
  if (bEveryone)
  {
    m_bRefusalTold = true;
    m_timeRefusalTold = g.timeNow;
  }
}


/*-------------------------------------------------------------------------
 * PressStart
 *-------------------------------------------------------------------------
 * Purpose:
 *    Somebody who may do it starts a game without a waiting room: its owner, or an administrator.
 *
 * Returns:
 *    What keeps the game from starting, for people to read. Empty if its countdown runs now
 */
ZString CFSMission::PressStart(float fCountdownLength)
{
  if (GetStage() != STAGE_NOTSTARTED)
    return "it has started already";
  const ZString strBlockers = GetStartBlockers(false, true);
  if (strBlockers.IsEmpty())
  {
    CloseEmptyTeams(); // only somebody alone can have one, and would win at once
    StartCountdown(fCountdownLength);
  }
  return strBlockers;
}

bool IsReadyCheckOver(bool bCanStart, int cReady, int cPlayers, bool bTimeLeft)
{
  return !(bCanStart && cReady < cPlayers && bTimeLeft);
}

int GetReadyNeeded(int cNeededToStart, bool bStartPressed)
{
  return bStartPressed ? 1 : cNeededToStart;
}

bool ReadyCheckStarts(bool bCanStart, int cReady, int cNeeded)
{
  return bCanStart && cReady >= cNeeded;
}

MatchCountdown GetMatchCountdown(bool bCanPlay, bool bTimeLeft)
{
  return !bCanPlay ? MatchCountdown::CalledOff : bTimeLeft ? MatchCountdown::Runs : MatchCountdown::Starts;
}

bool WaitsForSettings(bool bUnsaved, bool bAsked, bool bTimeLeft)
{
  return bUnsaved && (!bAsked || bTimeLeft);
}


/*-------------------------------------------------------------------------
 * RequestStart
 *-------------------------------------------------------------------------
 * Purpose:
 *    Start the match after this waiting room, once everyone was asked if they are ready.
 *
 * Parameters:
 *    pfsStarter: the owner, who pressed Start and so is ready, or NULL if the countdown ended. The owner's match starts with
 *                however many are ready, the other only with enough of them.
 *
 * Returns:
 *    false if the match can't start now. Then everyone was told why
 */
bool CFSMission::RequestStart(CFSPlayer* pfsStarter)
{
  assert(IsWaitingRoom());
  if (!CanRestart())
  {
    if (pfsStarter)
      GetSite()->SendChat(NULL, CHAT_INDIVIDUAL, pfsStarter->GetShipID(), NA, "The match can't start right now.");
    return false;
  }
  if (m_bRestartRequested)
    return true;
  if (m_bReadyCheck)
  {
    if (pfsStarter)
    {
      m_bStartPressed = true;
      ConfirmReady(pfsStarter);
    }
    return true;
  }

  // there is no use in asking who is ready if everyone together can't make the teams
  const ZString strBlockers = GetMatchBlockers(pfsStarter ? c_mpEveryone : c_mpNotMissed);
  if (!strBlockers.IsEmpty())
  {
    RefuseStart(pfsStarter, strBlockers);
    return false;
  }

  m_bReadyCheck = true;
  m_bStartPressed = pfsStarter != NULL;
  m_timeReadyCheck = g.timeNow + c_secondsReadyCheck;
  m_bAskedToSave = m_bMatchCountdown = false;
  m_readyPlayers.clear();

  // the countdown is over, also if the owner was first
  if (m_bAutoStarting)
  {
    m_bAutoStarting = false;
    SendAutoStart(GetGroupMission(), -1.0f);
  }

  int cReady, cPlayers;
  CountReady(&cReady, &cPlayers);
  debugf("Ready check: begins, %d players have %d seconds, %s, mission=%x\n", cPlayers, (int)c_secondsReadyCheck,
          pfsStarter ? "as Start was pressed" : "as the countdown ended", GetCookie());
  SendReadyCheck(GetGroupMission(), c_secondsReadyCheck);

  // bots can't answer
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    if (!ISPLAYER(psl->data()))
      continue;
    CFSPlayer* pfsPlayer = ((CFSShip*)(psl->data()->GetPrivateData()))->GetPlayer();
    if (pfsPlayer == pfsStarter || strcmp(pfsPlayer->GetCDKey(), g.szBotAuthenticationGuid) == 0)
      ConfirmReady(pfsPlayer);
  }

  CountReady(&cReady, &cPlayers);
  if (cReady < cPlayers)
    GetSite()->SendChatf(NULL, CHAT_EVERYONE, NA, NA, "The match is about to start. Are you ready? Press Esc, then Y, or type #ready, within %d seconds.",
            (int)c_secondsReadyCheck);
  return true;
}


// How many players are on a team, and how many of those are ready.
void CFSMission::CountReady(int* pcReady, int* pcPlayers)
{
  *pcReady = *pcPlayers = 0;
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    if (!ISPLAYER(psl->data()) || !psl->data()->GetSide() || psl->data()->GetSide()->GetObjectID() < 0)
      continue;
    ++*pcPlayers;
    if (HasShip(m_readyPlayers, psl->data()->GetObjectID()))
      ++*pcReady;
  }
}


/*-------------------------------------------------------------------------
 * ConfirmReady
 *-------------------------------------------------------------------------
 * Purpose:
 *    A player in a waiting room said that they are ready. Without a ready check, that only matters to somebody who missed the
 *    last one: they count again for the automatic start.
 */
void CFSMission::ConfirmReady(CFSPlayer* pfsPlayer)
{
  assert(IsWaitingRoom());
  const ShipID shipID = pfsPlayer->GetShipID();
  if (pfsPlayer->GetSide()->GetObjectID() < 0)
    return; // still joining

  const bool bMissed = HasShip(m_missedReady, shipID);
  RemoveShip(&m_missedReady, shipID);
  if (m_bReadyCheck ? HasShip(m_readyPlayers, shipID) : !bMissed)
    return;

  if (m_bReadyCheck)
  {
    m_readyPlayers.push_back(shipID);
    int cReady, cPlayers;
    CountReady(&cReady, &cPlayers);
    debugf("Ready check: %s is ready, %d of %d, mission=%x\n", pfsPlayer->GetName(), cReady, cPlayers, GetCookie());
  }
  else
  {
    debugf("Ready check: %s missed the last one and counts again, mission=%x\n", pfsPlayer->GetName(), GetCookie());
    GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, "You count for the start of the match again.");
  }
  SendReady(GetGroupMission(), shipID);
}


/*-------------------------------------------------------------------------
 * UpdateReadyCheck
 *-------------------------------------------------------------------------
 * Purpose:
 *    End the ready check once everyone has answered or the time is up: count down to the match, or go on waiting if too few are
 *    ready. That countdown is part of it, and ends the same way if they can't play any more.
 */
void CFSMission::UpdateReadyCheck(Time timeNow)
{
  int cReady, cPlayers;
  CountReady(&cReady, &cPlayers);
  const bool bCanStart = CanRestart();
  if (!m_bMatchCountdown && !IsReadyCheckOver(bCanStart, cReady, cPlayers, timeNow < m_timeReadyCheck))
    return;

  // who pressed Start may have left since
  int cWaiting, cNeeded;
  HasEnoughWaiting(&cWaiting, &cNeeded);
  cNeeded = GetReadyNeeded(cNeeded, m_bStartPressed);

  const bool bEnoughReady = ReadyCheckStarts(bCanStart, cReady, cNeeded);
  if (m_bMatchCountdown)
    SaveDuringCountdown();
  else if (bEnoughReady && WaitForSettings(timeNow))
    return; // before the teams are looked at, as the changes can be about them

  // the countdown only looks at the teams again if somebody came or left, and at zero
  const bool bTimeLeft = !m_bMatchCountdown || timeNow < m_timeMatch;
  const bool bLook = !m_bMatchCountdown || !bTimeLeft || cReady != m_cReadyCountdown;
  const ZString strBlockers = bEnoughReady && bLook ? GetMatchBlockers(c_mpReady) : ZString();
  const MatchCountdown countdown = GetMatchCountdown(bEnoughReady && strBlockers.IsEmpty(), bTimeLeft);
  if (countdown != MatchCountdown::CalledOff)
  {
    m_cReadyCountdown = cReady;
    if (!m_bMatchCountdown)
    {
      debugf("Ready check: done, %d of %d are ready, so the match starts, mission=%x\n", cReady, cPlayers, GetCookie());
      if (!c_bMatchCountdown)
      {
        m_bRestartRequested = true; // ProcessRestart ends the check, as it needs to know who was ready
        return;
      }
      m_bMatchCountdown = true;
      m_timeMatch = timeNow + c_secondsToMatch;
      m_bAskedToSave = false;
      debugf("Match countdown: begins, %d seconds, mission=%x\n", (int)c_secondsToMatch, GetCookie());
      SendMatchCountdown(GetGroupMission());
    }
    else if (countdown == MatchCountdown::Starts)
    {
      debugf("Match countdown: zero, with %d of %d ready, mission=%x\n", cReady, cPlayers, GetCookie());
      m_bRestartRequested = true; // ProcessRestart ends the check, as it needs to know who was ready
    }
    return;
  }

  debugf("Ready check: called off, %d of %d are ready and %d are needed%s, mission=%x\n", cReady, cPlayers, cNeeded,
          bCanStart ? "" : ", but the match can't start now", GetCookie());
  if (m_bMatchCountdown)
    debugf("Match countdown: called off with %.1f seconds left, mission=%x\n", std::max(0.0f, m_timeMatch - timeNow), GetCookie());
  m_bReadyCheck = m_bMatchCountdown = false; // S_READY_CHECK ends the countdown on every screen too
  m_missedReady.clear();
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    const ShipID shipID = psl->data()->GetObjectID();
    if (!ISPLAYER(psl->data()) || !psl->data()->GetSide() || psl->data()->GetSide()->GetObjectID() < 0 || HasShip(m_readyPlayers, shipID))
      continue;
    if (!bCanStart)
    {
      SendReady(GetGroupMission(), shipID); // not their fault, so their game shouldn't say that they missed it
      continue;
    }
    m_missedReady.push_back(shipID);
    debugf("Ready check: %s wasn't ready, and doesn't count until they are, mission=%x\n", psl->data()->GetName(), GetCookie());
    GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA,
            "You weren't ready, so you don't count for the start of the match. Press Esc, then Y, or type #ready, when you are.");
  }
  m_readyPlayers.clear();
  SendReadyCheck(GetGroupMission(), -1.0f);
  if (!strBlockers.IsEmpty())
    RefuseStart(NULL, strBlockers);
  else if (bCanStart)
    GetSite()->SendChat(NULL, CHAT_EVERYONE, NA, NA, GetCalledOffText(cReady, cPlayers, cNeeded).c_str());
  else
    GetSite()->SendChat(NULL, CHAT_EVERYONE, NA, NA, "The match can't start right now.");
}


/*-------------------------------------------------------------------------
 * WaitForSettings
 *-------------------------------------------------------------------------
 * Purpose:
 *    The match is about to start. If the owner has changes in Game setup that we don't have, ask their game to save them.
 *
 * Returns:
 *    true while the match has to wait for them
 */
bool CFSMission::WaitForSettings(Time timeNow)
{
  const bool bUnsaved = m_shipidUnsaved != NA && m_shipidUnsaved == m_shipidOwner;
  if (!WaitsForSettings(bUnsaved, m_bAskedToSave, timeNow < m_timeSave))
  {
    if (m_bAskedToSave)
      debugf("Ready check: the owner's changes %s, mission=%x\n", bUnsaved ? "didn't come in time" : "are saved or no longer wanted", GetCookie());
    return false;
  }
  if (m_bAskedToSave)
    return true;

  m_bAskedToSave = true;
  m_timeSave = timeNow + c_secondsSave;
  debugf("Ready check: the match waits for the owner's changes in Game setup, mission=%x\n", GetCookie());
  AskToSave();
  return true;
}

// The owner goes on changing the match while the countdown runs. It doesn't wait for that, so their game has to save each change at once.
void CFSMission::SaveDuringCountdown()
{
  const bool bUnsaved = m_shipidUnsaved != NA && m_shipidUnsaved == m_shipidOwner;
  if (bUnsaved && !m_bAskedToSave)
    AskToSave();
  m_bAskedToSave = bUnsaved;
}

void CFSMission::AskToSave()
{
  if (CFSPlayer* pfsOwner = GetOwner())
  {
    g.fm.SetDefaultRecipient(pfsOwner->GetConnection(), FM_GUARANTEED);
    BEGIN_PFM_CREATE(g.fm, pfmUnsaved, CS, SETUP_UNSAVED)
    END_PFM_CREATE
    pfmUnsaved->bUnsaved = true;
    g.fm.SendMessages(pfsOwner->GetConnection(), FM_GUARANTEED, FM_FLUSH);
  }
}

void CFSMission::SetUnsaved(CFSPlayer* pfsOwner, bool bUnsaved)
{
  assert(IsWaitingRoom() && pfsOwner == GetOwner());
  m_shipidUnsaved = bUnsaved ? pfsOwner->GetShipID() : NA;
}


/*-------------------------------------------------------------------------
 * JoinReadyCheck
 *-------------------------------------------------------------------------
 * Purpose:
 *    Somebody joined the waiting room during a ready check. They only just chose to play, so they are ready.
 */
void CFSMission::JoinReadyCheck(CFSPlayer* pfsPlayer)
{
  if (!m_bReadyCheck)
    return;
  SendReadyCheck(pfsPlayer->GetConnection(), std::max(0.0f, m_timeReadyCheck - g.timeNow));
  for (ShipID shipID : m_readyPlayers)
    SendReady(pfsPlayer->GetConnection(), shipID);
  if (m_bMatchCountdown)
    SendMatchCountdown(pfsPlayer->GetConnection()); // what is left of it
  ConfirmReady(pfsPlayer);
}

// A player left the team of a waiting room.
void CFSMission::ForgetReady(CFSPlayer* pfsPlayer)
{
  RemoveShip(&m_readyPlayers, pfsPlayer->GetShipID());
  RemoveShip(&m_missedReady, pfsPlayer->GetShipID());
  if (m_shipidUnsaved == pfsPlayer->GetShipID())
    m_shipidUnsaved = NA; // their game wouldn't answer. It says so again once they are back
}

void CFSMission::ResetReadyCheck()
{
  m_bReadyCheck = m_bStartPressed = m_bAskedToSave = m_bMatchCountdown = false;
  m_shipidUnsaved = NA;
  m_readyPlayers.clear();
  m_missedReady.clear();
}


/*-------------------------------------------------------------------------
 * SendBackNotReady
 *-------------------------------------------------------------------------
 * Purpose:
 *    The match starts: whoever wasn't ready goes off the team. This is while the waiting room is still on, so a commander who
 *    wasn't ready is replaced as if they had left. They stay in the game, and can join a team from the team screen.
 *
 * Returns:
 *    for each of them, the teams whose commanders refused them, as a SideMask for each player. That has to count in the match too.
 */
std::vector<std::pair<ShipID, unsigned char>> CFSMission::SendBackNotReady()
{
  assert(IsWaitingRoom());
  std::vector<std::pair<ShipID, unsigned char>> back;
  if (!m_bReadyCheck)
    return back; // the match starts without one

  std::vector<CFSPlayer*> players;
  for (ShipLinkIGC* psl = m_pMission->GetShips()->first(); psl; psl = psl->next())
  {
    if (ISPLAYER(psl->data()) && psl->data()->GetSide() && psl->data()->GetSide()->GetObjectID() >= 0
        && !HasShip(m_readyPlayers, psl->data()->GetObjectID()))
      players.push_back(((CFSShip*)(psl->data()->GetPrivateData()))->GetPlayer());
  }

  for (CFSPlayer* pfsPlayer : players)
  {
    const ShipID shipID = pfsPlayer->GetShipID();
    const TeamPick* ppick = FindPick(shipID);
    back.push_back(std::make_pair(shipID, ppick ? ppick->refused : (unsigned char)0));
    debugf("Ready check: %s wasn't ready and goes back to waiting, mission=%x\n", pfsPlayer->GetName(), GetCookie());
    RemovePlayerFromSide(pfsPlayer, QSR_NotReady);
    pfsPlayer->SetLastSide(SIDE_TEAMLOBBY); // or they could only join that team if the match doesn't allow changing teams
    GetSite()->SendChat(NULL, CHAT_INDIVIDUAL_NOFILTER, shipID, NA, GetLockSides()
            ? "You weren't ready, so the match started without you. The owner has locked the teams."
            : "You weren't ready, so the match started without you. Pick a team and press Join to play.");
  }
  return back;
}


void CFSMission::SendReadyCheck(CFMRecipient* precipient, float secondsLeft)
{
  g.fm.SetDefaultRecipient(precipient, FM_GUARANTEED);
  BEGIN_PFM_CREATE(g.fm, pfmReadyCheck, S, READY_CHECK)
  END_PFM_CREATE
  pfmReadyCheck->secondsLeft = secondsLeft;
  g.fm.SendMessages(precipient, FM_GUARANTEED, FM_FLUSH);
}

// In a waiting room with a ready check, the start time is that of the match after it. It isn't in our mission params until then.
void CFSMission::SendMatchCountdown(CFMRecipient* precipient)
{
  g.fm.SetDefaultRecipient(precipient, FM_GUARANTEED);
  BEGIN_PFM_CREATE(g.fm, pfmStartTime, S, SET_START_TIME)
  END_PFM_CREATE
  pfmStartTime->timeStart = m_timeMatch;
  g.fm.SendMessages(precipient, FM_GUARANTEED, FM_FLUSH);
}

void CFSMission::SendReady(CFMRecipient* precipient, ShipID shipID)
{
  g.fm.SetDefaultRecipient(precipient, FM_GUARANTEED);
  BEGIN_PFM_CREATE(g.fm, pfmReadyConfirm, CS, READY_CONFIRM)
  END_PFM_CREATE
  pfmReadyConfirm->shipID = shipID;
  g.fm.SendMessages(precipient, FM_GUARANTEED, FM_FLUSH);
}
