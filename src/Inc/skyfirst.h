#ifndef _SKYFIRST_H_
#define _SKYFIRST_H_

#include <cmath>
#include <string>
#include "skyrocks.h"

constexpr bool c_bModernSkies = true;
constexpr int c_skyTurns = 8;
constexpr int c_skyDisc = 1024;
constexpr int c_skyCloud = 2048;
constexpr int c_skyRock = 1024;
constexpr int c_skySeed = 3901;

struct SkyVector { float x, y, z; };

inline bool UseSkyPictures(bool modernHUD, bool skies, bool enabled = c_bModernSkies)
{
    return modernHUD && skies && enabled;
}

// The second vector is the raw sector light.
inline int SkyTurn(SkyVector poster, SkyVector light)
{
    const double minimum = 0.00001;
    const double length = std::hypot(std::hypot(double(poster.x), poster.y), poster.z);
    if (!std::isfinite(length) || length < minimum)
        return 3;

    // Same axes as SetLookAtFrom. X is up crossed with Z.
    const double zx = poster.x / length, zy = poster.y / length, zz = poster.z / length;
    const double width = std::hypot(zx, zz);
    if (width < minimum)
        return 3;

    const double xx = zz / width, xz = -zx / width;
    const double yx = zy * xz, yy = zz * xx - zx * xz, yz = -zy * xx;
    const double right = light.x * xx + light.z * xz;
    const double up = light.x * yx - light.y * yy + light.z * yz;
    if (!std::isfinite(right) || !std::isfinite(up) || std::hypot(right, up) < minimum)
        return 3;

    const double circle = 2 * std::acos(-1.0);
    double angle = std::atan2(up, right);
    if (angle < 0)
        angle += circle;
    return int(angle * c_skyTurns / circle + 0.5) % c_skyTurns;
}

// An empty path keeps the old picture.
inline std::string FirstWorld(const std::string& name, int turn, bool modern)
{
    if (modern && name == "nebplnt01bmp" && turn >= 0 && turn < c_skyTurns)
        return "environmentfirst/sea" + std::to_string(turn) + ".png";
    return {};
}

inline std::string FirstCloud(const std::string& name, bool modern)
{
    return modern && name == "globe6" ? "environmentfirst/cloud6.png" : "";
}

inline std::string FirstRock(const std::string& name, bool modern)
{
    return modern && name == "bgrnd03" ? "environmentfirst/plain.png" : "";
}

inline std::string SkyRockFile(const std::string& name, bool modern)
{
    std::string file = FirstRock(name, modern);
    return file.empty() ? ExtraRockFile(name, modern) : file;
}

#endif
