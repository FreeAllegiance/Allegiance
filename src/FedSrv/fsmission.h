/*-------------------------------------------------------------------------
 * FSMission.h
 * 
 * Class header for managing missions
 * 
 * Owner: 
 * 
 * Copyright 1986-1998 Microsoft Corporation, All Rights Reserved
 *-----------------------------------------------------------------------*/

#ifndef _FSMISSION_H_
#define _FSMISSION_H_
#include "pch.h"
#include <features.h>
#include <launchrules.h>

inline unsigned char   SideMask(SideID sid)
{
    assert (sid >= 0);
    return (unsigned char)(0x01 << sid);
}
inline unsigned char   SideMask(IsideIGC* pside)
{
    assert (pside);
    return SideMask(pside->GetObjectID());
}

class CFSMission;
class CFSPlayer;
class CFSSide;
class CAdminGame;
class CAdditionalAGCParamData;

typedef Slist_utl<CFSMission*> ListFSMission;
typedef Slink_utl<CFSMission*> LinkFSMission;

struct JoinRequest
{
  CFSPlayer * pfsPlayer;
  IsideIGC *  pSide;
};

typedef Slist_utl<JoinRequest*> ListJoinReq;
typedef Slink_utl<JoinRequest*> LinkJoinReq;

class IMissionSite : IObject
{
public:
  virtual void Create(CFSMission * pfsMission) {}
  virtual void Destroy(CFSMission * pfsMission) {}
};

class OldPlayerInfo
{
    public:
        OldPlayerInfo(void)
        :
            pso(true),
            sideID(NA),
            pclusterLifepod(NULL)
        {
        }

        ~OldPlayerInfo(void)
        {
        }

        PlayerScoreObject           pso;
        int                         characterID;
        SideID                      sideID;         //Simply using this as a cookie
        char                        name[c_cbName];
        IclusterIGC*                pclusterLifepod;
        Vector                      positionLifepod;
        unsigned char               bannedSideMask;
		// mdvalley: Track last flown for
		SideID						lastSide;
};
typedef Slist_utl<OldPlayerInfo>    OldPlayerList;
typedef Slink_utl<OldPlayerInfo>    OldPlayerLink;

// mmf/KGJV 09/07 allow only one ballot of each type at a time
typedef int BallotType;
#define BALLOT_RESIGN      1
#define BALLOT_OFFERDRAW   2
#define BALLOT_ACCEPTDRAW  3
#define BALLOT_MUTINY      4

class Ballot
{
public:
    
  // do any steps needed to update the current ballot.  Returns true iff 
  // the ballot is no longer needed.
  virtual bool Update(const Time& now);
  
  // cancels the pending vote
  virtual void Cancel();

  // records the given vote from a player
  virtual void CastVote(CFSPlayer* pfsPlayer, bool bVote);

  // gets the ID of this ballot
  BallotID GetBallotID();

  // return the ballot type  
  BallotType GetType();      // mmf/KGJV 09/07 allow only one ballot of each type at a time

  // destructor
  virtual ~Ballot() {};

protected:

  // initializes the ballot for a given vote proposed by a player to their team
  void Init(CFSPlayer* pfsInitiator, const ZString& pzProposal, const ZString& strBallotText);

  // initializes the ballot for a given vote proposed by a team to all other teams
  void Init(CFSSide* pfsideInitiator, const ZString& pzProposal, const ZString& strBallotText);

  // gets a string describing the current tally of votes
  ZString GetTallyString();

  // performs the appropriate result when the vote passes
  virtual void OnPassed();

  // performs the appropriate result when the vote passes
  virtual void OnFailed();

  // tests whether the vote passes
  bool HasPassed();

  // tests to see if we have received all of the votes
  bool AllVotesAreIn();

  // the group in question
  CFSMission*   m_pmission;
  ChatTarget    m_chattarget;
  ObjectID      m_groupID;
  CFMRecipient* m_pgroup;

  // the text of the proposal
  ZString m_strProposal;

  // the tallies of votes by side
  int m_cInFavor[c_cSidesMax];
  int m_cOpposed[c_cSidesMax];
  int m_cAbstaining[c_cSidesMax];

  // the ships that can still vote
  TVector<ShipID, DefaultEquals> m_vShips;

  // the ID of this ballot
  BallotID m_ballotID;

  // the ID of the next ballot to be created.
  static BallotID s_ballotIDNext;

  // the expiration time of the ballot
  Time m_timeExpiration;

  bool m_bCanceled;

  // KGJV #110
  bool m_bHideToLeader;

  // mmf/KGJV 09/07 allow only one ballot of each type at a time
  BallotType m_type;

};

typedef TList<Ballot*> BallotList;

// KGJV #110
class MutinyBallot : public Ballot
{
  IsideIGC* m_pside;
  ShipID m_idInitiatorShip;
public:
  MutinyBallot(CFSPlayer* pfsInitiator);
  virtual void OnPassed();
};

// a ballot used when a player suggests resigning
class ResignBallot : public Ballot
{
  IsideIGC* m_pside;
public:
  ResignBallot(CFSPlayer* pfsInitiator);
  virtual void OnPassed();
};

// a ballot used when a player suggests offering a draw
class OfferDrawBallot : public Ballot
{
  CFSSide* m_pfside;
public:
  OfferDrawBallot(CFSPlayer* pfsInitiator);
  virtual void OnPassed();
};

// a ballot used when one team offers a draw
class AcceptDrawBallot : public Ballot
{
public:
  AcceptDrawBallot(CFSSide* pfsideInitiator);
  virtual void OnPassed();
};

class CFSMission
{
public:
  CFSMission(
      const MissionParams& misparms,
      char * szDesc,
      IMissionSite * psiteMission,
      IIgcSite * psiteIGC,
      CAdditionalAGCParamData * paagcParamData,
      const char* pszStoryText
      );
  virtual ~CFSMission();
  static const ListFSMission * GetMissions()
  {
    return &s_list;
  }
  static CFSMission *   GetMission(DWORD dwCookie);
  static CFSMission *   GetMissionFromIGCMissionID(DWORD dwIGCMissionID);
  MissionID             GetMissionID()
  {
    return m_pMission->GetMissionID();
  }
  DWORD                 GetCookie()    
  {
    return m_misdef.dwCookie;
  }
  void                  SetCookie(DWORD dwCookie)
  {
    m_misdef.dwCookie = dwCookie;
    SetLobbyIsDirty();
  }
  void SetLobbyIsDirty();
  bool GetLobbyIsDirty()
  {
    return m_fLobbyDirty;
  }
  void UpdateLobby(Time now);
  void AdvertiseIfRenamed(const MissionParams& misparmsOld);
  ImissionIGC *         GetIGCMission()   
  {
    return m_pMission;
  }
  IIgcSite*             GetSite()         
  {
    return m_psiteIGC;
  }
  const FMD_S_MISSIONDEF * GetMissionDef() 
  {
    return &m_misdef;
  }
  void                  QueueLobbyMissionInfo();
  STAGE                 GetStage()        
  {
    return m_misdef.stage;
  }
  void                  SetStage(STAGE stage);

  void                  SetSideName(SideID sid, const char* szName);
  void                  SetSideSquad(SideID sid, SquadID squadID);
  CFSPlayer *           GetLeader(SideID sid);
  SectorLooks &         GetLooks() {return m_looks;}
  unsigned int          NextPodCall() {return ++m_cPodCalls ? m_cPodCalls : ++m_cPodCalls;} // never 0, see podcalls.h
  void                  SetLeader(CFSPlayer * pfsPlayer);
  void                  SetLeaderID(SideID sideID, ShipID shipID);
  CFSPlayer *           GetOwner();
  void					SetOwner(short iSide); // BT - WOPR

  // A waiting-room game is owned by a player, on whatever team they are: the one who created it, until they pass it on or
  // leave. Every other game is owned by the leader of the team that had the first leader.
  bool                  IsOwnedByPlayer() const { return m_shipidOwner != NA; }
  void                  PassOwner(CFSPlayer* pfsFrom, CFSPlayer* pfsTo); // only for the owner of such a game
  CFSPlayer *           FindPlayer(ShipID shipID); // in this mission, on any team or none; NULL if there is no such player
  CFSPlayer *           FindPlayer(const char* szName);

  // In a waiting room, players volunteer to command the teams of the match after it. Only call these in one.
  void                  SetCommandWish(CFSPlayer* pfsPlayer, bool bCommand);
  void                  HandOverCommand(CFSPlayer* pfsFrom, CFSPlayer* pfsTo);
  SideID                GetCommandSide(CFSPlayer* pfsPlayer); // the team of that match they command so far, or NA

  // In a waiting room, players pick a team of that match, or the team of a friend, and its commander can refuse them
  // (teampicks.cpp). Only call these in one.
  void                  PickTeam(CFSPlayer* pfsPlayer, SideID sideID); // NA for any
  void                  JoinFriend(CFSPlayer* pfsPlayer, CFSPlayer* pfsFriend);
  void                  AnswerPick(CFSPlayer* pfsCommander, CFSPlayer* pfsPlayer, bool bAccept); // rejecting also takes them off the team
  void                  SetPickAutoAccept(CFSPlayer* pfsCommander, bool bAccept);
  bool                  DoTeamCommand(CFSPlayer* pfsPlayer, const char* szCommand); // from the chat. False if it isn't one of these
  void                  AddPlayerToMission(CFSPlayer * pfsPlayer);
  void                  RemovePlayerFromMission(CFSPlayer * pfsPlayer, QuitSideReason reason, const char* szMessageParam = NULL);
  void                  AddPlayerToSide(CFSPlayer * pfsPlayer, IsideIGC * pside, bool bKeepName = false);
  void                  RemovePlayerFromSide(CFSPlayer * pfsPlayer, QuitSideReason reason, const char* szMessageParam = NULL);
  bool                  RemovePlayerByName(const char* szCharacterName, QuitSideReason reason, const char* szMessageParam = NULL);
  bool                  RemovePlayerByCDKey(const char* szCDKey, QuitSideReason reason, const char* szMessageParam = NULL);
  int                   GetCountOfPlayers(IsideIGC * pside, bool bCountGhosts);
  int                   GetSideRankSum(IsideIGC * pside, bool bCountGhosts);	// TE: Added for balancing
  int                   GetRankThreshold();	// TE: Added for balancing
  bool                  HasPlayers(IsideIGC * pside, bool bCountGhosts);
  IstationIGC *         GetBase(IsideIGC * pside);
  int                   GetCountSides()   
  {
    assert(m_pMission->GetSides()->n() == m_misdef.misparms.nTeams);
    return m_misdef.misparms.nTeams;
  }
  void                  RecordGameResults();
  void                  RecordTeamResults(IsideIGC* pside, nlohmann::json* jGame = nullptr);
  void                  RecordPlayerResults(IshipIGC* pship, CFSPlayer *player, SideID sid, nlohmann::json* jGame = nullptr); // BT - STEAM - Enable the CSteamAchievements object that is attached to the player to be sent to the stats recording functions.
  void                  QueueGameoverMessage(bool bWaitingRoomNext = false);

  IsideIGC*             CheckForVictoryByStationBuild(IsideIGC* pside);
  IsideIGC*             CheckForVictoryByStationCapture(IsideIGC* pside, IsideIGC* psideOld);
  IsideIGC*             CheckForVictoryByStationKill(IstationIGC* pstationKilled, IsideIGC* psideOld);

  IsideIGC*             CheckForVictoryByKills(IsideIGC* pside);
  IsideIGC*             CheckForVictoryByInactiveSides(bool& bAllSidesInactive);
  IsideIGC*             CheckForVictoryByFlags(IsideIGC* pside, SideID sidFlag);

  void                  GameOver(IsideIGC*      psideWin,
                                 const char*    pszReason);

  void                  SetMissionParams(const MissionParams & misparms);

  // A waiting room is set up while it waits: these change what the match after it will be, and tell everyone. Only call
  // them in one. The waiting room keeps its own rules, except that the locks count at once.
  void                  SetUpParams(const MissionParams& misparms);
  void                  SetUpSideActive(SideID sideID, bool bActive);
  void                  SetUpAlliances(SideID sideID, SideID sideAlly); // as UpdateAlliances
  void                  SetUpSideCiv(SideID sideID, CivID civID);
  void                  SetUpSideName(SideID sideID, const char* szName);
  // What the owner chose for this game: in a waiting room, for the match after it.
  const MissionParams&  GetChosenParams() const { return IsWaitingRoom() ? m_setup.misparms : m_misdef.misparms; }
  void                  SendSetup(CFMRecipient* precipient);
  int                   GetWaitingPlaces() const; // for how many players that match has room
  void                  StartCountdown(float fCountdownLength);
  void                  DelayCountdown(float fDelayLength);
  void                  StartGame();
  bool                  RequestRestart(); // ends this game without results and starts it again; false if it can't
  bool                  RequestStart(CFSPlayer* pfsStarter); // the same for a waiting room, after a ready check (readycheck.cpp)
  void                  ConfirmReady(CFSPlayer* pfsPlayer);  // only call it in a waiting room
  void                  SetUnsaved(CFSPlayer* pfsOwner, bool bUnsaved); // changes in Game setup that we don't have. Only call it in a waiting room
  ZString               PressStart(float fCountdownLength); // the same for any other game, unless the returned text says why not
  ZString               GetStartBlockers(bool bSizesOnly = false, bool bPressed = false); // what keeps any other game from starting; empty if nothing does
  void                  RefuseStart(CFSPlayer* pfsStarter, const ZString& strWhy);
  DelPositionReqReason  CheckPositionRequest(CFSPlayer * pfsPlayer, IsideIGC * pside);
  void                  RequestPosition(CFSPlayer * pfsPlayer, IsideIGC * pside, bool bRejoin);
  void                  VacateStation(IstationIGC * pstation);
  void                  SetAutoAccept(IsideIGC * pside, bool fAccept);
  bool                  GetAutoAccept(IsideIGC * pside) 
  {
    return !!m_misdef.rgfAutoAccept[pside->GetObjectID()];
  }
  void                  SetLockLobby(bool bLock);
  void                  SetLockSides(bool bLock);
  void                  SetMaxTeamImbalance(int imbalance); // mmf: added this to fmission.cpp
  bool                  GetLockSides();
  void                  FlushSides();	// TE: Added FlushSides function
  void                  RandomizeSides(bool bStarting = false); // true when a waiting room's match starts

  void                  SetSideCiv(IsideIGC * pside, IcivilizationIGC * pciv);
  void					SetSideActive(SideID sideid, bool bActive); // KGJV #62
  bool					GetSideActive(SideID sideid);				// KGJV #62

  void					SetSideAllies(SideID sideid, char Allies);      // #ALLY
  char					GetSideAllies(SideID sideid);                   // #ALLY
  void                  UpdateAlliances(SideID sideID,SideID sideAlly); // #ALLY

  bool					GetAllowEmptyTeams() { return m_misdef.misparms.bAllowEmptyTeams;} // KGJV #62
  void					SetAllowEmptyTeams(bool bValue) { m_misdef.misparms.bAllowEmptyTeams = bValue;} // KGJV #62
  void                  KeepClosedTeamsBases() { m_bKeepClosedTeamsBases = true; } // for the scripted test on a private test server, which opens the team later
  void                  DeactivateSide(IsideIGC * pside);
  void                  GiveSideMoney(IsideIGC * pside, Money money);
  Money                 GetTimedIncome(IsideIGC * pside); // what each timed payday brings the whole team, without miner income
  Money                 GetTimedShare(IsideIGC * pside);  // one player's part of that
  void                  SetForceReady(SideID iSide, bool fForceReady);
  bool                  GetForceReady(SideID iSide) 
  {
    assert(iSide > NA); 
    return !!m_misdef.rgfForceReady[iSide];
  }
  bool                  GetReady(SideID iSide)      
  {
    assert(iSide > NA); 
    return !!m_misdef.rgfReady[iSide];
  }
  void                  PlayerReadyChange(CFSPlayer * pfsPlayer);
  bool                  RejectSideJoinRequests(IsideIGC * pSide);
  bool                  RemoveJoinRequest(CFSPlayer * pfsPlayer, IsideIGC * psideDest);
  SideID                PickNewSide(CFSPlayer* pfsPlayer, bool bAllowTeamLobby, unsigned char bannedSideMask);
  void                  PlacePlayer(CFSPlayer* pfsPlayer);
  // What a team's players did with cash in the real match, for the playtest numbers in the log
  enum PlaytestCash { c_pcDropped, c_pcThrownOut, c_pcPickedUp, c_pcBanked, c_pcMax };
  void                  CountPlaytestCash(IsideIGC* pside, PlaytestCash pc, Money amount);

  bool                  IsBetweenWaitingRooms();
  void                  SetCreatorPassword(const char* szPassword);
  bool                  IsWaitingRoom() const { return m_misdef.misparms.bWaitingRoom; }
  bool                  HasFeature(Feature feature) const { return IsFeatureOn(m_misdef.misparms.featuresChanged, feature); }
  bool                  CanLaunchNow() const;   // false while the count in the hangar runs
  void                  DoTick(Time timeNow);
  void                  UpdateCashMagnets(Time timeNow);    // pilotupgrades.cpp
  void                  CreateCluster(IclusterIGC * pIclusterIGC);
  void                  DeleteCluster(IclusterIGC * pIclusterIGC);
  const std::vector<CFSCluster*> * GetFSClusters() 
  { 
    return &m_pFSClusters;
  }
  void                  CreateSide(IsideIGC * pIsideIGC);
  void                  DeleteSide(IsideIGC * pIsideIGC);
  const std::vector<CFSSide*> * GetFSSides() 
  { 
    return &m_pFSSides;
  }
  CFMGroup *            GetGroupRealSides() 
  {
    return m_pgrpSidesReal;
  }
  CFMGroup *            GetGroupLobbySide() 
  {
    CFSSide * pfsside = CFSSide::FromIGC(m_pMission->GetSide(SIDE_TEAMLOBBY));
    return pfsside ? pfsside->GetGroup() : NULL;
  }
  CFMGroup *            GetGroupMission() 
  {
    return m_pgrpMission;
  }

  DWORD                 IncrementFrame(void)
  {
      return m_nFrame++;
  }

  void                  SaveAsOldPlayer(CFSPlayer* pfsplayer, bool bBooted);

  // Masks for dwSendBootTo above
  static const DWORD    c_sbtPlayer;
  static const DWORD    c_sbtLeader;

  SYSTEMTIME * GetStartTime() { return &m_stStartTime;} // in UTC not PST

  float GetGameDuration() {return m_flGameDuration;}

  OldPlayerLink*    GetOldPlayerLink(const char* name)
  {
    for (OldPlayerLink* popl = m_oldPlayers.first(); (popl != NULL); popl = popl->next())
    {
        if (_stricmp(popl->data().name, name) == 0)
            return popl;
    }
    return NULL;
  }

  bool                  ShouldDelete()
  {
    return m_bShouldDelete
        || (m_bAwaitingCreator && !m_bHadPlayer && Time::Now() - m_timeAwaitingCreator > c_secondsAwaitingCreator);
  }

  // A player had the lobby create this game, and is on the way. If they changed their mind, and nobody else comes, it goes away by itself.
  void                  AwaitCreator()
  {
    m_bAwaitingCreator = true;
    m_timeAwaitingCreator = Time::Now();
  }

  bool                  GetScoresCount()
  {
    return m_misdef.misparms.bScoresCount;
  }

  void AddInvitation(SideID sid, char * szPlayerName);

  bool                  RequiresInvitation() 
  { 
    return m_nInvitationListID != 0; 
  }

  bool                  IsInvited(CFSPlayer * pPlayer);
  bool                  IsSquadGame()
  {
    return m_misdef.misparms.bSquadGame;
  }

  const ZString&        GetDetailsFiles()
  {
    return m_strDetailsFiles;
  }
  void SetDetailsFiles(const ZString& strDetailsFiles)
  {
    m_strDetailsFiles = strDetailsFiles;
    SetLobbyIsDirty();
  }

  void                  AddBallot(Ballot * pBallot);
  void                  TallyVote(CFSPlayer* pfsPlayer, BallotID ballotID, bool bVote);
  bool					HasBallots(BallotType iType); // mmf/KGJV 09/07 allow only one ballot of each type at a time

  void                  MakeOverrideTechBits(); // alloc memory for overriding tech bits as needed

  TechTreeBitMask *     m_pttbmAltered;     // this is actually a point to an array of TechTrees. This is for overriding starting tech bits.
  TechTreeBitMask *     m_pttbmNewSetting;  // We have two masks, one for which bits have changed, and one for the new bits

  IsideIGC*             GetSideWon(void) const { return m_psideWon; }

  const char*           GetStoryText() const {return m_strStoryText;}
  
private:
  void                  InitSide(SideID sid);
  void                  MaintainSquadLeadership(SideID sid);
  void                  ProcessGameOver();
  void                  ProcessRestart();
  bool                  CanOpenWaitingRoom();
  bool                  CanHaveWaitingRoom();
  void                  ReturnToWaitingRoom();
  void                  SetWaitingRoom(bool bWaitingRoom);
  GameSetup             GetCurrentSetup();
  int                   CountSetupTeams() const;
  void                  OnSetupChanged();
  void                  LogSetup(const char* szWhat, const GameSetup& setup);
  void                  ApplySetup();
  void                  SetOwnerPlayer(CFSPlayer* pfsPlayer, const char* szWhy);
  void                  SendRoles(CFMRecipient* precipient);
  void                  ResetCommanders();
  bool                  HasDeclined(ShipID shipID) const;
  bool                  IsCommandSideOpen(SideID sideID) const;
  SideID                GetVolunteerSide(ShipID shipID) const;
  SideID                PickCommandSide(CFSPlayer* pfsPlayer);
  CFSPlayer *           PickCommander(SideID sideID, CFSPlayer* pfsNot, bool bVolunteersToo);
  void                  UpdateCommanders();
  void                  SettleCommanders();

  // What a player in a waiting room wants. Kept by name after they leave if a commander refused them, so that coming back
  // doesn't help.
  struct TeamPick
  {
    char          szName[c_cbName];
    ShipID        shipID = NA;        // NA after they left
    SideID        sideID = NA;        // NA for any
    ShipID        shipidFriend = NA;  // whose picks they follow. Both have the same sideID
    bool          bAccepted = true;
    unsigned char refused = 0;        // SideMask of each team that doesn't want them
  };
  TeamPick *            FindPick(ShipID shipID);
  TeamPick &            GetPick(CFSPlayer* pfsPlayer);
  SideID                GetPickedSide(ShipID shipID);
  CFSPlayer *           GetPickCommander(SideID sideID);
  bool                  IsRefused(CFSPlayer* pfsPlayer, SideID sideID);
  bool                  HasToBeAccepted(CFSPlayer* pfsPlayer, SideID sideID);
  bool                  CheckPick(CFSPlayer* pfsPlayer, SideID sideID);
  void                  SetPick(CFSPlayer* pfsPlayer, SideID sideID, ShipID shipidFriend, bool bAccepted);
  void                  UpdatePicks();
  void                  RestorePick(CFSPlayer* pfsPlayer);
  void                  ForgetPick(CFSPlayer* pfsPlayer);
  void                  SendPick(CFMRecipient* precipient, const TeamPick& pick);
  void                  SendPicks(CFMRecipient* precipient);
  bool                  StaysOnFirstTeam(CFSPlayer* pfsLeader);
  enum MatchPlayers { c_mpEveryone, c_mpNotMissed, c_mpReady }; // of a waiting room: who missed the last ready check doesn't count for an automatic start
  std::vector<CFSPlayer*> GetMatchPlayers(MatchPlayers who);
  ZString               GetMatchBlockers(MatchPlayers who); // what keeps its match from starting with them; empty if nothing does
  void                  CountReady(int* pcReady, int* pcPlayers);
  void                  UpdateReadyCheck(Time timeNow);
  bool                  WaitForSettings(Time timeNow);
  void                  SaveDuringCountdown();
  void                  AskToSave();
  void                  JoinReadyCheck(CFSPlayer* pfsPlayer);
  void                  ForgetReady(CFSPlayer* pfsPlayer);
  void                  ResetReadyCheck();
  std::vector<std::pair<ShipID, unsigned char>> SendBackNotReady();
  void                  SendReadyCheck(CFMRecipient* precipient, float secondsLeft);
  void                  SendMatchCountdown(CFMRecipient* precipient);
  void                  SendReady(CFMRecipient* precipient, ShipID shipID);
  void                  PlacePicks(const std::vector<CFSPlayer*>& players, CFSPlayer* pfsStays);
  std::vector<struct TeamPlanPlayer> PlanPicks(const std::vector<CFSPlayer*>& all, CFSPlayer* pfsStays, const MissionParams& mp, const char* rgfOpen,
                                               int rankThreshold);
  void                  CloseEmptyTeams();
  void                  GiveWaitingRoomMoney(CFSPlayer* pfsPlayer);
  bool                  CanRestart();
  bool                  HasEnoughWaiting(int* pcWaiting, int* pcNeeded);
  void                  UpdateAutoStart(Time timeNow);
  void                  SendAutoStart(CFMRecipient* precipient, float secondsLeft);
  void                  LogTechnology();
  void                  LogRules();
  void                  LogPlaytestMatch();
  void                  ClearPlayersAndDrones();
  void                  CheckForSideAllReady(IsideIGC * pside);
  void                  SetReady(SideID iSide, bool fReady);
  void                  AddJoinRequest(CFSPlayer * pfsPlayer, IsideIGC * pside);
  void                  CreateDPGroups(IclusterIGC * pcluster);
  bool                  m_bKeepClosedTeamsBases = false;
  void                  SendLobbyMissionInfo(CFSPlayer * pfsPlayer);
  void                  SendClusterInfo(CFSPlayer * pfsBot);
  void                  SendMissionInfo(CFSPlayer * pfsPlayer, IsideIGC* pside);
  void                  DoPayday(void);
  void                  DoPayday(IsideIGC*  pside, Money timedShare = 0); // timedShare is the most that can be held back from anyone
  void                  NotifyPlayerBoot(CFSPlayer * pfsPlayer, IsideIGC * pSide);
  void                  Vacate();

  static ListFSMission  s_list;
  static int            s_iMissionID;
  FMD_S_MISSIONDEF      m_misdef;           // cached and maintained for easily delivery on demand
  ImissionIGC *         m_pMission;         // gateway to everything that is IGC in THIS mission

  Time                  m_timeNextPayday;

  int                   m_rgMoney[c_cSidesMax];
  TRef<IsideIGC>        m_psideWon;         // set when a side won--not acted upon until out of igc updates
  const char*           m_pszReason;

  IMissionSite *        m_psiteMission;
  ListJoinReq           m_listJoinReq;

  IIgcSite*             m_psiteIGC;

  std::vector<CFSSide*> m_pFSSides;  // choosing vector for O(1) access by index
  std::vector<CFSCluster*> m_pFSClusters;  // choosing vector for O(1) access by index
  CFMGroup *            m_pgrpSidesReal; // includes all sides EXCEPT the lobby side
  CFMGroup *            m_pgrpMission;   // includes everyone in this mission, including lobby side
  Time                  m_timeLastLobbyMissionInfo;
  bool                  m_fLobbyDirty;
  bool                  m_bShouldDelete;

  static constexpr float c_secondsAwaitingCreator = 120.0f;
  bool                  m_bAwaitingCreator = false;     // see AwaitCreator. It is over once m_bHadPlayer is set
  Time                  m_timeAwaitingCreator;

  SYSTEMTIME            m_stStartTime; // in UTC not PST

  DWORD                 m_nFrame;

  OldPlayerList         m_oldPlayers;

  int                   m_nInvitationListID; 
  ZString               m_strDetailsFiles;

  BallotList            m_ballots;

  // Stuff for fsmon:
  float                 m_flGameDuration;

  ZString               m_strStoryText;

  bool                  m_bDraw;
  bool                  m_bRestartRequested = false;
  GameSetup             m_setup;                 // only means something in a waiting room
  bool                  m_bWaitingRoomGame = false; // it had a waiting room, so each match is followed by a new one
  bool                  m_bEmptied = false;      // the server's own game: everyone has left since its last waiting room opened
  MissionParams         m_misparmsRoom;          // what the first waiting room was played with, for the later ones
  bool                  m_bHadPlayer = false;
  ShipID                m_shipidCreator = NA;    // the first player to join a game that a player created, while they stay in it
  ShipID                m_shipidOwner = NA;      // see IsOwnedByPlayer
  ShipID                m_rgshipidCommanders[c_cSidesMax]; // who volunteered for each team of the match, see ResetCommanders
  std::vector<ShipID>   m_declined;              // who would rather not command
  std::vector<TeamPick> m_picks;
  bool                  m_rgfPickAutoAccept[c_cSidesMax]; // false if the commander of that team accepts each player
  bool                  m_bAutoStarting = false; // a waiting room's countdown is running, until m_timeAutoStart
  Time                  m_timeAutoStart;
  ZString               m_strAutoBlockers;       // what keeps it from beginning although there are enough players, worked out once a second
  Time                  m_timeAutoBlockers = 0;
  bool                  m_bRefusalTold = false;  // to everyone, at m_timeRefusalTold (RefuseStart)
  Time                  m_timeRefusalTold = 0;
  bool                  m_bReadyCheck = false;   // everyone in a waiting room is asked if they are ready, until m_timeReadyCheck
  bool                  m_bStartPressed = false; // by the owner, so this one starts with however many are ready
  Time                  m_timeReadyCheck;
  std::vector<ShipID>   m_readyPlayers;          // who said so in this ready check
  std::vector<ShipID>   m_missedReady;           // who didn't in the last one, if it was called off
  ShipID                m_shipidUnsaved = NA;    // the owner, while they have changes in Game setup that we don't have
  bool                  m_bAskedToSave = false;  // in this ready check, and it waits for that until m_timeSave
  Time                  m_timeSave;
  bool                  m_bMatchCountdown = false; // the ready check is done, and the match starts at m_timeMatch
  Time                  m_timeMatch;
  int                   m_cReadyCountdown = 0;   // how many were ready when it last looked at the teams
  Time                  m_timeCashMagnets = 0;   // when they last pulled
  SectorLooks           m_looks;                 // what each team knows of the sectors, and who looks at which one
  unsigned int          m_cPodCalls = 0;         // calls for help from pods so far

  // The playtest numbers in the log, see LogPlaytestMatch
  int                   m_cWaitingJoined = 0;
  int                   m_cWaitingLeft = 0;
  bool                  m_bRealMatch = false;    // a match that isn't a waiting room is running
  Time                  m_timeMatchStarted;
  Money                 m_rgPlaytestCash[c_cSidesMax][c_pcMax] = {};
};

#endif 
