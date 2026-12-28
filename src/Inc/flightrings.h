#ifndef _FLIGHTRINGS_H_
#define _FLIGHTRINGS_H_

#include "flightorders.h"

constexpr bool c_bFlightRings = true;

// Only the main gauges belong to this frame.
inline FlightBox GetRingBox(int roomX, int roomY, bool on = c_bFlightRings)
{
    if (!on || roomX <= 0 || roomY <= 0)
        return {};

    FlightBox box = FitFlightBox({806, 387, 308, 372}, roomX, roomY);
    const double scaleX = roomX / 1920.0;
    const double scaleY = roomY / 1080.0;
    box.y = int(roomY / 2.0 - 153 * (scaleX < scaleY ? scaleX : scaleY) + 0.5);
    return box;
}

// Leave room below the rings.
inline int GetRingDiameter(int width, int height, int below)
{
    const int room = height - below;
    if (width <= 0 || room <= 0)
        return 0;
    return width < room ? width : room;
}

#endif
