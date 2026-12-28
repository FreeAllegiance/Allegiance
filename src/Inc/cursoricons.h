#ifndef _CURSORICONS_H_
#define _CURSORICONS_H_

#include "aimshapes.h"
#include <string>

constexpr bool c_bSharpCursorIcons = true;

enum class CursorIcon { Previous, Cross, Rings, Glass, Modern };

inline CursorIcon GetCursorIcon(const std::string& name, bool on = c_bSharpCursorIcons)
{
    if (!on)
        return CursorIcon::Previous;
    if (name == "default")
        return CursorIcon::Cross;
    if (name == "select")
        return CursorIcon::Rings;
    if (name == "wait")
        return CursorIcon::Glass;
    if (name == "drag" || name == "drop" || name == "illegal")
        return CursorIcon::Modern;
    return CursorIcon::Previous;
}

inline AimShape GetCursorArt(CursorIcon icon, const ShapeColor& ink, const ShapeColor& edge)
{
    AimShape shape;
    const float width = 1.25f;
    if (icon == CursorIcon::Cross)
    {
        for (float side : { -1.0f, 1.0f })
        {
            shape.AddLine(side * 1.5f, 0.0f, side * 8.0f, 0.0f, 4.0f, edge);
            shape.AddLine(0.0f, side * 1.5f, 0.0f, side * 8.0f, 4.0f, edge);
            shape.AddLine(side * 2.0f, 0.0f, side * 7.0f, 0.0f, width, ink);
            shape.AddLine(0.0f, side * 2.0f, 0.0f, side * 7.0f, width, ink);
        }
    }
    else if (icon == CursorIcon::Rings)
    {
        const ShapeColor yellow{ 1.0f, 1.0f, 0.0f, ink.alpha };
        const float radii[] = { 1.5f, 4.0f, 7.0f };
        for (float radius : radii)
            shape.AddArc(radius, 0.0f, 360.0f, 2.0f, edge);
        for (float radius : radii)
            shape.AddArc(radius, 0.0f, 360.0f, width, yellow);
    }
    else if (icon == CursorIcon::Glass)
    {
        for (float end : { -1.0f, 1.0f })
        {
            shape.AddFilled(0.0f, end * 3.0f, {
                { -3.0f, end * 6.0f }, { 3.0f, end * 6.0f }, { 3.0f, end * 2.0f },
                { 1.0f, 0.0f }, { -1.0f, 0.0f }, { -3.0f, end * 2.0f }
            }, edge);
            shape.AddLine(-4.5f, end * 6.0f, 4.5f, end * 6.0f, 3.0f, edge);
            shape.AddLine(-4.0f, end * 6.0f, 4.0f, end * 6.0f, width, ink);
            for (float side : { -1.0f, 1.0f })
            {
                shape.AddLine(side * 2.5f, end * 6.0f, side * 2.5f, end * 2.0f, width, ink);
                shape.AddLine(side * 2.5f, end * 2.0f, side * 0.5f, 0.0f, width, ink);
            }
        }
        // Sand above the neck and a small pile below.
        shape.AddFilled(0.0f, 2.5f, { { -1.5f, 3.5f }, { 1.5f, 3.5f }, { 0.0f, 1.0f } }, ink);
        shape.AddFilled(0.0f, -4.5f, { { -1.75f, -5.0f }, { 1.75f, -5.0f }, { 0.0f, -3.5f } }, ink);
    }

    // cursor.mdl places the 16 pixel square at (-7, -7) from the click.
    AimShape cursor;
    cursor.Append(shape, 1.0f, 1.0f);
    return cursor;
}

#endif
