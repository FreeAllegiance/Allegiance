#ifndef _teleportpane_h_
#define _teleportpane_h_

#include <launchrules.h>

//////////////////////////////////////////////////////////////////////////////
//
// The rules for teleporting to a base or boarding a ship while docked. The
// old teleport pane and the panel of the new hangar (teleportpanel.h) share
// them. A destination is one of our ships or stations.
//
//////////////////////////////////////////////////////////////////////////////

// Can be boarded: it is docked, flown by a player and has turrets
bool CanBoard(IshipIGC* pship);

// Everything there is, the ships first. Our bases without a hangar are there too, such as a refinery, so that the list can say why we can't go
// there: CanLaunchFrom
std::vector<ImodelIGC*> GetTeleportDestinations(ImodelIGC* pmodelExclude = NULL);

// The ship we are aboard, or the station we are in
bool IsTeleportLocation(ImodelIGC* pmodel);

bool CanKeepCurrentShip(ImodelIGC* pmodel);
bool HasShipToLose();                               // a lifepod is none

// Whether we can launch a ship from this base of ours, and if not, why. Any base, also the one we are in. The answers are in launchrules.h
BaseShips GetBaseShips(IstationIGC* pstation);
bool CanLaunchFrom(IstationIGC* pstation);
ZString GetNoLaunchText(IstationIGC* pstation);     // empty if we can

// The base of ours in a sector that we can launch from, one that keeps our ship if there is one. NULL if there is none
IstationIGC* FindLaunchBase(IclusterIGC* pcluster);
// Why the map doesn't move us there: we have a base in that sector and can't launch from it. Empty for our own sector and without a base
ZString GetNoLaunchText(IclusterIGC* pcluster);

int MannedTurrets(IshipIGC* pshipParent);
int NumTurrets(IshipIGC* pship);
ZString GetTeleportHullName(ImodelIGC* pmodel);     // empty for a station
ZString GetTeleportSectorName(ImodelIGC* pmodel);

enum class TeleportAction {
    None,                   // nothing is chosen, or we can't go anywhere now
    Board,
    DisembarkAndBoard,
    Disembark,              // off the ship we are aboard, in the station it is in
    DisembarkAndTeleport,
    Teleport,
    Stay,                   // already there, so this only closes the pane
};

// What choosing this destination does now
TeleportAction GetTeleportAction(ImodelIGC* pDestination);

// Does it, and closes the teleport pane unless the action is None. If we can't launch from that base, it says so and nothing happens
void TeleportTo(ImodelIGC* pDestination);

#endif
