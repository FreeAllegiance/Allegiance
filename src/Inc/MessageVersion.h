/*-------------------------------------------------------------------------
 * \src\Inc\MessageVersion.h
 *
 *
 *
 * Owner: FAZ Dev Team
 */

#ifndef _MESSAGEVERSION_
#define _MESSAGEVERSION_


/* this gets incremented for any change to the file. On client startup, we
   make sure the client version is equal to the server version. Of course,
   at a later date, if we decide to allow the server to support out of date
   clients, we can leave in the old structure of message(s) and the server can
   use whichever, depending on the version of client connected. Since we have
   one server, and many clients, the server is always up to date by definition.
   ***Also gets incremented for changes to parts.h***
    219: C_RIPCORD_REQUEST carries a goal point, S_RIPCORD_ABORTED says whether the rip landed (before release 2).
    220: C_PLACEMENT_REQ, the server chooses a player's team (release 2).
    221: S_GAME_RESTART, S_AUTO_START and C_HANGAR_REQ, and MissionParams.bWaitingRoom (waiting room, release 3).
    222: S_CASH_HOLD and C_DROP_CASH (cash in cargo, release 6).
    223: C_LOOT_SETTING, and S_CASH_HOLD says who got the money (loot setting, release 6).
    224: S_BONUS_MONEY (bonus cash in its own balance, release 8).
    225: S_MOVE_TREASURE (cash magnet, release 9).
    226: S_CASH_HOLD says where docked cash came from (you brought home, release 7).
    227: S_GAME_SETUP (a waiting room is set up while it waits, release 11).
    228: S_GAME_ROLES and C_COMMAND_WISH, and the owner of a waiting-room game sends SET_MISSION_OWNER (release 11).
    229: C_TEAM_PICK and S_TEAM_PICK, and S_GAME_ROLES says which commanders accept each player (release 11).
    230: S_READY_CHECK and CS_READY_CONFIRM, and QSR_NotReady (ready check, release 11).
    231: C_RANDOMIZE_TEAMS says what to do (named balance buttons, release 11).
    232: S_GAME_OVER says whether a new waiting room comes next, and QSR_NextWaitingRoom (release 11).
    233: no message changed. Not compatible with older versions.
    234: C_LOOK_SECTOR, S_LOOK_SECTOR, S_LOOK_SHIPS, S_SHIP_MARK, S_TEAM_RADAR, C_ASK_PROBE, C_LOOK_HERE and S_LOOK_HERE (looking at any sector, 11a and 11c),
         and CS_SETUP_UNSAVED (a match waits until the owner's changes in Game setup are saved, 5a).
    235: MissionParams.featuresChanged, in every message with the settings of a game: which new rules are not as in Helium Run (S3).
    236: C_BUY_LOADOUT.door (the player chooses the door to launch from), and nobody launches before the count in the hangar is over (12, 15).
    237: C_POD_HELP and S_POD_HELP (a player in a pod calls for help, L-pod).
*/
const int MSGVER = 237; // KGJV updated for R5 - 203 Imago R5Contrib 7/11/09 (missionparam.bAllowAllied*) - 204 Imago FAZR6 (wing behavior), + #2 6/10
						// 206 Imago, #62 (remote version) 7/10
						// 207 roid info (#100)  //208 #132 more He3 updates //#121 viz
						// 210 Xynth #163 Optimize msg  //211 Xynth #156 miner ore
						// 212 Imago #169 added nNumNoatPlayers to LOBBYMISSIONINFO
						// 213 //Imago #192 //214 Xynth #208 //215 Xynth #170 
						// 216 pkk - Keep out outdated clients
						// 217 Student - SINGLE_SHIP_UPDATE carries both command slots + committed warp, new WARP_WAYPOINT
						// 218 Student - HIGHLIGHT_CLUSTER carries a cycled highlight state instead of a flag
						// 219 Student - RIPCORD_REQUEST carries a goal point, RIPCORD_ABORTED says
						//               whether the rip landed, SINGLE_SHIP_UPDATE carries the plan
						//               slot and the ripcord target
						// 220 Helium Run - new C_PLACEMENT_REQ: a player asks the server to choose their team
						// 221 GAME_RESTART, AUTO_START and HANGAR_REQ are new, MissionParams carries bWaitingRoom
						// 222 CASH_HOLD and DROP_CASH are new, ACQUIRE_TREASURE no longer comes for cash
						// 223 LOOT_SETTING is new, CASH_HOLD carries sidBanked
						// 224 BONUS_MONEY is new
						// 225 MOVE_TREASURE is new
						// 226 CASH_HOLD carries rgcFrom and rgAmountFrom
						// 227 GAME_SETUP is new
						// 228 GAME_ROLES and COMMAND_WISH are new
						// 229 TEAM_PICK is new, GAME_ROLES carries rgfAutoAccept
						// 230 READY_CHECK and READY_CONFIRM are new
						// 231 RANDOMIZE_TEAMS carries action
						// 232 GAME_OVER carries bWaitingRoomNext
						// 233 no new messages
						// 234 LOOK_SECTOR, LOOK_SHIPS, SHIP_MARK, TEAM_RADAR, ASK_PROBE, LOOK_HERE and SETUP_UNSAVED are new
						// 235 MissionParams carries featuresChanged
						// 236 BUY_LOADOUT carries door
						// 237 C and S POD_HELP are new

#endif