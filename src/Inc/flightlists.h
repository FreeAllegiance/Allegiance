#ifndef _FLIGHTLISTS_H_
#define _FLIGHTLISTS_H_

#include "flightorders.h"

constexpr bool c_bFlightLists = true;

// Weapons sit above cargo at the lower right.
inline FlightBox GetWeaponsBox(int roomX, int roomY, bool on = c_bFlightLists)
{
    return on ? FitFlightBox({1616, 816, 290, 158}, roomX, roomY) : FlightBox{};
}

inline FlightBox GetCargoBox(int roomX, int roomY, bool on = c_bFlightLists)
{
    return on ? FitFlightBox({1616, 982, 290, 84}, roomX, roomY) : FlightBox{};
}

// How much the live ship window takes from the bottom of the screen up while it lies over the first place of the weapons, so that they can stand on
// it. 0 at any other place, and for a window so tall that they would have no room above it.
inline float GetLiveShipTaken(float left, float top, float right, float bottom, int roomX, int roomY, bool on = c_bFlightLists)
{
    const FlightBox list = GetWeaponsBox(roomX, roomY, on);
    const bool over = right > left && bottom > top && right > list.x && left < list.x + list.width && bottom > list.y;
    return on && over && top > roomY * 0.4f ? roomY - top : 0.0f;
}

// Leave room for the heading and every row.
inline int GetListHeight(int rows, int heading, int step, int wanted)
{
    const int needed = heading + (rows > 0 ? rows : 0) * step;
    return needed > wanted ? needed : wanted;
}

#endif
