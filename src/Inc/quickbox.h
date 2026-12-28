#ifndef _QUICKBOX_H_
#define _QUICKBOX_H_

#include "flightorders.h"

constexpr bool c_bQuickBox = true;
constexpr int c_quickRows = 7;

inline FlightBox GetQuickBox(int width, int height, bool flight, bool modern, bool on = c_bQuickBox)
{
    return on && flight && modern ? FitFlightBox({1330, 120, 250, 330}, width, height) : FlightBox{};
}

inline FlightBox GetFindBox(int width, int height, bool on = c_bQuickBox)
{
    return on ? FitFlightBox({1196, 120, 384, 336}, width, height) : FlightBox{};
}

inline int QuickStart(int firstGroup, int count)
{
    if (firstGroup < 0 || count <= c_quickRows)
        return 0;
    return firstGroup < count - c_quickRows ? firstGroup : count - c_quickRows;
}

inline int QuickFirst(int first, int selected, int count)
{
    if (selected < first)
        first = selected;
    else if (selected >= first + c_quickRows)
        first = selected - c_quickRows + 1;
    return QuickStart(first, count);
}

inline int QuickStep(int selected, int direction, int count)
{
    return count > 0 ? (selected + direction + count) % count : -1;
}

#endif
