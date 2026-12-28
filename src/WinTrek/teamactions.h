#ifndef _teamactions_h_
#define _teamactions_h_

//////////////////////////////////////////////////////////////////////////////
//
// What a player can do with somebody in the list of a team: the same code
// and rules for the old team pane (teampane.cpp, where all of this is) and
// the teams panel of the new hangar (teamspanel.cpp).
//
//////////////////////////////////////////////////////////////////////////////

struct TeamActions {
    bool bEnableDonate = false;

    bool bEnableStopDonate = false;
    bool bHideStopDonate = true;

    bool bEnableBoot = false;       // or reject, for somebody who asks to join
    bool bHideBoot = true;

    bool bEnableAutoDonate = false;
    bool bHideAutoDonate = false;

    bool bEnableTakeMeTo = false;
    bool bHideTakeMeTo = false;

    bool bEnableAccept = false;
    bool bHideAccept = true;
};

// For somebody in the list of sideShown, or NULL while nobody is selected
TeamActions GetTeamActions(PlayerInfo* pplayer, SideID sideShown);

void AskToBoot(ShipID shipID);              // asks first. Rejects somebody who asks to join
void AskToReject(ShipID shipID);            // asks first. Does nothing if they are in the team by then
void GiveMoney(ShipID shipID, Money most);  // or all of it, if we have less
void ToggleDeposits(ShipID shipID);         // the commander's switch: whether their pay goes to us
void DepositWith(ShipID shipID);            // all our money, and our pay from now on
void TakeMeTo(ShipID shipID);               // closes the pane, and opens the command view where they are
void AcceptRequest(ShipID shipID);
void ChooseWing(WingID wingID);             // for ourselves

// What the lists say
bool ShowsInTeamList(PlayerInfo* pplayer);  // not a drone of the enemy that we haven't seen
ZString GetTeamListShip(PlayerInfo* pplayer);
ZString GetTeamListSector(PlayerInfo* pplayer);
ZString GetTeamListOrders(PlayerInfo* pplayer);

#endif
