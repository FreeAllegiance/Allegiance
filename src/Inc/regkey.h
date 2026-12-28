#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef  _ALLEGIANCE_DEV_
#define ALLEGIANCE_REGISTRY_KEY_ROOT   "Software\\Microsoft\\Microsoft Games\\Allegiance\\Dev"
#else
#ifdef _ALLEGIANCE_PROD_
#define ALLEGIANCE_REGISTRY_KEY_ROOT   "Software\\Microsoft\\Microsoft Games\\Allegiance\\1.4"
#else
#define ALLEGIANCE_REGISTRY_KEY_ROOT   "Software\\Microsoft\\Microsoft Games\\Allegiance\\1.4"
#endif
#endif

// KGJV - added lobby & club
#if !defined(ALLSRV_STANDALONE)
  const char c_szSvcName[] = "AllSrv";
  #define HKLM_FedSrv        "SYSTEM\\CurrentControlSet\\Services\\AllSrv"
  #define HKLM_AllSrvUI      ALLEGIANCE_REGISTRY_KEY_ROOT "\\Server"
  #define HKLM_AllLobby		 "SYSTEM\\CurrentControlSet\\Services\\AllLobby"
  #define HKLM_AllClub		 ALLEGIANCE_REGISTRY_KEY_ROOT "\\AllClub"
//#define HKLM_AllClub       "SYSTEM\\CurrentControlSet\\Services\\AllClub"
  #define HKLM_PigSrv		 ALLEGIANCE_REGISTRY_KEY_ROOT "\\PigSrv"

#else // !defined(ALLSRV_STANDALONE)
  const char c_szSvcName[] = "AllSrv";
  #define HKLM_FedSrv        ALLEGIANCE_REGISTRY_KEY_ROOT "\\Server"
  #define HKLM_AllSrvUI      HKLM_FedSrv
  #define HKLM_AllLobby		 ALLEGIANCE_REGISTRY_KEY_ROOT "\\AllLobby"
  #define HKLM_AllClub		 ALLEGIANCE_REGISTRY_KEY_ROOT "\\AllClub"
  #define HKLM_PigSrv		 ALLEGIANCE_REGISTRY_KEY_ROOT "\\PigSrv"
#endif // !defined(ALLSRV_STANDALONE)



// Local test mode for AllSrv and AllLobby (see tools/local-server.ps1). When the environment variable
// HELIUM_LOCAL_SERVER is 1, settings come from the current user's registry, so no administrator rights are needed and the
// settings of an installed server are left alone. Steam isn't used to check players or list the server.
inline bool IsLocalTestServer()
{
  char sz[4] = "";
  DWORD cch = GetEnvironmentVariableA("HELIUM_LOCAL_SERVER", sz, sizeof(sz));
  return cch == 1 && sz[0] == '1';
}

// Added to the Steam ports in local test mode, so that a second private lobby and server can run beside the first
// (HELIUM_LOCAL_PORT_SHIFT). Always 0 on a real server.
inline WORD GetLocalTestPortShift()
{
  char sz[8] = "";
  if (!IsLocalTestServer() || GetEnvironmentVariableA("HELIUM_LOCAL_PORT_SHIFT", sz, sizeof(sz)) >= sizeof(sz))
    return 0;
  const int n = atoi(sz);
  return n > 0 && n <= 1000 ? (WORD)n : 0;
}

// Our lobby and server run beside a server of the standard game on the same computer, so nothing that Windows keeps once for the whole
// computer is shared with it: they have settings, Steam ports and controls of their own. Only the first private server in local test mode
// keeps the places it always had.
inline bool IsBesideOtherServers()
{
  return !IsLocalTestServer() || GetLocalTestPortShift() != 0;
}

// Where the settings are. HKLM_FedSrv and HKLM_AllLobby come behind it.
inline const char* GetServerSettingsPath()
{
  static char s_sz[64] = "";
  if (s_sz[0] == 0)
  {
    if (!IsLocalTestServer())
      strcpy_s(s_sz, "HKLM\\Software\\Helium Run\\");
    else if (GetLocalTestPortShift() == 0)
      strcpy_s(s_sz, "HKCU\\");
    else
      sprintf_s(s_sz, "HKCU\\Software\\HeliumRunLocalTest\\%d\\", (int)GetLocalTestPortShift());
  }
  return s_sz;
}

inline HKEY GetServerSettingsRoot()
{
  const HKEY hkeyAll = IsLocalTestServer() ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
  const char* const szPath = GetServerSettingsPath() + 5; // behind "HKLM\"
  if (szPath[0] == 0)
    return hkeyAll;

  static HKEY s_hkey = NULL;
  if (s_hkey == NULL && RegCreateKeyExA(hkeyAll, szPath, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &s_hkey, NULL) != ERROR_SUCCESS)
    s_hkey = NULL; // then no setting is found. The standard game's are never used
  return s_hkey;
}
