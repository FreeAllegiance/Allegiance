/*-------------------------------------------------------------------------
 * FSShip.h
 * 
 * Declaration of FedSrv ships class (CFSShip) and derivatives for players and drones
 * 
 * Owner: 
 * 
 * Copyright 1986-1998 Microsoft Corporation, All Rights Reserved
 *-----------------------------------------------------------------------*/
#ifndef _FSSHIP_H_
#define _FSSHIP_H_


#define GETFSSHIP(pship) ((CFSShip *) (pship)->GetPrivateData())
#define ISPLAYER(pship) (GETFSSHIP(pship)->IsPlayer())

typedef TLargeBitMask<c_cPlayersMax + c_cDronesMax> ShipDirtyMask;

class CFSMission;
class CFSPlayer;
class CFSDrone;
class CAdminUser; 

const short c_chatBudgetMax = 100;
const short c_chatBudgetCost = 20;

//Never more than 20 parts (actually 19 plus room to grow)
//    4 guns
//    4 turrets
//    missile, shield, booster, chaff, dispenser, cloak
//    5 cargo
const int   c_cbLoadout = sizeof(ShipLoadout) + 20 * sizeof(ExpandedPartData);

/* CFSShip
This is the common object for players and drones
Inherited classes must call Init during construction
*/
// All the cash a player has: in hand, and what their ship and its parts would refund of each kind.
struct PlayerCash
{
  Money normal;
  Money normalInShip;
  Money bonus;
  Money bonusInShip;
};

class CFSShip // abstract base class
{
public:
  Money GetMoney()            {return m_money;} // move this to Iship
  void  SetMoney(Money money) {assert(money >= 0); m_money = money; m_moneyKeptLoot = std::min(m_moneyKeptLoot, money);}

  // How much of GetMoney is looted cash that this player chose to keep. Other money is spent before it. Getting a ship's price
  // back doesn't make it loot again.
  Money GetKeptLoot() const   {return m_moneyKeptLoot;}
  void  SetKeptLoot(Money money) {assert(money >= 0); m_moneyKeptLoot = std::min(money, m_money);}    // after SetMoney

  void  AddKill()
  {
    m_pShip->AddKill();
    m_plrscore.AddKill();
  }

  void  AddDeath()
  {
    m_pShip->AddDeath();
    m_plrscore.AddDeath();
  }
  void  AddEjection()
  {
    m_pShip->AddEjection();
    m_plrscore.AddEjection();
  }

  bool  GetHasUpdate(void) const { return m_bHasUpdate; }
  void  SetHasUpdate(void)       { m_bHasUpdate = true; }
  void  ClearHasUpdate(void)     { m_bHasUpdate = false; }

  float GetDeviation(void) const { return m_deviation; }
  void  SetDeviation(float f)    { m_deviation = f;    }

  bool IsPlayer() {return m_fIsPlayer;}

  CFSPlayer * GetPlayer()
  {
    assert(IsPlayer());
    return (CFSPlayer *) this;
  }

  CFSDrone * GetDrone()
  {
    assert(!IsPlayer());
    return (CFSDrone *) this;
  }

  IshipIGC *  GetIGCShip() const  {return m_pShip;}
  ShipID      GetShipID()   {return m_pShip->GetObjectID();}

  // These are also on the IGC ship, but I'm not sure whether we'll be 
  // able to guarantee that we always have an IGC ship.
  // This is the cluster the USER is in, not their IGC ship.
  IclusterIGC * GetCluster()
  {
    IstationIGC * pstation = m_pShip->GetStation();
    return pstation ? pstation->GetCluster() : m_pShip->GetCluster();
  }
  IsideIGC*     GetSide()               {return m_pShip->GetSide();}
  virtual void  SetSide(CFSMission * pfsMission, IsideIGC * pside);
  IstationIGC * GetStation()            {return m_pShip->GetStation();}
  const char *  GetName()               {return m_pShip->GetName();}
  void			SetName(char * szName)  { m_pShip->SetName(szName); }

  static CFSShip * GetShipFromID(ShipID shipID)  
  {
    return shipID < c_cShipsMax && shipID >= 0 ? m_rgpfsShip[shipID] : NULL; // the number can come from a message
  }
  void          AnnounceExit(IclusterIGC* pclusterOld, ShipDeleteReason sdr);

  void          ShipStatusSpotted(IsideIGC* pside);
  void          ShipStatusExit(void);
  void          ShipStatusHidden(IsideIGC* pside);
  void          ShipStatusHullChange(IhullTypeIGC*    pht);
  void          ShipStatusDocked(IstationIGC*   pstation);
  void          ShipStatusLaunched(void);
  void          ShipStatusStart(IstationIGC*   pstation);
  void          ShipStatusRestart(IstationIGC*   pstation);
  void          ShipStatusWarped(IwarpIGC*   pwarp);
  void          ShipStatusRecalculate(void);

  ShipStatus*   GetShipStatus(SideID    sid)
  {
    assert (sid >= 0);
    assert (sid < c_cSidesMax);

    return &(m_rgShipStatus[sid]);
  }

  ShipStatus*   GetOldShipStatus(SideID    sid)
  {
    assert (sid >= 0);
    assert (sid < c_cSidesMax);

    return &(m_rgOldShipStatus[sid]);
  }

  //void          ShipLoadoutChange(LoadoutChange lc);
  void          QueueLoadoutChange(bool bForce = false);
  virtual void  Launch(IstationIGC* pstation);
  void          LaunchBy(IstationIGC* pstation, int door);

  /*
  virtual bool  UpdateIsValid() = 0;
  virtual void  GetHeavyShipUpdate(HeavyShipUpdate * phsu) = 0; 
  virtual void  GetLightShipUpdate(LightShipUpdate * plsu) = 0;
  */

  virtual void  Dock(IstationIGC * pstation) = 0;
  CFSMission *  GetMission()            {return m_pfsMission;}
  void          HitWarp(IwarpIGC * pwarp);
  void          CaptureStation(IstationIGC * pstation);

  virtual void  Reset(bool bFull);

  void          SetTreasureData(ObjectID oid, short amount, Money bonusPaid)
  {
      assert (m_oidTreasure == NA);
      m_oidTreasure = oid;
      m_amountTreasure = amount;
      m_bonusPaidTreasure = bonusPaid;
  }

  void          SetTreasureObjectID(TreasureID oid)
  {
      m_oidTreasure = oid;
  }

  ObjectID      GetTreasureObjectID(void) const
  {
      return m_oidTreasure;
  }

  short         GetTreasureAmount(void) const
  {
      return m_amountTreasure;
  }

  Money         GetTreasureBonusPaid(void) const
  {
      return m_bonusPaidTreasure;
  }
  virtual void    SetCluster(IclusterIGC * pcluster, bool bViewOnly = false);

  PlayerScoreObject*    GetPlayerScoreObject(void)
  {
      return &m_plrscore;
  }

  void                  SetPlayerScoreObject(PlayerScoreObject* pplrscore)
  {
      if (pplrscore)
          m_plrscore = *pplrscore;
      else
          m_plrscore.Reset(true);
  }

    bool                OkToWarp(void) const
    {
        return m_warpState == warpReady;
    }

    void                SetWarpState(void)
    {
        m_warpState = warpNoUpdate;
    }

    void                ResetWarpState(void)
    {
        m_warpState = warpReady;
    }

    //What a drone last said about a marked-dangerous sector on its route, so that it says
    //it once per order rather than at every aleph. Cleared when its route no longer has
    //anything to do with a marked sector, so a fresh mark is announced again.
    enum                DangerRouteNotice
    {
        drnNone,
        drnRerouted,        //Its route avoids a marked sector it would otherwise have crossed
        drnForced           //There is no way round: its route crosses a marked sector
    };

    bool                SetDangerRouteNotice(DangerRouteNotice drn, ImodelIGC* pmodelPlan, IclusterIGC* pcluster)
    {
        //Returns whether this is news. Keyed on IDs, not pointers: the plan target can be a
        //buoy that is gone by the time the next one is made.
        ObjectType  otPlan  = pmodelPlan ? pmodelPlan->GetObjectType() : NA;
        ObjectID    oidPlan = pmodelPlan ? pmodelPlan->GetObjectID()   : NA;
        SectorID    sid     = pcluster   ? pcluster->GetObjectID()     : NA;

        if ((drn == m_drnLast) && (otPlan == m_otDangerPlan) && (oidPlan == m_oidDangerPlan) && (sid == m_sidDanger))
            return false;

        m_drnLast       = drn;
        m_otDangerPlan  = otPlan;
        m_oidDangerPlan = oidPlan;
        m_sidDanger     = sid;

        return drn != drnNone;
    }

protected:
  // can't instantiate this class. Must use inherited classes
  CFSShip(TRef<IshipIGC> pShip, bool fIsPlayer);
  ~CFSShip();

  enum                  WarpState
  { warpNoUpdate,
    warpWaiting,
    warpReady
  }                     m_warpState;
  Time                  m_timeNextWarp;

private:
  PlayerScoreObject     m_plrscore; 
  ShipStatus            m_rgShipStatus[c_cSidesMax];
  ShipStatus            m_rgOldShipStatus[c_cSidesMax];
  CFSMission *          m_pfsMission;


  TRef<IshipIGC>        m_pShip;        // must NOT be null;
  Money                 m_money;
  Money                 m_moneyKeptLoot = 0;
  bool                  m_fIsPlayer;    // T => CFSPlayer, F => CFSDrone
  static ShipID         m_shipidNext;   // next ship id to use
  static int            m_cShips;
  static CFSShip*       m_rgpfsShip[c_cShipsMax]; // indexed for O(1) lookup by ShipID 

  ObjectID              m_oidTreasure;
  short                 m_amountTreasure;
  Money                 m_bonusPaidTreasure = 0;

  bool                  m_bHasUpdate;
  float                 m_deviation;

  DangerRouteNotice     m_drnLast       = drnNone;
  ObjectType            m_otDangerPlan  = NA;
  ObjectID              m_oidDangerPlan = NA;
  SectorID              m_sidDanger     = NA;

  friend   void FedSrvSiteBase::ChangeCluster(IshipIGC* pship,
                                          IclusterIGC* pclusterOld,
                                          IclusterIGC* pclusterNew);

  friend HRESULT FedSrvSiteBase::OnAppMessage(FedMessaging * pthis, CFMConnection & cnxn, FEDMESSAGE * pfm);
};

const unsigned char c_ucNone                 = 0;
const unsigned char c_ucShipUpdate           = 1;
const unsigned char c_ucActiveTurretUpdate   = 2;
const unsigned char c_ucInactiveTurretUpdate = 3;

// Cash in space that anyone can pick up for 60 s (FedSrv.CPP)
ItreasureIGC* CreateCash(Time now, IshipIGC* pship, short amount, CashSource source, const Vector& position, float dv);

class CFSPlayer : 
  public CFSShip,
  public CAdminSponsor<CAdminUser>
{
public:
  CFSPlayer(CFMConnection * pcnxn, int characterId, const char * szCDKey,
            TRef<IshipIGC> pShip, bool fCanCheat, CSteamID &steamID); // BT - STEAM
  virtual ~CFSPlayer();
  CFMGroup *      GetGroup() {return m_pgrp;}
  virtual void    Launch(IstationIGC* pstation);
  void            SetLaunchDoor(int door) { m_door = door; }    // for the next launch only, or c_nextDoor

  virtual void    Dock(IstationIGC * pstation);

  // BT - STEAM
  inline CSteamAchievements * GetSteamAchievements() {
	  return &m_pSteamAchievements;
  };

  // these are for ship updates only
  static DWORD    GetMaxLatency()     {return m_latencyMax;}
  static DWORD    GetAverageLatency() {return m_cUpdates ? m_latencyTotal / m_cUpdates : 0;}
  static void     ResetLatency()
  {
    m_cUpdates      = 0; 
    m_latencyMax    = 0;
    m_latencyTotal  = 0;
  }

  unsigned char     GetLastUpdate(void) const
  {
      return m_ucLastUpdate;
  }

  //imago 7/22/09 ALLY ff pvp
  void  SetLastDamageReport(Time t)
  {
    m_timeLastDamageReport = t;
  }

  Time  GetLastDamageReport(void) const
  {
    return m_timeLastDamageReport;
  }
  //

  void              ResetLastUpdate(void)
  {
      m_ucLastUpdate = c_ucNone;
  }
  void                          SetShipUpdate(const ClientShipUpdate& su);
  const ClientShipUpdate&       GetShipUpdate(void) const { return m_su; }

  void                              SetActiveTurretUpdate(const ClientActiveTurretUpdate& atu);
  const ClientActiveTurretUpdate&   GetActiveTurretUpdate(void) const { return m_atu; }

  void              SetInactiveTurretUpdate(void);

  bool            GetReady()            
  {
    return m_fReady;
  }
  void            SetReady(bool fReady);
  void            UnreadyNoSide(void) 
  { 
    assert(GetSide() == NULL); 
    m_fReady = false; 
  }
  bool            IsMissionOwner();
  Cookie          GetCookie()           
  {
    return m_cookie;
  }
  Cookie          NewCookie()           
  {
    ResetLastUpdate();
    return ++m_cookie;
  }
  int             GetCharacterID()      
  {
    return m_characterId;
  }
  const char*     GetCDKey() 
  { 
    return m_strCDKey; 
  }

  const bool IsBot()
  {
	  return strcmp(GetCDKey(), g.szBotAuthenticationGuid) == 0;
  }

  virtual void    SetSide(CFSMission * pmission, IsideIGC * pside);
  bool            CanCheat()            
  {
    return m_fCanCheat;
  }

  CFSPlayer*      GetAutoDonate(void) const
  {
    IshipIGC*   pship = GetIGCShip()->GetAutoDonate();

    return pship ? ((CFSShip*)(pship->GetPrivateData()))->GetPlayer()
                 : NULL;
  }

  void            SetAutoDonate(CFSPlayer* pplayer, Money amount, bool bSend = true);

  CFMConnection * GetConnection() 
  {
    return m_pcnxn;
  }
  static CFSPlayer * GetPlayerFromConnection(CFMConnection & cnxn) 
  {
    return (CFSPlayer *)cnxn.GetPrivateData();
  }
  void            SetDPGroup(CFSCluster*  pfsCluster, bool bFlying);

  // The sector that they look at without being there, see sectorlooks.h
  SectorLook &    GetSectorLook()     {return m_sectorLook;}
  AskLimit &      GetLookLimit()      {return m_limitLook;}
  AskLimit &      GetAskProbeLimit()  {return m_limitAskProbe;}
  AskLimit &      GetLookHereLimit()  {return m_limitLookHere;}

  // When they last called for help from a pod, see podcalls.h
  bool            HasCalledFromPod() const     {return m_bPodCall;}
  Time            GetPodCallTime() const       {return m_timePodCall;}
  void            SetPodCallTime(Time time)    {m_timePodCall = time; m_bPodCall = true;}

  virtual void    SetCluster(IclusterIGC * pcluster, bool bViewOnly = false);

  PersistPlayerScoreObjectList * GetPersistPlayerScoreObjectList()
  {
      return &m_perplrscoreList;
  }

  PersistPlayerScoreObject * GetPersistPlayerScore(CivID civID)
  {
    PersistPlayerScoreObjectLink * pl;
    for (pl = m_perplrscoreList.first(); pl; pl = pl->next())
      if (pl->data()->GetCivID() == civID)
        return pl->data();

    // Somebody's asking for a civ we don't have, so let's add it.
    PersistPlayerScoreObject * pperplrsco = new PersistPlayerScoreObject;
    pperplrsco->SetCivID(civID);
    m_perplrscoreList.last(pperplrsco);
    return pperplrsco;
  }

  SquadMembershipList * GetSquadMembershipList()
  {
      return &m_pSquadMembershipList;
  }
  bool GetIsMemberOfSquad(SquadID squadID);
  bool GetCanLeadSquad(SquadID squadID);
  SquadID GetPreferredSquadToLead();

  // Whether they are in this sector, or were in it right before the one they are in now
  bool  WasJustInSector(SectorID sectorID) const
  {
      return sectorID != NA && (sectorID == m_sectorNow || sectorID == m_sectorBefore);
  }

  void  SetLifepod(IclusterIGC* pcluster, const Vector& position)
  {
      m_pclusterLifepod = pcluster;
      m_positionLifepod = position;
  }

  IclusterIGC*  GetLifepodCluster(void) const
  {
      return m_pclusterLifepod;
  }

  const Vector& GetLifepodPosition(void) const
  {
      return m_positionLifepod;
  }

  unsigned char GetBannedSideMask(void) const
  {
      return m_bannedSideMask;
  }
  void          SetBannedSideMask(unsigned char bsm)
  {
      m_bannedSideMask = bsm;
  }
  void          OrBannedSideMask(unsigned char bsm)
  {
      m_bannedSideMask |= bsm;
  }

  // mdvalley: functions to set/retrieve last side flown for
  SideID GetLastSide(void) const
  {
	  return m_lastSide;
  }
  void SetLastSide(SideID side)
  {
	  m_lastSide = side;
  }
/*  void ClearLastSide(void)	// don't really need this one, come to think of it
  {
	  m_lastSide = SIDE_TEAMLOBBY;	// SetLastSide(SIDE_TEAMLOBBY) works just as well.
  }
*/
  virtual void  Reset(bool  bFull)
  {
    m_chatBudget = c_chatBudgetMax;
    m_sectorLook = SectorLook();
    SetDPGroup(NULL, false);
    if (bFull)
	{
        SetBannedSideMask(0);
		// mdvalley: Clear out the last side, too
		SetLastSide(SIDE_TEAMLOBBY);
	}
    GetPlayerScoreObject()->Disconnect(g.timeNow);
    GetPlayerScoreObject()->Reset(bFull);
    CFSShip::Reset(bFull);
  }

  void             IncrementChatBudget(void)
  {
      if (m_chatBudget < c_chatBudgetMax)
          m_chatBudget++;
  }

  bool              DecrementChatBudget(bool bPay)
  {
      bool  bSend;

      if (bPay)
      {
          bSend = m_chatBudget >= c_chatBudgetCost;

          m_chatBudget -= c_chatBudgetCost;
          if (m_chatBudget < -c_chatBudgetCost)
              m_chatBudget = -c_chatBudgetCost;
      }
      else
          bSend = m_chatBudget >= 0;

      return bSend;
  }

  void  ForceLoadoutChange(void);

  // Whether a carrier may fill it up for nothing. By its type, as one that costs money is worth $0 once it is used up.
  static bool IsFreePart(IpartIGC* ppart)
  {
      return ppart->GetPrice() == 0 && !(IlauncherIGC::IsLauncher(ppart->GetObjectType()) && ppart->GetPartType()->GetPrice() > 0);
  }

  void  SaveDesiredLoadout(void)
  {
      {
          IpartIGC* ppart = GetIGCShip()->GetMountedPart(ET_Magazine, 0);
          m_ptDesiredLoadout[0] = (ppart && IsFreePart(ppart)) ? ppart->GetPartType() : NULL;
      }
      {
          IpartIGC* ppart = GetIGCShip()->GetMountedPart(ET_Dispenser, 0);
          m_ptDesiredLoadout[1] = (ppart && IsFreePart(ppart)) ? ppart->GetPartType() : NULL;
      }
      {
          IpartIGC* ppart = GetIGCShip()->GetMountedPart(ET_ChaffLauncher, 0);
          m_ptDesiredLoadout[2] = (ppart && IsFreePart(ppart)) ? ppart->GetPartType() : NULL;
      }
      for (Mount i = 0; (i < c_maxCargo); i++)
      {
          IpartIGC* ppart = GetIGCShip()->GetMountedPart(NA, -1 - i);
          m_ptDesiredLoadout[i + 3] = (ppart &&
                                       IsFreePart(ppart) &&
                                       (IlauncherIGC::IsLauncher(ppart->GetObjectType())))
                                      ? ppart->GetPartType()
                                      : NULL;
      }
  }

  IpartTypeIGC**  GetDesiredLoadout(void)
  {
      return m_ptDesiredLoadout;
  }

  /* pkk May 6th: Disabled bandwidth patch
  // w0dk4 Bandwidth Patch
  unsigned int	GetBandwidth() {return m_nBandwidth; };
  void			SetBandwidth(unsigned int iBandwidth)
  {
	  if (iBandwidth >= 2 && iBandwidth <= 32) {
		  m_nBandwidth = iBandwidth;
		  if(m_nBandwidth > g.cMaxBandwidth && g.cMaxBandwidth >= 2)
			m_nBandwidth = g.cMaxBandwidth;
	  } else
		m_nBandwidth = 2;	  
  }*/

// w0dk4  allow more time when joining
bool			GetJustJoined() {return b_JustJoined; };
void			SetJustJoined(bool b_joined) {b_JustJoined = b_joined; };

// What this player dropped when podded and hasn't paid for yet. It comes out of their next shares of the timed payday.
Money			GetMoneyOwed() const {return m_moneyOwed;}
void			SetMoneyOwed(Money money) {assert(money >= 0); m_moneyOwed = money;}
void			LoseMoneyOwed(const char* szWhy);		// nobody pays it any more. What was dropped stays where it is

// Cash aboard this player's ship (IshipIGC::GetCash). Only the player is told about it.
bool			PickUpCash(ItreasureIGC* ptreasure);		// returns false if it stays in space
void			ThrowOutCash(int slot);
void			DropAllCash(Time now, const Vector& position, Money shareDropped);	// each piece separately, as the ship is lost. Tells the player the total, with their share of the payday that was dropped already
void			BankCash(IstationIGC* pstation);
void			SetContributesLoot(bool bContribute);	// whether BankCash gives it to the commander
void			LoseCash(const char* szWhy);
void			MakeRoomForPart(Mount mount);			// the client may put a part where cash has just gone

// Bonus cash is personal. It buys this player's own ships and parts, which remember how much of their price it paid
// (IpartIGC::GetBonusPaid, IshipIGC::GetHullBonusPaid), and comes back as bonus cash. It is never part of GetMoney, which is all
// that donating, research and constructors can take from.
Money			GetBonusMoney() const {return m_moneyBonus;}
void			SetBonusMoney(Money money, bool bSend = true);  // also tells the player, if it changed
PlayerCash		GetCash();
void			LogBonusCash(const char* szWhat, const PlayerCash& before, const PlayerCash& after);

// Gives back what the ship and its parts cost, each the way it was paid. The caller takes them away.
// Returns the normal money, which the rest of the team still has to hear about.
Money			RefundShip(const char* szWhy);

// Changes the ship to what the loadout asks for. What stays keeps how it was paid. The rest is refunded, and then what is
// new is paid, with bonus cash first. Returns false if they can't afford it; nothing in the ship is worth normal money then.
bool			BuyShipLoadout(short cbLoadout, const ShipLoadout* ploadout, bool* pbBoughtEverything);

// See pilotupgrades.h
bool			HasPilotUpgrade(PilotUpgradeID puid) const {return m_upgrades.Has(puid);}
const PilotUpgrades&	GetPilotUpgrades() const {return m_upgrades;}

// Only in base, in a match. Tells the player whether it worked.
bool			BuyPilotUpgrade(const char* szName);
void			PilotUpgradesShipLost(bool bKilled, bool bWasInPod);	// not killed means podded
void			ClearPilotUpgrades(const char* szWhy);	// and the bonus cash and kept loot that could buy them

private:
	CSteamAchievements	m_pSteamAchievements; // BT - STEAM
  IpartTypeIGC*     m_ptDesiredLoadout[c_maxCargo + 3];

  bool              RemoveFromSide(bool fSendSideChange);

  // mdvalley: Track side last flown for
  SideID			m_lastSide;

  unsigned char     m_bannedSideMask;
  short             m_chatBudget;


  PersistPlayerScoreObjectList m_perplrscoreList;
  SquadMembershipList m_pSquadMembershipList;

  CFSCluster*               m_pfsClusterFlying;
  SectorLook                m_sectorLook;
  AskLimit                  m_limitLook = AskLimit(c_cLookMost, c_msLookLimit);
  AskLimit                  m_limitAskProbe = AskLimit(c_cAskProbeMost, c_msAskProbeLimit);
  AskLimit                  m_limitLookHere = AskLimit(c_cLookHereMost, c_msLookHereLimit);
  Time                      m_timePodCall;
  bool                      m_bPodCall = false;

  unsigned char             m_ucLastUpdate;
  ClientActiveTurretUpdate  m_atu;
  ClientShipUpdate          m_su;
  Time                      m_timeUpdate;
  Time						m_timeLastDamageReport; //imago 7/22/09 ally FF pvp
  Time                  m_dwStartTime;
  int                   m_characterId;  // character id in the database--constant over sessions
  CFMGroup *            m_pgrp;         // the *location* group I'm a member of--can only be one of:
                                        // everyone, flying(sector), or docked(sector)
  bool                  m_fInUse        : 1;
  bool                  m_fReady        : 1;
  bool                  m_fCanCheat     : 1;
  Cookie                m_cookie;
  static int            m_latencyTotal; // aggregate over all updates
  static int            m_cUpdates;
  static int            m_latencyMax;
  CFMConnection *       m_pcnxn;

  SectorID              m_sectorNow = NA;     // the last one they flew in, also while they are docked
  SectorID              m_sectorBefore = NA;
  IclusterIGC*          m_pclusterLifepod;
  Vector                m_positionLifepod;

  ZString               m_strCDKey;

  /* pkk May 6th: Disabled bandwidth patch
  // w0dk4
  unsigned int			m_nBandwidth;*/

  // w0dk4 allow more time when joining
  bool					b_JustJoined;

  Money                 m_moneyOwed = 0;
  Money                 m_moneyBonus = 0;
  PilotUpgrades         m_upgrades;

  // what was aboard from each CashSource
  struct CashTally {
    char    rgcFrom[c_cCashSources] = {};
    Money   rgAmountFrom[c_cCashSources] = {};
  };
  void                  SendCash(CashEvent event, Money amount, ShipID sidBanked = NA, const CashTally& tally = CashTally());
  void                  AddKillBonus(Money playerCash);     // as they dock with that much cash that players dropped
  bool                  m_bContributesLoot = true;
  int                   m_door = -1;                // the door of the base that they chose to leave by (SetLaunchDoor)
  TreasureID            m_treasureRefused = NA;     // the last cash there was no room for, to say so only once in a while
  Time                  m_timeRefused;

  friend   void FedSrvSiteBase::ChangeCluster(IshipIGC* pship,
                                          IclusterIGC* pclusterOld,
                                          IclusterIGC* pclusterNew);
  friend HRESULT FedSrvSiteBase::OnAppMessage(FedMessaging * pthis, CFMConnection & cnxn, FEDMESSAGE * pfm);
};


class CFSDrone : public CFSShip
{
public:
  CFSDrone(IshipIGC* pship);
  ~CFSDrone();

  virtual void Launch(IstationIGC* pstation);
  virtual void Dock(IstationIGC * pstation);

  void  SetLastDamageReport(Time t)
  {
    m_timeLastDamageReport = t;
  }

  Time  GetLastDamageReport(void) const
  {
    return m_timeLastDamageReport;
  }

  DroneTypeID   GetDroneTypeID(void) const
  {
    return m_dtid;
  }

  void          SetDroneTypeID(DroneTypeID  dtid)
  {
    m_dtid = dtid;
  }

private:
  Time              m_timeLastDamageReport;
  DroneTypeID       m_dtid;
  bool              m_fInUse        : 1;
  bool              m_fUpdateToggle; // a drone update is valid every other cycle;
  static char       m_rgfsDrone[];
  static int        m_cDrones;
  static int        m_ifsdNext; // next slot to use
};

#endif // _FSSHIP_H_
