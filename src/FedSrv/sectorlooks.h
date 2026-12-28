/*-------------------------------------------------------------------------
 * sectorlooks.h
 *
 * What the players of a match see of the sectors that they aren't in: who looks at which sector, where each team has radar, the marks of
 * ships that slipped out of a team's sight, and "look here". The rules are in ..\Inc\sectorlook.h.
 *
 * To look at a sector isn't to be in it: such a player isn't in the sector's groups (fscluster.h), and only gets what their team sees.
 *-----------------------------------------------------------------------*/

#include "sectorlook.h"

class CFSMission;
class CFSPlayer;

// The sector that a player looks at. Kept in CFSPlayer.
struct SectorLook
{
  SectorID      sectorID  = NA;
  unsigned char request   = 0;
  bool          bAnswered = false; // until then it waits for its turn, see c_cLookMost
  DWORD         number    = 0;    // of the last S_LOOK_SHIPS
  std::set<ShipID> ships;         // and the ships in it
};

// What a team remembers of a ship
struct ShipSight
{
  SectorID      sectorID = NA;
  SideID        sideID   = NA;
  HullID        hullID   = NA;
  Vector        position = Vector(0.0f, 0.0f, 0.0f);
  Time          time;
};

// Whether an order of that player may name this target, see OrderTargetFacts
bool MayOrderTo(IshipIGC* pshipPlayer, ImodelIGC* ptarget);

class SectorLooks
{
public:
  // A new match: nobody has seen anything yet, and nobody looks at a sector
  void  Clear(CFSMission* pfsMission);

  // Call it every frame of a match. It does its work a few times a second.
  void  Update(CFSMission* pfsMission, Time timeNow);

  // A ship is about to dock or was destroyed. Call it while GetSideVisibility still says who sees it.
  void  ShipLeaves(IshipIGC* pship);

  // What a player who joins a team has missed, or a whole team. Goes to the default recipient.
  void  QueueTeamSight(SideID sideID);

  // A ship fires missiles, and this message tells the players in its sector. It goes to those who only look there as well, if their team
  // sees the ship and what it fires at.
  void  SendMissiles(IshipIGC* pship, ImodelIGC* ptarget, const FEDMESSAGE* pfm);

  // What players ask for
  void  Look(CFSPlayer* pfsPlayer, SectorID sectorID, unsigned char request);
  void  AskForProbe(CFSPlayer* pfsPlayer, SectorID sectorID);
  void  LookHere(CFSPlayer* pfsPlayer, SectorID sectorID, const Vector& position);

private:
  typedef LostShips<ShipSight> TeamLostShips;

  struct TeamSector
  {
    bool bRadar   = false;
    bool bVisited = false;
  };

  void  UpdateLostShips(ImissionIGC* pmission, IsideIGC* pside, Time timeNow);
  void  UpdateRadar(ImissionIGC* pmission, IsideIGC* pside);
  void  SendLook(CFSPlayer* pfsPlayer, bool bThings);
  void  QueueMark(const TeamLostShips::Mark& mark);
  void  QueueRadar(SectorID sectorID, const TeamSector& sector);

  TeamLostShips                   m_rgLost[c_cSidesMax];
  std::map<SectorID, TeamSector>  m_rgSectors[c_cSidesMax];
  bool                            m_bUpdated = false;
  DWORD                           m_msUpdated = 0;
  DWORD                           m_msThings = 0;
};
