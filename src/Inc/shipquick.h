#ifndef _SHIPQUICK_H_
#define _SHIPQUICK_H_

#include <vector>

constexpr bool c_bShipQuick = true;

struct QuickHull { int id; bool current, gray; };

inline int QuickHullIndex(const std::vector<QuickHull>& rows, int pointed, bool on = c_bShipQuick)
{
    if (!on || rows.empty())
        return -1;

    int fallback = 0;
    for (int i = 0; i < (int)rows.size(); ++i) {
        if (pointed >= 0 && rows[i].id == pointed)
            return i;
        if (rows[i].current)
            fallback = i;
    }
    return fallback;
}

inline bool QuickHullButton(QuickHull row, bool open, bool busy, bool on = c_bShipQuick)
{
    return on && open && !busy && row.id >= 0 && !row.current && !row.gray;
}

#endif
