#ifndef _AIMSHAPES_H_
#define _AIMSHAPES_H_

#include "aimicons.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

// The aiming marks of the Modern flying screen as triangles: the crosshair, where to aim, the way we move, and the arrows. Where they go and in
// what color is decided in src/WinTrek/indicator.cpp, by the same rules as for the old pictures.
// The shapes are those of "Aiming" in the mockups of release-5-hud, picture 7, in the size of picture 5 for a window of 1366 by 768. x grows to the
// right and y up, from the middle of the mark. They take plain values and need only the standard library, so tests can call them.

struct ShapeColor
{
    float red, green, blue, alpha;
};

struct ShapePoint
{
    float       x, y;
    ShapeColor  color;
};

// Every three points are a triangle. The edges fade out over one pixel, because the engine draws hard ones.
class AimShape
{
private:
    static constexpr float c_fade = 0.5f;   // to both sides of an edge
    static constexpr float c_pi = 3.14159265f;

    std::vector<ShapePoint> m_points;

    static ShapeColor Fade(ShapeColor color)
    {
        color.alpha = 0.0f;
        return color;
    }

    void AddQuad(const ShapePoint& p1, const ShapePoint& p2, const ShapePoint& p3, const ShapePoint& p4)
    {
        m_points.insert(m_points.end(), { p1, p2, p3, p1, p3, p4 });
    }

    // A stroke through points that each have the direction across it, of length 1
    struct Station
    {
        float x, y, acrossX, acrossY;
    };

    void AddStroke(const std::vector<Station>& stations, float width, const ShapeColor& color)
    {
        const float outer = width / 2.0f + c_fade;
        const float inner = std::fmax(width / 2.0f - c_fade, 0.0f);
        const std::pair<float, ShapeColor> rails[] = { { -outer, Fade(color) }, { -inner, color }, { inner, color }, { outer, Fade(color) } };
        const auto at = [&](const Station& station, int rail) {
            return ShapePoint{ station.x + station.acrossX * rails[rail].first, station.y + station.acrossY * rails[rail].first, rails[rail].second };
        };
        for (size_t i = 1; i < stations.size(); ++i)
        {
            for (int rail = 0; rail < 3; ++rail)
                AddQuad(at(stations[i - 1], rail), at(stations[i], rail), at(stations[i], rail + 1), at(stations[i - 1], rail + 1));
        }
    }

public:
    const std::vector<ShapePoint>& GetPoints() const
    {
        return m_points;
    }

    // another shape on top of this one, with its middle at (x, y)
    void Append(const AimShape& other, float x, float y)
    {
        for (ShapePoint point : other.m_points)
        {
            point.x += x;
            point.y += y;
            m_points.push_back(point);
        }
    }

    void AddLine(float x1, float y1, float x2, float y2, float width, const ShapeColor& color)
    {
        const float length = std::hypot(x2 - x1, y2 - y1);
        if (length <= 0.0f)
            return;
        const float acrossX = -(y2 - y1) / length, acrossY = (x2 - x1) / length;
        AddStroke({ { x1, y1, acrossX, acrossY }, { x2, y2, acrossX, acrossY } }, width, color);
    }

    // Around the middle. Angles are in degrees: 0 is to the right, and they grow counterclockwise.
    void AddArc(float radius, float start, float sweep, float width, const ShapeColor& color)
    {
        const int cParts = std::max(4, (int)std::ceil(std::fabs(sweep) / 360.0f * std::fmax(24.0f, radius * 2.0f)));
        std::vector<Station> stations;
        for (int i = 0; i <= cParts; ++i)
        {
            const float angle = (start + sweep * i / cParts) * c_pi / 180.0f;
            stations.push_back({ radius * std::cos(angle), radius * std::sin(angle), std::cos(angle), std::sin(angle) });
        }
        AddStroke(stations, width, color);
    }

    void AddDot(float radius, const ShapeColor& color, float middleX = 0.0f, float middleY = 0.0f)
    {
        const int cParts = 16;
        const float inner = std::fmax(radius - c_fade, 0.0f), outer = radius + c_fade;
        const auto at = [&](float r, float angle, const ShapeColor& c) { return ShapePoint{ middleX + r * std::cos(angle), middleY + r * std::sin(angle), c }; };
        for (int i = 0; i < cParts; ++i)
        {
            const float angle1 = 2.0f * c_pi * i / cParts, angle2 = 2.0f * c_pi * (i + 1) / cParts;
            m_points.insert(m_points.end(), { { middleX, middleY, color }, at(inner, angle1, color), at(inner, angle2, color) });
            AddQuad(at(inner, angle1, color), at(outer, angle1, Fade(color)), at(outer, angle2, Fade(color)), at(inner, angle2, color));
        }
    }

    // A filled shape. Its corners go around the middle point, and every one of them can be seen from there.
    void AddFilled(float middleX, float middleY, const std::vector<std::pair<float, float>>& corners, const ShapeColor& color)
    {
        float area = 0.0f;
        for (size_t i = 0; i < corners.size(); ++i)
        {
            const auto& next = corners[(i + 1) % corners.size()];
            area += corners[i].first * next.second - next.first * corners[i].second;
        }
        const float side = area < 0.0f ? -1.0f : 1.0f;  // which side of an edge is outside
        for (size_t i = 0; i < corners.size(); ++i)
        {
            const auto& next = corners[(i + 1) % corners.size()];
            const ShapePoint p1{ corners[i].first, corners[i].second, color }, p2{ next.first, next.second, color };
            m_points.insert(m_points.end(), { { middleX, middleY, color }, p1, p2 });
            const float dx = p2.x - p1.x, dy = p2.y - p1.y, size = std::hypot(dx, dy);
            if (size <= 0.0f)
                continue;
            const float outX = dy / size * side, outY = -dx / size * side;
            AddQuad(p1, p2, { p2.x + outX, p2.y + outY, Fade(color) }, { p1.x + outX, p1.y + outY, Fade(color) });
        }
    }

    // A dart that points along (directionX, directionY), a direction of length 1, around the middle of its length
    void AddDart(float directionX, float directionY, float length, const ShapeColor& color)
    {
        const auto at = [&](float along, float across) {
            return std::make_pair(directionX * along - directionY * across, directionY * along + directionX * across);
        };
        const auto notch = at(length * -0.27f, 0.0f);
        AddFilled(notch.first, notch.second, { at(length * 0.5f, 0.0f), at(length * -0.5f, length * 0.37f), notch, at(length * -0.5f, length * -0.37f) }, color);
    }
};

// The marks. scale is 1 in a window of 1366 by 768.

inline float GetAimScale(float windowWidth, float windowHeight)
{
    return std::fmin(windowWidth / 1366.0f, windowHeight / 768.0f);
}

// A ring with four ticks
inline AimShape GetCrosshair(float scale, const ShapeColor& ring, const ShapeColor& ticks, const ShapeColor& dot)
{
    AimShape shape;
    if (c_bSharpAimIcons)
    {
        if (scale <= 0.0f)
            return shape;
        const AimIconRing icon = GetAimIconRing(scale);
        shape.AddArc(icon.radius, 0.0f, 360.0f, icon.width, ring);
        shape.AddLine(icon.inner, 0.0f, icon.outer, 0.0f, icon.width, ticks);
        shape.AddLine(-icon.inner, 0.0f, -icon.outer, 0.0f, icon.width, ticks);
        shape.AddLine(0.0f, icon.inner, 0.0f, icon.outer, icon.width, ticks);
        shape.AddLine(0.0f, -icon.inner, 0.0f, -icon.outer, icon.width, ticks);
        return shape;
    }

    const float width = std::fmax(1.7f * scale, 1.3f);
    shape.AddArc(19.7f * scale, 0.0f, 360.0f, width, ring);
    const float inside = 14.8f * scale, outside = 22.9f * scale;
    shape.AddLine(inside, 0.0f, outside, 0.0f, width, ticks);
    shape.AddLine(-inside, 0.0f, -outside, 0.0f, width, ticks);
    shape.AddLine(0.0f, inside, 0.0f, outside, width, ticks);
    shape.AddLine(0.0f, -inside, 0.0f, -outside, width, ticks);
    shape.AddDot(std::fmax(1.5f * scale, 1.2f), dot);
    return shape;
}

// Where to aim
inline AimShape GetLeadMark(float scale, const ShapeColor& color)
{
    AimShape shape;
    if (c_bSharpAimIcons)
    {
        if (scale <= 0.0f)
            return shape;
        const auto corner = GetLeadCorner(scale);
        for (const float sideX : { 1.0f, -1.0f })
        {
            for (const float sideY : { 1.0f, -1.0f })
            {
                auto wing = corner;
                for (auto& point : wing)
                {
                    point.first *= sideX;
                    point.second *= sideY;
                }
                shape.AddFilled(sideX * 2.5f * scale, sideY * 2.5f * scale, wing, color);
            }
        }
        const float half = 2.0f * scale;
        shape.AddFilled(0.0f, 0.0f, { { -half, -half }, { half, -half }, { half, half }, { -half, half } }, color);
        return shape;
    }

    const float width = std::fmax(1.9f * scale, 1.5f), inside = std::fmax(2.6f * scale, 2.2f), outside = std::fmax(8.0f * scale, 6.5f);
    for (const float sideX : { 1.0f, -1.0f })
    {
        for (const float sideY : { 1.0f, -1.0f })
        {
            shape.AddLine(sideX * inside, sideY * (inside - width / 2.0f), sideX * inside, sideY * outside, width, color);
            shape.AddLine(sideX * (inside + width / 2.0f), sideY * inside, sideX * outside, sideY * inside, width, color);
        }
    }
    return shape;
}

// The way we move: two brackets
inline AimShape GetMotionMark(float scale, const ShapeColor& color)
{
    AimShape shape;
    const float width = std::fmax(1.9f * scale, 1.5f), radius = std::fmax(9.5f * scale, 7.5f);
    shape.AddArc(radius, -51.0f, 102.0f, width, color);
    shape.AddArc(radius, 129.0f, 102.0f, width, color);
    return shape;
}

// An arrow with a dark edge. alpha is for all of it.
inline AimShape GetArrow(float directionX, float directionY, float length, ShapeColor color, ShapeColor edge)
{
    AimShape shape;
    edge.alpha *= color.alpha;
    shape.AddDart(directionX, directionY, length * 1.3f, edge);
    shape.AddDart(directionX, directionY, length, color);
    return shape;
}

// The mouse arrow: which way it points, and how far the mouse is from the middle, up to 1. The mouse in the middle has no direction, and there is
// nothing to draw then.
struct MouseArrow
{
    bool    bShows = false;
    float   directionX = 0.0f, directionY = 0.0f;
    float   strength = 0.0f;
};

inline MouseArrow GetMouseArrow(float yaw, float pitch)
{
    MouseArrow arrow;
    const float length = std::hypot(yaw, pitch);
    if (!(length > 0.0f))
        return arrow;
    arrow.bShows = true;
    arrow.directionX = -yaw / length;
    arrow.directionY = -pitch / length;
    arrow.strength = std::fmin(length, 1.0f);
    return arrow;
}

#endif
