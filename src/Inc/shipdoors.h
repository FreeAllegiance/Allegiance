#ifndef _SHIPDOORS_H_
#define _SHIPDOORS_H_

#include <string>

constexpr bool c_bShipDoors = true;

inline std::string ShipDoorLine(int count, int lit, bool on = c_bShipDoors)
{
    if (!on || count < 2 || count > 6)
        return {};
    if (lit < 1 || lit > count)
        return "Next in turn";
    return "Door " + std::to_string(lit) + " of " + std::to_string(count);
}

inline int ShipDoorSpace(int count, bool narrow, bool on = c_bShipDoors)
{
    return on && count >= 2 && count <= 6 ? (narrow ? 63 : 41) : 0;
}

#endif
