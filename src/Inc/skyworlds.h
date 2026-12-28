#ifndef _SKYWORLDS_H_
#define _SKYWORLDS_H_

#include "skyfirst.h"

constexpr bool c_bSkyWorlds = true;
constexpr int c_worldSeed = 3902;

// An empty path keeps the old picture.
inline std::string SkyWorldFile(const std::string& name, int turn, bool modern, bool enabled = c_bSkyWorlds)
{
    if (!enabled || name == "nebplnt01bmp")
        return FirstWorld(name, turn, modern);
    if (!modern || turn < 0 || turn >= c_skyTurns || name.size() != 12 ||
        name.compare(0, 7, "nebplnt") != 0 || name.compare(9, 3, "bmp") != 0 ||
        name[7] < '0' || name[7] > '9' || name[8] < '0' || name[8] > '9')
        return {};

    const std::string suffix = std::to_string(turn) + ".png";
    switch (10 * (name[7] - '0') + (name[8] - '0'))
    {
        case 6:
            return FirstWorld("nebplnt01bmp", turn, modern);
        case 16: case 19: case 30: case 37: case 57:
            return "environmentworlds/rings" + suffix;
        case 2: case 25: case 29: case 31: case 33:
            return "environmentworlds/bands" + suffix;
        case 3: case 4: case 5: case 7: case 8: case 9:
        case 12: case 24: case 35: case 36: case 40: case 45:
        case 51: case 52: case 53: case 54: case 55: case 56:
        case 58: case 59: case 60: case 61: case 62: case 63:
            return "environmentworlds/ember" + suffix;
        default:
            return {};
    }
}

#endif
