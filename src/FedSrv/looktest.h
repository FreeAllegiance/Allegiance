/*-------------------------------------------------------------------------
 * looktest.h
 *
 * For a test script that checks what the server sends to a player who looks at a sector: only ships that their team
 * sees, only wormholes, rocks, bases and probes that it has found, and "look here" only to the team. Only a private test server does any of
 * this (IsLocalTestServer), and only if the environment variable HELIUM_LOOK_TEST is set when it starts:
 *
 *   log        writes down which ships each team can see in each sector, and what it has found there, whenever that changes, and when.
 *              Each team also gets a probe next to its base when the match starts
 *   rule-off   the same, and sends every ship, every "look here" and what's in the home sectors to everyone. The script has to notice that
 *
 * It takes no account of what Game setup can show at the start ("Show the map"), of a probe that shows itself when it shoots, or of what
 * allies are told who don't share their sight. The scripted match has none of that.
 *
 * On a private test server, also without that variable, a player can fly from the same place again and again: "local test: remember this
 * place", then "local test: back to that place" for every pass. The log then has where the ship was, for two minutes from each start.
 *-----------------------------------------------------------------------*/

class CFSMission;
class CFSPlayer;

namespace LookTest
{
  bool  IsRuleOff();

  // A match, or its waiting room, is about to get its map. The numbers of rocks and so on start again then
  void  Begin(CFSMission* pfsMission);

  // Every frame of a match
  void  LogSight(CFSMission* pfsMission, Time timeNow);

  // Every place of their own ship that the server takes from a player
  void  LogFlight(CFSPlayer* pfsPlayer, const ClientShipUpdate& update);

  // What the scripted test game asks for in the chat (src/WinTrek/localtest.cpp, -localtestlooks). Returns whether it was that.
  bool  DoCommand(CFSPlayer* pfsPlayer, const char* szMessage);
}
