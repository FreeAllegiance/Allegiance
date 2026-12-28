#ifndef _SHIPDETAILS_H_
#define _SHIPDETAILS_H_

#include <string>

constexpr bool c_bShipDetails = true;

inline int GetDetailSlot(int count, int hover, int open, int pinned, bool on = c_bShipDetails)
{
    if (hover >= 0 && hover < count)
        return hover;
    if (open >= 0 && open < count)
        return open;
    return on && pinned >= 0 && pinned < count ? pinned : -1;
}

inline std::string ShipNeedText(bool locked, bool shortOfMoney, std::string note, bool on = c_bShipDetails)
{
    if (!on || !note.empty())
        return note;
    if (locked)
        return "Unavailable here";
    return shortOfMoney ? "Not enough money" : "";
}

#endif
