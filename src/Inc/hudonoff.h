#ifndef _HUDONOFF_H_
#define _HUDONOFF_H_

#include <string>
#include <vector>

constexpr bool c_bHudOnOff = true;

inline bool HasPlace(const std::string& part, int screen, bool enabled = c_bHudOnOff)
{
    if (!enabled || screen < 0 || screen > 2)
        return false;
    if (screen == 2)
        return part == "chat";
    if (part == "eye" || part == "status")
        return screen == 0;
    return part == "map" || part == "weapons" || part == "cargo" || part == "target" ||
        part == "news" || part == "tips" || part == "chat" || part == "orders" ||
        part == "investments" || part == "teams" || part == "scores";
}

inline std::string OffKey(const std::string& setting)
{
    return setting.empty() ? setting : setting + "_off";
}

inline bool PartShows(bool open, bool off, bool enabled = c_bHudOnOff)
{
    return open && (!enabled || !off);
}

inline int CountShown(const std::vector<bool>& off)
{
    int count = 0;
    for (bool hidden : off)
        if (!hidden)
            ++count;
    return count;
}

struct CardKeep
{
    float x = 0, y = 0;
    int roomX = 0, roomY = 0;
    bool set = false;
};

inline bool NewCardPlace(const CardKeep& kept, int roomX, int roomY)
{
    return !kept.set || kept.roomX != roomX || kept.roomY != roomY;
}

#endif
