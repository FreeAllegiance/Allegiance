#ifndef _FLIGHTSTATUS_H_
#define _FLIGHTSTATUS_H_

#include "flightorders.h"

constexpr bool c_bFlightStatus = true;

// Center the Software bar at its native size.
inline FlightBox GetStatusBox(int roomX, int roomY, bool on = c_bFlightStatus)
{
    if (!on || roomX <= 0 || roomY <= 0)
        return {};

    // Leave the view buttons at (732, 7), 456 by 34, and five pixels below them.
    const int top = FitFlightBox({0, 46, 465, 29}, roomX, roomY).y;
    return { (roomX - 465 + 1) / 2, top, 465, 29 };
}

// Replace the Software center in flight.
inline bool UseFlightStatus(bool modern, bool flight, bool software, bool center, bool on = c_bFlightStatus)
{
    return on && modern && flight && software && center;
}

// Reserve space below a standing bar.
inline int GetStatusEnd(int y, int height, bool standing)
{
    return standing ? y + height : 0;
}

#endif
