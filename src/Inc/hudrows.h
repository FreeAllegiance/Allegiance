#ifndef _HUDROWS_H_
#define _HUDROWS_H_

#include "hudonoff.h"
#include "hudmine.h"

inline std::string PartKey(const std::string& row)
{
    return row == "messages" ? "tips" : row;
}

inline bool SwitchWorks(const std::string& part, int screen, bool modern)
{
    if (screen == 0 && (part == "target" || part == "rings"))
        return true;
    return (modern || screen == 2) && HasPlace(part, screen);
}

inline std::string KeptPlaceKey(int screen, const std::string& part, bool isNew)
{
    std::string key = MineSizeKey(screen, part);
    if (key.empty())
        return {};
    key.replace(0, 7, "HudBeforePlace");
    return isNew ? key + "_new" : key;
}

#endif
