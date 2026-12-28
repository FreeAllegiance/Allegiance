#ifndef _FLIGHTCHATBOX_H_
#define _FLIGHTCHATBOX_H_

#include "flightorders.h"

constexpr bool c_bFlightChatBox = true;

inline FlightBox GetChatBox(int roomX, int roomY, bool on = c_bFlightChatBox)
{
    return on ? FitFlightBox({680, 79, 560, 72}, roomX, roomY) : FlightBox{};
}

constexpr int GetFirstChatLines(bool on = c_bFlightChatBox)
{
    return on ? 3 : 7;
}

inline int GetChatStart(int first, int statusEnd, int gap, int handles)
{
    if (statusEnd <= 0)
        return first;
    const int below = statusEnd + gap;
    return (first > below ? first : below) + handles;
}

#endif
