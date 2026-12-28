#ifndef _FLIGHTEYE_H_
#define _FLIGHTEYE_H_

#include "flightorders.h"

constexpr bool c_bFlightEye = true;

// Place the eye from the center of the screen.
inline FlightBox GetEyeBox(int roomX, int roomY, bool on = c_bFlightEye)
{
    if (!on || roomX <= 0 || roomY <= 0)
        return {};
    FlightBox eye = FitFlightBox({38, 28, 36, 32}, roomX, roomY);
    eye.x += roomX / 2;
    eye.y += roomY / 2;
    return eye;
}

// Use this frame's sighting.
inline bool ShowFlightEye(bool inSpace, bool seen, bool on = c_bFlightEye)
{
    return on && inSpace && seen;
}

// The eye replaces the Seen warning.
inline bool KeepLookWords(int warning, bool on = c_bFlightEye)
{
    return !on || warning != 1;
}

#endif
