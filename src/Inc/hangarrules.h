#ifndef _HANGARRULES_H_
#define _HANGARRULES_H_

// Rules for starting in the hangar. They take plain values and need no other header, so tests can call them.

// Whether a ship that was used before is the one to start in. If not, the game picks a default ship.
inline bool CanStartInShip(bool bHasShip, bool bSoldHere, int price, int budget)
{
    return bHasShip && bSoldHere && price <= budget;
}

// The default ship: the first one in the list that fits, or null if none does. A small base may sell no ship at all.
template <class Link, class Fits>
Link* FindFirstShip(Link* plink, Fits fits)
{
    while (plink && !fits(plink->data()))
        plink = plink->next();
    return plink;
}

// What Escape does in base. The newer hangar and loadout close what lies over them first, one thing at a time, and the menu only
// opens when nothing does. The classic screens open it at once, as they always did.
enum class BaseEscape { OpenMenu, ClosePane, CloseList };

inline BaseEscape GetBaseEscape(bool bNewScreen, bool bPaneOpen, bool bListOpen)
{
    if (!bNewScreen)
        return BaseEscape::OpenMenu;
    return bPaneOpen ? BaseEscape::ClosePane : bListOpen ? BaseEscape::CloseList : BaseEscape::OpenMenu;
}

// The same in flight and in the command view, for the panels of the Modern style. The list is the one of the wings over the order buttons.
// A game setup screen over them has an Escape of its own.
inline BaseEscape GetFlightEscape(bool bModern, bool bFlightView, bool bSetupOpen, bool bPaneOpen, bool bListOpen)
{
    return GetBaseEscape(bModern && bFlightView && !bSetupOpen, bPaneOpen, bListOpen);
}

// Who has the cash that was brought home at the last docking. The loot setting is about the next one, and a commander keeps it either way.
inline const char* GetLootOwnerText(bool bAny, bool bMine, bool bCommander)
{
    return !bAny ? "" : !bMine ? "Given to your commander" : bCommander ? "Yours, as commander" : "It's yours";
}

// Whether "Match starting" goes away and shows the game behind it. The time limit is the way out if the hangar is never ready.
inline bool StartCoverLifts(bool bBriefingOpen, bool bFlying, bool bHangarReady, bool bTimeUp)
{
    return !bBriefingOpen && (bFlying || bHangarReady || bTimeUp);
}

// Whether a click on Launch counts, this long after the hangar came up. A click meant for what was there before it must not launch a ship.
inline bool TakesLaunchClick(float secondsShown)
{
    return secondsShown >= 0.5f;
}

#endif
