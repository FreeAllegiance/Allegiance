#ifndef _ALEPHPLATE_H_
#define _ALEPHPLATE_H_

#include "markernames.h"

constexpr bool c_bAlephPlate = true;
constexpr float c_plateAlpha = 0.85f;
constexpr unsigned c_plateFill = 0x0b0608, c_plateEdge = 0x8fa6f0;

struct PlateSize { float width, height, corner, stroke, font; };

inline bool HasAlephPlate(int level, bool warp, bool enabled = c_bAlephPlate)
{
    return enabled && warp && level >= 0 && level <= 3;
}

inline PlateSize GetPlateSize(float textWidth, float textHeight, float scale)
{
    return { std::max(104 * scale, textWidth + 20 * scale), std::max(38 * scale, textHeight + 10 * scale),
             8 * scale, 2 * scale, 27 * scale };
}

inline NameArea PlacePlate(float left, float bottom, PlateSize size, const NameArea& window)
{
    left = KeepBetween(left, size.width, window.xMin, window.xMax);
    bottom = KeepBetween(bottom, size.height, window.yMin, window.yMax);
    return { left, bottom, left + size.width, bottom + size.height };
}

#endif
