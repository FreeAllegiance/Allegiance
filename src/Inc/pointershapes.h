#ifndef _POINTERSHAPES_H_
#define _POINTERSHAPES_H_

#include "cursoricons.h"
#include "lineart.h"

#include <string>

// The mouse pointers of the newer screens, as triangles: an arrow, and a small sign beside it that says what a click does. They have the names of the old
// pictures (../Artwork/cursor.mdl): "default" and "wait", and in the command view the orders, such as "attack". The old ones have 16 by 16 pixels in every
// window, and point with their middle. These have that size too, but they point with the tip, which is at (0, 0). src/WinTrek/pointerimage.cpp draws them.

struct PointerColors
{
    ShapeColor arrow;
    ShapeColor sign;
    ShapeColor warning;     // for "illegal"
    ShapeColor edge;        // around all of it, so that it can be seen on anything
};

inline LineArt GetPointerSign(const std::string& strName)
{
    typedef LineArt A;
    if (strName == "wait")
        return { { A::Line({ { 6.0f, 3.0f }, { 18.0f, 3.0f } }), A::Line({ { 6.0f, 21.0f }, { 18.0f, 21.0f } }), A::Closed({ { 7.0f, 3.0f }, { 17.0f, 3.0f }, { 7.0f, 21.0f }, { 17.0f, 21.0f } }) } };
    if (strName == "drag")
        return { { A::Line({ { 12.0f, 2.0f }, { 12.0f, 22.0f } }), A::Line({ { 2.0f, 12.0f }, { 22.0f, 12.0f } }), A::Line({ { 9.0f, 5.0f }, { 12.0f, 2.0f }, { 15.0f, 5.0f } }), A::Line({ { 9.0f, 19.0f }, { 12.0f, 22.0f }, { 15.0f, 19.0f } }),
                   A::Line({ { 5.0f, 9.0f }, { 2.0f, 12.0f }, { 5.0f, 15.0f } }), A::Line({ { 19.0f, 9.0f }, { 22.0f, 12.0f }, { 19.0f, 15.0f } }) } };
    if (strName == "drop" || strName == "pickup")
        return { { A::Line({ { 12.0f, 2.0f }, { 12.0f, 14.0f } }), A::Line({ { 7.0f, 9.0f }, { 12.0f, 14.0f }, { 17.0f, 9.0f } }), A::Line({ { 3.0f, 14.0f }, { 3.0f, 21.0f }, { 21.0f, 21.0f }, { 21.0f, 14.0f } }) } };
    if (strName == "select")
        return { { A::Line({ { 3.0f, 9.0f }, { 3.0f, 3.0f }, { 9.0f, 3.0f } }), A::Line({ { 15.0f, 3.0f }, { 21.0f, 3.0f }, { 21.0f, 9.0f } }), A::Line({ { 21.0f, 15.0f }, { 21.0f, 21.0f }, { 15.0f, 21.0f } }), A::Line({ { 9.0f, 21.0f }, { 3.0f, 21.0f }, { 3.0f, 15.0f } }) },
                 { A::Circle(12, 12.0f, 2.0f, true) } };
    if (strName == "illegal")
        return { { A::Line({ { 5.6f, 18.4f }, { 18.4f, 5.6f } }) }, { A::Circle(12, 12.0f, 9) } };

    // the orders, with the signs of their buttons
    if (strName == "attack")
        return { { A::Line({ { 12.0f, 1.0f }, { 12.0f, 7.0f } }), A::Line({ { 12.0f, 17.0f }, { 12.0f, 23.0f } }), A::Line({ { 1.0f, 12.0f }, { 7.0f, 12.0f } }), A::Line({ { 17.0f, 12.0f }, { 23.0f, 12.0f } }) }, { A::Circle(12, 12.0f, 8) } };
    if (strName == "capture")
        return { { A::Line({ { 6.0f, 22.0f }, { 6.0f, 3.0f } }), A::Closed({ { 6.0f, 3.0f }, { 20.0f, 3.0f }, { 16.0f, 8.0f }, { 20.0f, 13.0f }, { 6.0f, 13.0f } }) } };
    if (strName == "defend")
        return { { A::Closed({ { 12.0f, 2.0f }, { 20.0f, 5.0f }, { 20.0f, 12.0f }, { 17.0f, 18.0f }, { 12.0f, 22.0f }, { 7.0f, 18.0f }, { 4.0f, 12.0f }, { 4.0f, 5.0f } }) } };
    if (strName == "goto")
        return { { A::Line({ { 2.0f, 12.0f }, { 21.0f, 12.0f } }), A::Line({ { 14.0f, 5.0f }, { 21.0f, 12.0f }, { 14.0f, 19.0f } }) } };
    if (strName == "repair")
        return { { A::Line({ { 4.0f, 20.0f }, { 14.0f, 10.0f } }), A::Line({ { 17.0f, 2.5f }, { 13.0f, 6.0f }, { 14.0f, 10.0f }, { 18.0f, 11.0f }, { 21.5f, 7.0f } }) } };
    if (strName == "join")
        return { { A::Line({ { 2.0f, 20.0f }, { 3.0f, 15.5f }, { 8.0f, 13.5f }, { 13.0f, 15.5f }, { 14.0f, 20.0f } }), A::Line({ { 17.0f, 13.5f }, { 21.0f, 15.5f }, { 22.0f, 20.0f } }) }, { A::Circle(8, 7.0f, 3.5f), A::Circle(17, 7.0f, 3.5f) } };
    if (strName == "mine")
        return { { A::Line({ { 12.0f, 4.0f }, { 12.0f, 22.0f } }), A::Line({ { 2.0f, 10.0f }, { 7.0f, 5.0f }, { 12.0f, 4.0f }, { 17.0f, 5.0f }, { 22.0f, 10.0f } }) } };
    if (strName == "build")
        return { { A::Closed({ { 5.0f, 3.0f }, { 16.0f, 3.0f }, { 20.0f, 7.0f }, { 16.0f, 9.0f }, { 5.0f, 9.0f } }), A::Line({ { 11.0f, 9.0f }, { 11.0f, 22.0f } }) } };
    return {};
}

const float c_pixelsPointer = 16.0f;    // the height of the arrow with its edge, and the width and height of the sign, in every window

// Without a sign it is only the arrow.
inline AimShape GetPointerShape(const std::string& strName, const PointerColors& colors)
{
    AimShape shape;
    const float unit = c_pixelsPointer / (19.6f + 2.0f * 1.3f); // the arrow below is 19.6 high without its edge
    const float edge = 1.3f * unit;

    const std::pair<float, float> arrow[] = { { 0.0f, 0.0f }, { 0.0f, -17.0f }, { 4.0f, -13.4f }, { 6.7f, -19.6f }, { 9.4f, -18.4f }, { 6.7f, -12.3f }, { 12.0f, -12.0f } };
    const size_t cCorners = sizeof(arrow) / sizeof(arrow[0]);
    std::vector<std::pair<float, float>> corners;
    for (size_t i = 0; i < cCorners; ++i)
    {
        const auto& next = arrow[(i + 1) % cCorners];
        shape.AddLine(arrow[i].first * unit, arrow[i].second * unit, next.first * unit, next.second * unit, 2.0f * edge, colors.edge);
        shape.AddDot(edge, colors.edge, arrow[i].first * unit, arrow[i].second * unit);
        corners.push_back({ arrow[i].first * unit, arrow[i].second * unit });
    }
    shape.AddFilled(4.2f * unit, -11.0f * unit, corners, colors.arrow);

    const LineArt art = GetPointerSign(strName);
    AimShape sign;
    const float width = 1.6f * unit;
    const float unitSign = (c_pixelsPointer - width - 2.0f * edge) / 22.0f; // the widest signs go from 1 to 23
    art.AddLines(sign, unitSign, width + 2.0f * edge, colors.edge);
    const ShapeColor& color = strName == "illegal" ? colors.warning : colors.sign;
    art.AddInsides(sign, unitSign, color);
    art.AddLines(sign, unitSign, width, color);
    shape.Append(sign, 24.0f * unit, -23.0f * unit);
    return shape;
}

constexpr bool c_bWaitArrow = true;

inline AimShape GetWaitPointer(const PointerColors& colors, bool arrow = c_bWaitArrow)
{
    if (!arrow)
        return GetCursorArt(CursorIcon::Glass, colors.arrow, colors.edge);

    AimShape shape = GetPointerShape("default", colors);
    // Draw the glass on a smaller grid so the thin lines stay one pixel wide.
    AimShape glass;
    for (float end : { -1.0f, 1.0f })
    {
        glass.AddFilled(0.0f, end * 2.0f, {
            { -2.0f, end * 4.0f }, { 2.0f, end * 4.0f }, { 2.0f, end * 2.0f },
            { 0.0f, 0.0f }, { -2.0f, end * 2.0f }
        }, colors.edge);
        glass.AddLine(-3.0f, end * 4.0f, 3.0f, end * 4.0f, 2.0f, colors.edge);
        glass.AddLine(-3.0f, end * 4.0f, 3.0f, end * 4.0f, 1.0f, colors.arrow);
        for (float side : { -2.0f, 2.0f })
        {
            glass.AddLine(side, end * 4.0f, side, end * 2.0f, 1.0f, colors.arrow);
            glass.AddLine(side, end * 2.0f, 0.0f, 0.0f, 1.0f, colors.arrow);
        }
    }
    glass.AddFilled(0.0f, 2.0f, { { -1.0f, 3.0f }, { 1.0f, 3.0f }, { 0.0f, 1.0f } }, colors.arrow);
    glass.AddFilled(0.0f, -3.0f, { { -1.0f, -3.0f }, { 1.0f, -3.0f }, { 0.0f, -2.0f } }, colors.arrow);
    shape.Append(glass, 15.0f, -14.0f);
    return shape;
}

#endif
