#pragma once

// Steam calls whose parameters changed between the kit in src/Lib/steam and newer ones, so that the same code builds with either
//. Include steam_api.h or steam_gameserver.h first. The compiler picks the form that the kit really has.

// ISteamUser::GetAuthSessionTicket: newer kits also ask who will check the ticket. We name nobody, as the old call did.
template <class User>
auto GetSteamTicket(User* puser, void* pTicket, int cbTicket, uint32* pcbTicket, int) -> decltype(puser->GetAuthSessionTicket(pTicket, cbTicket, pcbTicket, nullptr))
{
  return puser->GetAuthSessionTicket(pTicket, cbTicket, pcbTicket, nullptr);
}

template <class User>
auto GetSteamTicket(User* puser, void* pTicket, int cbTicket, uint32* pcbTicket, long) -> decltype(puser->GetAuthSessionTicket(pTicket, cbTicket, pcbTicket))
{
  return puser->GetAuthSessionTicket(pTicket, cbTicket, pcbTicket);
}

// SteamGameServer_Init: with a port of its own for Steam, or without one.
template <class Mode>
bool StartSteamServer(bool (*init)(uint32, uint16, uint16, uint16, Mode, const char*), uint32 unIP, uint16 usSteamPort, uint16 usGamePort,
                      uint16 usQueryPort, Mode mode, const char* szVersion)
{
  return init(unIP, usSteamPort, usGamePort, usQueryPort, mode, szVersion);
}

template <class Mode>
bool StartSteamServer(bool (*init)(uint32, uint16, uint16, Mode, const char*), uint32 unIP, uint16, uint16 usGamePort,
                      uint16 usQueryPort, Mode mode, const char* szVersion)
{
  return init(unIP, usGamePort, usQueryPort, mode, szVersion);
}
