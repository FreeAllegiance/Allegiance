#ifndef _LINEART_H_
#define _LINEART_H_

#include "aimshapes.h"

// Small drawings of lines and circles, for the symbols on the radar (radarsymbols.h) and the mouse pointers (pointershapes.h) of the Modern style.
// They are on a square of 24 by 24 with y down, as the icons in the mockups of release-10-command. A shape has its middle at (0, 0).
struct LineArt
{
    typedef std::vector<std::pair<float, float>> Points;

    struct Stroke
    {
        Points  points;
        bool    bClosed;
        bool    bFilled;    // it has an inside, which can have another color
    };
    struct Ring
    {
        float   x, y, radius;
        float   start, sweep;   // in degrees, as in AimShape::AddArc
        bool    bFilled;
    };

    std::vector<Stroke> strokes;
    std::vector<Ring>   rings;

    static Stroke Line(const Points& points)    { return { points, false, false }; }
    static Stroke Closed(const Points& points)  { return { points, true, false }; }
    static Stroke Solid(const Points& points)   { return { points, true, true }; }
    static Ring   Circle(float x, float y, float radius, bool bFilled = false) { return { x, y, radius, 0.0f, 360.0f, bFilled }; }

    // unit is how large 1 of the 24 is.
    void AddLines(AimShape& shape, float unit, float width, const ShapeColor& color) const
    {
        for (const Stroke& stroke : strokes)
        {
            for (size_t i = 1; i < stroke.points.size() + (stroke.bClosed ? 1 : 0); ++i)
            {
                const auto& from = stroke.points[i - 1];
                const auto& to = stroke.points[i % stroke.points.size()];
                shape.AddLine((from.first - 12.0f) * unit, (12.0f - from.second) * unit, (to.first - 12.0f) * unit, (12.0f - to.second) * unit, width, color);
            }
        }
        for (const Ring& ring : rings)
        {
            AimShape arc;
            arc.AddArc(ring.radius * unit, ring.start, ring.sweep, width, color);
            shape.Append(arc, (ring.x - 12.0f) * unit, (12.0f - ring.y) * unit);
        }
    }

    void AddInsides(AimShape& shape, float unit, const ShapeColor& color) const
    {
        for (const Stroke& stroke : strokes)
        {
            if (!stroke.bFilled)
                continue;
            Points corners;
            float middleX = 0.0f, middleY = 0.0f;
            for (const auto& point : stroke.points)
            {
                corners.push_back({ (point.first - 12.0f) * unit, (12.0f - point.second) * unit });
                middleX += corners.back().first / stroke.points.size();
                middleY += corners.back().second / stroke.points.size();
            }
            shape.AddFilled(middleX, middleY, corners, color);
        }
        for (const Ring& ring : rings)
        {
            if (ring.bFilled)
                shape.AddDot(ring.radius * unit, color, (ring.x - 12.0f) * unit, (12.0f - ring.y) * unit);
        }
    }
};

#endif
