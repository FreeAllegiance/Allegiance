#ifndef _FLIGHTMAPBOX_H_
#define _FLIGHTMAPBOX_H_

#include "flightorders.h"

constexpr bool c_bFlightMapBox = true;

// The sector map starts at the lower left.
inline FlightBox GetSectorBox(int roomX, int roomY, bool on = c_bFlightMapBox)
{
    return on ? FitFlightBox({14, 830, 300, 236}, roomX, roomY) : FlightBox{};
}

// Leave at least the minimum room between the two strips.
inline int GetMapRoom(int total, int before, int after, int least)
{
    const int room = total - before - after;
    return room < least ? least : room;
}

inline int GetMapPlotMinimum(int roomX, int roomY)
{
    return FitFlightBox({0, 0, 0, GetMapRoom(236, 40, 56, 80)}, roomX, roomY).height;
}

#endif
