#ifndef _VIEWBUTTONS_H_
#define _VIEWBUTTONS_H_

#include "shipviews.h"
#include "flightorders.h"

constexpr bool c_bViewButtons = true;

inline int ViewAtButton(int slot, bool on = c_bViewButtons)
{
    static const int views[] = { shipViewWindow, shipViewSideBySide, shipViewSwapped, shipViewBars };
    return on && slot >= 0 && slot < c_cShipViews ? views[slot] : -1;
}

inline const char* ViewButtonName(int slot)
{
    static const char* const names[] = { "Map", "Half", "Ship", "Map only" };
    return slot >= 0 && slot < c_cShipViews ? names[slot] : "";
}

inline FlightBox ViewButtonRow(int width, int height, bool on = c_bViewButtons)
{
    return on ? FitFlightBox({732, 7, 456, 34}, width, height) : FlightBox{};
}

inline bool OfferViews(bool modern, bool ownDebug, bool enabled, bool away, bool on = c_bViewButtons)
{
    return modern && (ownDebug || (enabled && (on || away)));
}

#endif
