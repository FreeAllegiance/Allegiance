/*-------------------------------------------------------------------------
  fslobby.cpp
  
  site for FedSrvLobbySite
  
  Owner: 
  
  Copyright 1986-2000 Microsoft Corporation, All Rights Reserved
 *-----------------------------------------------------------------------*/
#include "pch.h"
#include "FedSrv.H"

// The file of hashes comes from a web server, so a thread of its own waits for it and the games go on. It is saved under another
// name first: the last one stays in use until the new one is complete, and also if that never happens.
static volatile LONG s_cHashDownloads = 0; // one at work, and one waiting for it
static HANDLE        s_hmutexHashDownload = NULL;

static DWORD WINAPI HashDownloadThread(LPVOID pvUrl)
{
  char * szUrl = static_cast<char *>(pvUrl);
  WaitForSingleObject(s_hmutexHashDownload, INFINITE);

  if (IHTTPSession * pHTTPSession = CreateHTTPSession(NULL))
  {
    debugf("Downloading drm hash file...\n");
    const char * szFileList[] = { szUrl, "drm_hashes.new",  NULL };
    pHTTPSession->InitiateDownload(szFileList, "."); // . means current path

    const DWORD c_dwMostToWait = 60000;
    const DWORD dwStart = GetTickCount();
    bool fDone = false;
    while (!fDone && GetTickCount() - dwStart <= c_dwMostToWait)
    {
      fDone = !pHTTPSession->ContinueDownload();
      if (!fDone)
        Sleep(100);
    }
    const bool fComplete = fDone && !pHTTPSession->GetLastErrorMessage();
    delete pHTTPSession; // closes the file

    // a logon can be reading the last one at this moment
    bool fReplaced = false;
    for (int i = 0; fComplete && !fReplaced && i < 20; i++)
    {
      fReplaced = !!MoveFileExA("drm_hashes.new", "drm_hashes.txt", MOVEFILE_REPLACE_EXISTING);
      if (!fReplaced)
        Sleep(100);
    }
    debugf(fReplaced ? "The drm hash file is new\n" : "There is no new drm hash file, so the last one stays\n");
  }

  delete [] szUrl;
  InterlockedDecrement(&s_cHashDownloads); // before the next one starts, so that a message after that isn't left out
  ReleaseMutex(s_hmutexHashDownload);
  return 0;
}

static void StartHashDownload(const char * szUrl)
{
  if (!s_hmutexHashDownload)
    s_hmutexHashDownload = CreateMutex(NULL, FALSE, NULL);

  if (InterlockedIncrement(&s_cHashDownloads) > 2 || !s_hmutexHashDownload)
  {
    InterlockedDecrement(&s_cHashDownloads); // the one that waits gets the newest file anyway
    return;
  }

  char * szCopy = new char[strlen(szUrl) + 1];
  strcpy(szCopy, szUrl);
  DWORD dwThreadID;
  HANDLE hThread = CreateThread(NULL, 0, HashDownloadThread, szCopy, 0, &dwThreadID);
  if (hThread)
    CloseHandle(hThread); // it ends by itself
  else
  {
    delete [] szCopy;
    InterlockedDecrement(&s_cHashDownloads);
  }
}

HRESULT FedSrvLobbySite::OnAppMessage(FedMessaging * pthis, CFMConnection & cnxnFrom, FEDMESSAGE * pfm)
{
  HRESULT hr = S_OK;
  assert(&g.fmLobby == pthis);

  static CTempTimer timerOnAppMessage("in FedSrvLobbySite::OnAppMessage", .02f);
  timerOnAppMessage.Start();

  switch(pfm->fmid)
  {
	  // KGJV #114 - reactivate create mission
    //#if !defined(ALLSRV_STANDALONE)
      case FM_L_CREATE_MISSION_REQ:
      {
#if !defined(SRV_CHILD)
        CASTPFM(pfmCreateMissionReq, L, CREATE_MISSION_REQ, pfm);
        MissionParams mp;
		static_assert(sizeof(mp.strGameName) == c_cbNewGameName, "the lobby has to check for the same size");
		const char * szGameName = pfmCreateMissionReq->cbGameName
			? FM_VAR_TEXT(pfmCreateMissionReq, GameName, sizeof(mp.strGameName)) : "";
		const char * szIGCStaticFile = FM_VAR_TEXT(pfmCreateMissionReq, IGCStaticFile, sizeof(mp.szIGCStaticFile));
		if (!szGameName || !szIGCStaticFile)
		{
			debugf("Lobby sent a game without a usable name or core, ignoring message\n");
			break;
		}
		lstrcpy(mp.strGameName, szGameName);
		lstrcpy(mp.szIGCStaticFile, szIGCStaticFile);
        mp.bScoresCount = true; // BT - 9/17 - Scores always count. 
		mp.iMaxImbalance = 0x7ffe;// added
		// A test server can ask for large maps, where each team starts with two garrisons. The owner can still choose in Game setup.
		char szMapSize[8] = "";
		if (GetEnvironmentVariable("HELIUMRUN_LARGE_MAPS", szMapSize, sizeof(szMapSize)) == 1 && szMapSize[0] == '1')
			mp.iMapSize = 1;
        assert(!mp.Invalid());
#endif

		//Imago - give birth right here, feed it and off it goes...

#if defined(SRV_PARENT)
#error "A process for each game is gone: it put the game's name in a command line. Give the name to the new process in a safe way first."
#endif
	
#if !defined(SRV_CHILD)
#if !defined(SRV_PARENT)
		// pkk 2011-07-24 - Create games only with IGCs from cores.txt
		bool ValidCore = false;
		for ( int i = 0; i<g.cStaticCoreInfo; i++ )
		{
			if ( !lstrcmpi(mp.szIGCStaticFile, g.vStaticCoreInfo[i].cbIGCFile ) )
			{
				ValidCore = true;
				break; // quit loop
			}
		}
		if ( ValidCore == true )
		{
			//Imago - start the mission in this thread as usual 
			FedSrvSite * psiteFedSrv = new FedSrvSite();
			CFSMission * pfsMissionNew = new CFSMission(mp, "", psiteFedSrv, psiteFedSrv, NULL, NULL);
			pfsMissionNew->SetCookie(pfmCreateMissionReq->dwCookie);
			pfsMissionNew->AwaitCreator();
		}
		else
		{
			debugf("Lobby sent invalid core information %s, ignoring message\n", mp.szIGCStaticFile);
		}
		// pkk end
#endif
#endif
      } //Imago 6/22/08
      break;
    //#endif -- reactivate create mission

    case FM_L_NEW_MISSION_ACK:
    {
      CASTPFM(pfmNewMissionAck, L, NEW_MISSION_ACK, pfm);
      CFSMission * pfsm = CFSMission::GetMissionFromIGCMissionID(pfmNewMissionAck->dwIGCMissionID);
      if (pfsm)
      {
        pfsm->SetCookie(pfmNewMissionAck->dwCookie);
        // If we already have players (e.g. reconnect), tell the lobby who's in the game
        pthis->SetDefaultRecipient(pthis->GetServerConnection(), FM_GUARANTEED); // for a list that needs more than one packet
        const ShipListIGC * plistShip = pfsm->GetIGCMission()->GetShips();
        for (ShipLinkIGC * plinkShip = plistShip->first(); plinkShip; plinkShip = plinkShip->next())
        {
          IshipIGC * pShip = plinkShip->data();
          CFSShip * pfsShip = GETFSSHIP(pShip);
          if (pfsShip->IsPlayer() && !pShip->IsGhost())
          {
            CFSPlayer* pfsPlayer = pfsShip->GetPlayer();
            char szAddress[64] = "";
            g.fm.GetIPAddress(*pfsPlayer->GetConnection(), szAddress);
            BEGIN_PFM_CREATE(g.fmLobby, pfmPlayerJoined, S, PLAYER_JOINED)
              FM_VAR_PARM(pfsPlayer->GetName(), CB_ZTS)
              FM_VAR_PARM(pfsPlayer->GetCDKey(), CB_ZTS)
              FM_VAR_PARM(szAddress, CB_ZTS)
            END_PFM_CREATE
            pfmPlayerJoined->dwMissionCookie = pfsm->GetCookie();
          }
        }
        HRESULT hr = pthis->SendMessages(pthis->GetServerConnection(), FM_GUARANTEED, FM_FLUSH);
      }
    }
    break;

    case FM_L_TOKEN:
    {
      CASTPFM(pfmToken, L, TOKEN, pfm);
      const char * szToken = FM_VAR_TEXT(pfmToken, Token, sizeof(g.m_szToken));
      if (szToken)
        Strcpy(g.m_szToken, szToken);
    }
    break;
    
    case FM_L_REMOVE_PLAYER:
    {
      CASTPFM(pfmRemovePlayer, L, REMOVE_PLAYER, pfm);
      CFSMission * pfsMission = CFSMission::GetMission(pfmRemovePlayer->dwMissionCookie);
      const char* szCharacterName = FM_VAR_TEXT(pfmRemovePlayer, szCharacterName, c_cbName);
      const char* szMessageParam = FM_VAR_TEXT(pfmRemovePlayer, szMessageParam, 1024); // NULL if there is none
      if (!szCharacterName)
        break;
      
	  // BT - STEAM - enable a nice message to be displayed to the banned user.
	  QuitSideReason quitSideReason;

	  switch (pfmRemovePlayer->reason)
	  {
	  case RPR_duplicateCDKey:
		  quitSideReason = QSR_DuplicateCDKey;
		  break;

	  case RPR_bannedBySteam:
		  quitSideReason = QSR_BannedBySteam;
		  break;

	  default:
		  quitSideReason = QSR_DuplicateRemoteLogon;
		  break;
	  }

      // try to find the player in question
      if (!pfsMission)
      {        
        debugf("Asked to boot character %s from mission %x by lobby, "
          "but the mission was not found.\n", 
          szCharacterName, pfmRemovePlayer->dwMissionCookie);
      }
      else if (!pfsMission->RemovePlayerByName(szCharacterName, quitSideReason, szMessageParam))
      {
        debugf("Asked to boot character %s from mission %x by lobby, "
          "but the character was not found.\n", 
          szCharacterName, pfmRemovePlayer->dwMissionCookie);
      }
    }
    break;

    case FM_L_LOGON_SERVER_NACK:
    {
      char * szReason;

      CASTPFM(pfmLogonNack, L, LOGON_SERVER_NACK, pfm);
      
      szReason = const_cast<char *>(static_cast<const char *>(FM_VAR_TEXT(pfmLogonNack, Reason, 1024)));

      OnMessageBox(pthis, szReason ? szReason : "Error while try to log onto server.", "Allegiance Server Error", MB_SERVICE_NOTIFICATION);
      // TODO: consider firing out an event message
      PostQuitMessage(-1);
    }
    break;

	// BT - 12/21/2010 ACSS - The lobby server will relay the rank details back to the game server.
	case FM_LS_PLAYER_RANK:
	{
		CASTPFM(pfmPlayerRank, LS, PLAYER_RANK, pfm);

		CFMConnection * pcnxnPlayer = g.fm.GetConnectionFromId(pfmPlayerRank->dwConnectionID);
		if (!pcnxnPlayer || !pcnxnPlayer->GetLogonPending())
			break; // they have left, or this server didn't ask about them

		CQLogonStats * pquery = new CQLogonStats(GotLogonDetails);
		CQLogonStatsData * pqd = pquery->GetData();

		const char * szCDKey = FM_VAR_TEXT(pfmPlayerRank, szCDKey, sizeof(pqd->szCDKey));
		const char * szCharacterName = FM_VAR_TEXT(pfmPlayerRank, szCharacterName, sizeof(pqd->szCharacterName));
		const char * szPassword = FM_VAR_TEXT(pfmPlayerRank, szPassword, sizeof(pqd->szPassword));
		const char * szReason = FM_VAR_TEXT(pfmPlayerRank, szReason, sizeof(pqd->szReason));
		const bool fUsable = szCDKey && szCharacterName; // otherwise it's answered as a failed logon

		lstrcpy(pqd->szCDKey, szCDKey ? szCDKey : "");
		lstrcpy(pqd->szCharacterName, szCharacterName ? szCharacterName : "");
		lstrcpy(pqd->szPassword, szPassword ? szPassword : "");
		lstrcpy(pqd->szReason, szReason ? szReason : "");

		pqd->characterID = pfmPlayerRank->characterID;
		pqd->fCanCheat = pfmPlayerRank->fCanCheat;
		pqd->fRetry = pfmPlayerRank->fRetry;
		pqd->dwCookie = pfmPlayerRank->dwCookie;
		pqd->fValid = pfmPlayerRank->fValid && fUsable;
		pqd->dwConnectionID = pfmPlayerRank->dwConnectionID;

		pqd->rank = pfmPlayerRank->rank;
		pqd->sigma = pfmPlayerRank->sigma;
		pqd->mu = pfmPlayerRank->mu;
		pqd->commandRank = pfmPlayerRank->commandRank;
		pqd->commandSigma = pfmPlayerRank->commandSigma;
		pqd->commandMu = pfmPlayerRank->commandMu;

		PostThreadMessage(g.idReceiveThread, wm_sql_querydone, (WPARAM) NULL, (LPARAM) pquery);
		break;
	}

	// BT - STEAM
	case FM_L_UPDATE_DRM_HASHES:
	{
		CASTPFM(pfmUpdateDrmHashes, L, UPDATE_DRM_HASHES, pfm);

		const char * drmDownloadUrl = FM_VAR_TEXT(pfmUpdateDrmHashes, DrmDownloadUrl, MAX_PATH);
		if (!drmDownloadUrl)
			break;

		debugf("received drm update request with url: %s\n", drmDownloadUrl);

		StartHashDownload(drmDownloadUrl);
		break;
	}




    break;
  }

  timerOnAppMessage.Stop("...for message type %s\n", GetMessageName(pfm->fmid));
  return hr;
}


int FedSrvLobbySite::OnMessageBox(FedMessaging * pthis, const char * strText, const char * strCaption, UINT nType)
{
  return g.siteFedSrv.OnMessageBox(pthis, strText, strCaption, nType); // don't need a separate handler
}

HRESULT FedSrvLobbySite::OnSessionLost(FedMessaging * pthis)
{
  _AGCModule.TriggerEvent(NULL, AllsrvEventID_LostLobby, "", -1, -1, -1, 0);
  // KGJV: close the connexion
  if (pthis)
	pthis->Shutdown();
  return S_OK;
}

#ifndef NO_MSG_CRC
void FedSrvLobbySite::OnBadCRC(FedMessaging * pthis, CFMConnection & cnxn, BYTE * pMsg, DWORD cbMsg)
{
  // The rest of the packet is skipped. The lobby stays connected: a server doesn't look for it again while a game runs
  debugf("The lobby sent a damaged message (%u bytes) - ignored.\n", cbMsg);
}
#endif

