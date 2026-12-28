#ifndef _FLIGHTINVEST_H_
#define _FLIGHTINVEST_H_

#include "flightorders.h"

constexpr bool c_bFlightInvest = true;

// The requested box before the controls set their limits.
inline FlightBox GetInvestBox(int roomX, int roomY, bool on = c_bFlightInvest)
{
    return on ? FitFlightBox({14, 108, 300, 396}, roomX, roomY) : FlightBox{};
}

// Investments and Team share these limits.
inline int GetSideWidth(int wanted, int least, int room)
{
    const int size = wanted < least ? least : wanted;
    return room <= 0 || size <= 0 ? 0 : size < room ? size : room;
}

inline int GetSideHeight(int wanted, int least, int room)
{
    return GetSideWidth(wanted, least, room);
}

inline FlightBox GetInvestPanelBox(int roomX, int roomY, bool on = c_bFlightInvest)
{
    if (!on)
        return {};
    FlightBox box = GetInvestBox(roomX, roomY, on);
    box.width = GetSideWidth(box.width, 580, roomX - box.x);
    box.height = GetSideHeight(box.height, 368, roomY - box.y);
    return box;
}

#endif
