/*-------------------------------------------------------------------------
  mission.h
  
  Per mission stuff on lobby side
  
  Owner: 
  
  Copyright 1986-2000 Microsoft Corporation, All Rights Reserved
 *-----------------------------------------------------------------------*/

#ifndef _MISSION_H_
#define _MISSION_H_

#include "messagesall.h"

class CFLServer;
class CFLClient;

class CFLMission : public IObject
{
public:
  CFLMission(CFLServer * pServer, CFLClient * pClientCreator);
  ~CFLMission();
  bool IsValidThisPtr() // this
  {
    bool fValid = this && 
                  !IsBadReadPtr(this, sizeof(*this)) &&
                  IMPLIES(m_plmi, (!IsBadReadPtr(m_plmi, sizeof(m_plmi)) && !IsBadReadPtr(m_plmi, sizeof(m_plmi->cbmsg)))) &&
                   (c_dwID == m_dwID);
    // this should only be false if a hacked client or timing issue
    return fValid;
  }

  // The number that servers and players use for this game: random, and only good for looking it up in s_missions
  DWORD GetCookie()
  {
    return m_dwCookie;
  }
  FMD_LS_LOBBYMISSIONINFO * GetMissionInfo()
  {
    return m_plmi;
  }

  CFLServer * GetServer()
  {
    return m_pServer;
  }

  void SetLobbyInfo(FMD_LS_LOBBYMISSIONINFO * plmi);

  int GetPlayerCount()
  {
    return m_cPlayers;
  }

  void AddPlayer();

  void RemovePlayer();

  CFMConnection * GetCreator(); // NULL if there is none, or they have left

  void NotifyCreator();

  static CFLMission * FromCookie(DWORD dwCookie); // NULL if there is no such game (any more)
  static CFLMission * FromCookie(DWORD dwCookie, const CFLServer * pServer); // and NULL if it's another server's

  
private:
  static const DWORD c_dwID;
  static std::map<DWORD, CFLMission*> s_missions; // every game, by its cookie
  static DWORD NewCookie();
  const DWORD               m_dwCookie;
  FMD_LS_LOBBYMISSIONINFO * m_plmi;
  CFLServer *               m_pServer;
  DWORD                     m_idCreator; // their connection, to notify them when the game is ready to go. 0 if there is none
  bool                      m_fNotifiedCreator;
  DWORD                     m_dwID;
  int                       m_cPlayers;
};

typedef TList<CFLMission*> MissionList;

#endif

