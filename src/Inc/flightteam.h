#ifndef _FLIGHTTEAM_H_
#define _FLIGHTTEAM_H_

#include "flightorders.h"
#include "flightinvest.h"

constexpr bool c_bFlightTeam = true;

// Both Team sizes keep the same right gap and top.
inline FlightBox FitTeamBox(int roomX, int roomY, int width, int height, bool on)
{
    if (!on)
        return {};
    FlightBox box = FitFlightBox({1586, 252, 320, 278}, roomX, roomY);
    const int right = box.x + box.width;
    box.width = GetSideWidth(box.width, width, right);
    box.height = GetSideHeight(box.height, height, roomY - box.y);
    box.x = right - box.width;
    return box;
}

inline FlightBox GetTeamBox(int roomX, int roomY, bool on = c_bFlightTeam)
{
    return FitTeamBox(roomX, roomY, 580, 368, on);
}

inline FlightBox GetShortTeamBox(int roomX, int roomY, bool on = c_bFlightTeam)
{
    return FitTeamBox(roomX, roomY, 344, 278, on);
}

// Score before the text sets its size.
inline FlightBox GetScoreBox(int roomX, int roomY, bool on = c_bFlightTeam)
{
    return on ? FitFlightBox({14, 514, 300, 112}, roomX, roomY) : FlightBox{};
}

#endif
