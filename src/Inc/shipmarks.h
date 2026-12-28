#ifndef _SHIPMARKS_H_
#define _SHIPMARKS_H_

#include "radarmarks.h"

constexpr bool c_bSharpShipMarks = true;

inline bool UseShipMarks(bool modern, bool on = c_bSharpShipMarks)
{
    return on || modern;
}

inline AimShape GetShipMark(RadarMark mark, float radius, float sizeOldPicture, float scale, const ShapeColor& color, bool on = c_bSharpShipMarks)
{
    if (!on || mark != RadarMark::Ripcord)
        return GetRadarMark(mark, radius, sizeOldPicture, scale, color);

    AimShape shape;
    const float grow = std::fmax(1.0f, 0.85f * scale);
    const float distance = GetMarkDistance(radius, sizeOldPicture, scale);
    // Measure out from the middle of ripicon.png. Each quarter moves as a whole.
    const auto at = [&](float p) { return distance + (p - 6.0f) * grow; };
    const float signs[] = { 1.0f, -1.0f };
    for (const float x : signs)
    {
        for (const float y : signs)
        {
            shape.AddLine(x * at(2), y * at(2), x * at(5), y * at(5), 2.0f * grow, color);
            shape.AddFilled(x * at(6.5f), y * at(6.5f), {
                { x * at(4), y * at(4) }, { x * at(9), y * at(4) },
                { x * at(9), y * at(9) }, { x * at(4), y * at(9) }
            }, color);

            // Alternate between the two outside rows. Draw their shared corner once.
            for (int i = 0; i <= 10; ++i)
            {
                const float edge = at(i % 2 ? 11.5f : 10.5f);
                const float start = at(float(i)), end = at(float(i + 1));
                shape.AddLine(x * start, y * edge, x * end, y * edge, grow, color);
                if (i < 10)
                    shape.AddLine(x * edge, y * start, x * edge, y * end, grow, color);
            }
        }
    }
    return shape;
}

#endif
