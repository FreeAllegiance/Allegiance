#ifndef _AIMICONS_H_
#define _AIMICONS_H_

#include <cmath>
#include <utility>
#include <vector>

constexpr bool c_bSharpAimIcons = true;

struct AimIconRing { float radius, inner, outer, width; };

inline AimIconRing GetAimIconRing(float scale)
{
    if (scale <= 0.0f)
        return {};
    return { 17.0f * scale, 12.0f * scale, 21.0f * scale, std::fmax(2.0f * scale, 1.3f) };
}

inline std::vector<std::pair<float, float>> GetLeadCorner(float scale)
{
    if (scale <= 0.0f)
        return {};
    return { { scale, scale }, { 6.0f * scale, scale }, { 2.0f * scale, 6.0f * scale }, { scale, 6.0f * scale } };
}

inline bool UseAimIcons(bool modern, bool on = c_bSharpAimIcons)
{
    return on || modern;
}

#endif
