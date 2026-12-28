#ifndef _RADARMARKS_H_
#define _RADARMARKS_H_

#include "aimshapes.h"

// The marks around ships and other things on the Modern flying screen, as triangles. Which marks show, and in what color, is decided in
// src/WinTrek/radarimage.cpp, by the same rules as for the old pictures.
// The shapes are those of "Marks around it" in the mockups of release-5-hud, picture 7. Several can be on at once, so each has its own place: from
// the inside out the dots of the nearest enemy, the corners of the target, the triangles of a flag, and those of a missile that is locking on.

enum class RadarMark
{
    NearestEnemy,
    Target,         // or the current order
    LockBuilding,
    Locked,
    Hit,            // it hit us, or we hit it
    Me,
    Picked,         // for a message, in the command view
    Flag,
    Artifact,
    Ripcord,        // of a drone
};

// How far from the middle a quarter of the old picture was drawn: along both axes, so that a mark fits around a thing with this radius, but never less than
// a quarter of the picture. The least distance grows with the window, because the lines do.
inline float GetMarkDistance(float radius, float sizeOldPicture, float scale)
{
    return std::fmax(radius / 1.41421356f, sizeOldPicture / 4.0f * std::fmax(1.0f, 0.85f * scale));
}

// sizeOldPicture is the width of the mark's picture in the old styles.
inline AimShape GetRadarMark(RadarMark mark, float radius, float sizeOldPicture, float scale, const ShapeColor& color)
{
    AimShape shape;
    const float grow = std::fmax(1.0f, 0.85f * scale);
    const float distance = GetMarkDistance(radius, sizeOldPicture, scale);
    const float reach = distance + sizeOldPicture / 4.0f * grow;    // the edge of the old picture
    const float unit = std::fmax(scale, 0.8f);
    const float width = 1.7f * unit;
    const float signs[] = { 1.0f, -1.0f };

    const auto addTriangles = [&](float corner, float size) {
        for (const float x : signs)
            for (const float y : signs)
                shape.AddFilled(x * (corner - size * 0.3f), y * (corner - size * 0.3f),
                    { { x * corner, y * corner }, { x * (corner - size), y * corner }, { x * corner, y * (corner - size) } }, color);
    };
    const auto addDiamond = [&](float middleX, float middleY, float half, float widthLine) {
        shape.AddLine(middleX + half, middleY, middleX, middleY + half, widthLine, color);
        shape.AddLine(middleX, middleY + half, middleX - half, middleY, widthLine, color);
        shape.AddLine(middleX - half, middleY, middleX, middleY - half, widthLine, color);
        shape.AddLine(middleX, middleY - half, middleX + half, middleY, widthLine, color);
    };

    switch (mark)
    {
        case RadarMark::NearestEnemy:
        {
            const float place = reach - 5.0f * unit;
            for (const float x : signs)
                for (const float y : signs)
                    shape.AddDot(1.7f * unit, color, x * place, y * place);
            break;
        }

        case RadarMark::Target:
        {
            const float line = reach - width / 2.0f, leg = std::fmin(6.4f * unit, reach * 0.7f);
            for (const float x : signs)
            {
                for (const float y : signs)
                {
                    shape.AddLine(x * reach, y * line, x * (reach - leg), y * line, width, color);
                    shape.AddLine(x * line, y * (reach - width), x * line, y * (reach - leg), width, color);
                }
            }
            break;
        }

        case RadarMark::LockBuilding:
            addTriangles(reach + 1.0f * unit, 5.0f * unit);
            break;

        case RadarMark::Locked:
            addDiamond(0.0f, 0.0f, reach + 3.0f * unit, 2.2f * unit);
            break;

        case RadarMark::Hit:
        {
            // four chevrons at the middle of the sides that point at it
            const float tip = reach - 7.0f * unit, back = tip + 2.6f * unit, half = 3.0f * unit;
            for (const float side : signs)
            {
                shape.AddLine(side * tip, 0.0f, side * back, half, width, color);
                shape.AddLine(side * tip, 0.0f, side * back, -half, width, color);
                shape.AddLine(0.0f, side * tip, half, side * back, width, color);
                shape.AddLine(0.0f, side * tip, -half, side * back, width, color);
            }
            break;
        }

        case RadarMark::Me:
            for (const float side : signs)
            {
                addDiamond(side * (reach - 2.0f * unit), 0.0f, 3.0f * unit, 1.5f * unit);
                addDiamond(0.0f, side * (reach - 2.0f * unit), 3.0f * unit, 1.5f * unit);
            }
            break;

        case RadarMark::Picked:
        {
            const float line = reach - width / 2.0f;
            for (const float side : signs)
            {
                shape.AddLine(-reach, side * line, reach, side * line, width, color);
                shape.AddLine(side * line, width - reach, side * line, reach - width, width, color);
            }
            break;
        }

        case RadarMark::Flag:
        case RadarMark::Artifact:
        {
            const float corner = distance + (9.0f * grow) + 4.0f * unit;    // outside the corners of a target
            addTriangles(corner, 4.0f * unit);
            if (mark == RadarMark::Flag)
            {
                const float pole = corner + 2.0f * unit, top = corner + 7.0f * unit;
                shape.AddLine(pole, corner - 5.0f * unit, pole, top, 1.6f * unit, color);
                shape.AddFilled(pole + 3.0f * unit, top - 2.8f * unit, { { pole, top }, { pole + 10.0f * unit, top - 2.8f * unit }, { pole, top - 5.6f * unit } }, color);
            }
            else
            {
                const float middle = corner + 6.0f * unit, tip = 6.5f * unit, notch = 1.5f * unit;
                shape.AddFilled(middle, middle, {
                    { middle + tip, middle }, { middle + notch, middle + notch }, { middle, middle + tip }, { middle - notch, middle + notch },
                    { middle - tip, middle }, { middle - notch, middle - notch }, { middle, middle - tip }, { middle + notch, middle - notch }
                }, color);
            }
            break;
        }

        case RadarMark::Ripcord:
        {
            const int cDashes = 10;
            const float round = distance * 1.41421356f + 4.0f * unit;
            for (int i = 0; i < cDashes; ++i)
                shape.AddArc(round, 360.0f / cDashes * i, 360.0f / cDashes * 0.62f, width, color);
            break;
        }
    }
    return shape;
}

#endif
