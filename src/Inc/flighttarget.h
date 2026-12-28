#ifndef _FLIGHTTARGET_H_
#define _FLIGHTTARGET_H_

#include "flightorders.h"

constexpr bool c_bFlightTarget = true;

// The target starts at the bottom center.
inline FlightBox GetTargetBox(int roomX, int roomY, bool on = c_bFlightTarget)
{
    return on ? FitFlightBox({750, 962, 420, 104}, roomX, roomY) : FlightBox{};
}

// The messages start above the target.
inline FlightBox GetTipsBox(int roomX, int roomY, bool on = c_bFlightTarget)
{
    return on ? FitFlightBox({700, 880, 520, 76}, roomX, roomY) : FlightBox{};
}

// Distance up from the bottom to clear the target.
inline int GetTipsBottom(int roomY, int targetTop, int gap, bool overTarget)
{
    const int bottom = roomY - targetTop + gap;
    return overTarget && bottom > 0 ? bottom : 0;
}

// Older places saved one size for both dimensions.
inline float GetKeptHeight(float size, float high, bool fiveNumbers, bool converted)
{
    return fiveNumbers && converted ? size : high;
}

#endif
