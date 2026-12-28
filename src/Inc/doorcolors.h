#ifndef _DOORCOLORS_H_
#define _DOORCOLORS_H_

#include <cmath>
#include <string>
#include "teamedit.h"

constexpr bool c_bDoorColors = c_bTeamSets && c_bTeamEdit && true;

struct DoorInk {
    int rgb = -1;
    std::string word;
    int arrow = 0;
};

inline int NextAccessibleSet(int set, bool enabled = c_bDoorColors)
{
    return enabled && set == 2 ? 3 : NextPaintSet(set);
}

inline int AccessibleColor(int side, int ours, bool enabled = c_bDoorColors)
{
    static const int colors[] = { 0, 1, 2, 4, 6, 3 };
    const int slot = TeamSlot(side, ours);
    return enabled && slot >= 0 ? VividColor(colors[slot]) : -1;
}

inline std::string RadarLetter(int set, int side, int ours, bool enabled = c_bDoorColors)
{
    const int slot = TeamSlot(side, ours);
    return enabled && set == 3 && slot >= 0 ? std::string(1, char('A' + slot)) : "";
}

inline DoorInk DoorWords(int mode, bool out, int ownOut, int ownIn, bool enabled = c_bDoorColors)
{
    if (!enabled || mode < 1 || mode > 4)
        return {};
    int rgb = VividColor(out ? 2 : 1);
    if (mode == 2)
        rgb = VividColor(out ? 5 : 3);
    if (mode == 3)
        rgb = VividColor(6);
    if (mode == 4 && ownOut != ownIn && ownOut > 0 && ownOut <= 0xffffff && ownIn > 0 && ownIn <= 0xffffff)
        rgb = out ? ownOut : ownIn;
    return { rgb, out ? "OUT" : "IN", out ? 1 : -1 };
}

inline bool ShowDoorPlate(float x, float y, float width, float height, float scale, float radius, float facing, bool projected)
{
    return projected && std::isfinite(facing) && facing > 0 && std::isfinite(scale) && scale > 0 &&
        std::isfinite(radius) && radius >= 168 * scale &&
        std::isfinite(width) && std::fabs(x) + 84 * scale <= width / 2 &&
        std::isfinite(height) && std::fabs(y) + 27 * scale <= height / 2;
}

#endif
