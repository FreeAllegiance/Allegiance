#ifndef _SHIPCOUNT_H_
#define _SHIPCOUNT_H_

#include <string>

constexpr bool c_bShipCount = true;

inline std::string ShipCountLine(int number, bool open, bool covered, bool on = c_bShipCount)
{
    if (!on || open || covered || number < 1 || number > 3)
        return "";
    return "Launch in " + std::to_string(number);
}

#endif
