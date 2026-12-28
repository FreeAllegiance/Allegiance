#ifndef _SKYNIGHT_H_
#define _SKYNIGHT_H_

#include "skyclouds.h"
#include <string>

constexpr bool c_bNightSkies = true;
constexpr int c_nightSeed = 3903;

// An empty path lets the caller try SharpCloudFile.
inline std::string NightSkyFile(const std::string& globe, int sector, bool modern, bool enabled = c_bNightSkies)
{
    if (!enabled || !modern || sector < 0 || SharpCloudFile(globe, true).empty())
        return {};

    const int k = sector % 12 + (globe.back() - '1');
    if (k % 3 != 0)
        return {};

    static const char* const files[] = {
        "environmentnight/teal.png",
        "environmentnight/red.png",
        "environmentnight/blue.png",
        "environmentnight/violet.png"
    };
    return files[(k / 3) % 4];
}

#endif
