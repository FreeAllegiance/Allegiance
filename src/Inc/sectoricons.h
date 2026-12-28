#ifndef _SECTORICONS_H_
#define _SECTORICONS_H_

#include "lineart.h"

constexpr bool c_bSharpSectorIcons = true;

// WarningMark and RipcordMark in sectormap.h. Only the two goals flash solid.
inline int GetSectorWarningId(int kind, bool flash, bool on = c_bSharpSectorIcons)
{
    const int warnings[] = { 6, 7, 8, 9, 10 };
    return on && flash && kind >= 1 && kind <= 5 ? warnings[kind - 1] : 0;
}

inline int GetSectorRipId(int kind, bool flash, bool on = c_bSharpSectorIcons)
{
    const int steady[] = { 11, 12, 11, 12 };
    const int lit[] = { 11, 12, 13, 14 };
    if (!on || kind < 1 || kind > 4)
        return 0;
    return flash ? lit[kind - 1] : steady[kind - 1];
}

// Old sector pictures centered on (12, 12), with y down.
inline LineArt GetSectorArt(int id, bool on = c_bSharpSectorIcons)
{
    if (!on)
        return {};

    switch (id)
    {
    case 1:
        return { {}, { LineArt::Circle(12.0f, 12.0f, 3.5f) } };
    case 2:
        return { { LineArt::Solid({ {9.0f,4.0f}, {15.0f,4.0f}, {12.0f,7.0f} }) }, {} };
    case 3:
        return { { LineArt::Solid({ {10.0f,5.0f}, {14.0f,5.0f}, {12.0f,7.0f} }) }, {} };
    case 4:
    case 5:
        return { { LineArt::Solid({ {5.0f,10.0f}, {7.0f,12.0f}, {5.0f,14.0f} }) }, {} };
    case 6:
        return { {}, { LineArt::Circle(12.0f, 12.0f, 4.0f) } };
    case 7:
    case 8:
    case 9:
    case 10:
        return { { LineArt::Closed({
            {12.0f,6.0f}, {14.0f,8.0f}, {16.0f,8.0f}, {16.0f,10.0f}, {18.0f,12.0f}, {16.0f,14.0f}, {16.0f,16.0f}, {14.0f,16.0f},
            {12.0f,18.0f}, {10.0f,16.0f}, {8.0f,16.0f}, {8.0f,14.0f}, {6.0f,12.0f}, {8.0f,10.0f}, {8.0f,8.0f}, {10.0f,8.0f}
        }) }, { LineArt::Circle(12.0f, 12.0f, 4.0f) } };
    case 11:
    case 13:
        return { { { { {12.0f,16.5f}, {15.5f,20.5f}, {8.5f,20.5f} }, true, id == 13 } }, {} };
    case 12:
    case 14:
        return { { { { {12.0f,16.25f}, {14.75f,19.0f}, {12.0f,21.75f}, {9.25f,19.0f} }, true, id == 14 } }, {} };
    case 15:
        return { {}, { LineArt::Circle(12.0f, 12.0f, 2.5f, true) } };
    case 16:
        return { { LineArt::Line({ {11.0f,12.0f}, {13.0f,12.0f} }), LineArt::Line({ {12.0f,11.0f}, {12.0f,13.0f} }) }, {} };
    case 17: // The flight map question at half size.
        return { { LineArt::Line({
            {10.9f,11.15f}, {11.15f,10.4f}, {12.0f,10.05f}, {12.85f,10.4f},
            {13.1f,11.1f}, {12.75f,11.8f}, {12.0f,12.3f}, {12.0f,12.9f}
        }) }, { LineArt::Circle(12.0f, 13.85f, 0.45f, true) } };
    default:
        return {};
    }
}

inline ShapeColor SectorColor(int rgb, const ShapeColor& tint)
{
    return { (rgb >> 16) / 255.0f * tint.red, ((rgb >> 8) & 255) / 255.0f * tint.green,
             (rgb & 255) / 255.0f * tint.blue, tint.alpha };
}

inline ShapeColor GetSectorInk(int id, const ShapeColor& tint)
{
    static const int colors[] = {
        0, 0x7B7D7B, 0xFFFF00, 0x7B7D00, 0x00FF00, 0x007D00,
        0xFF0000, 0xFF0000, 0xFF7D00, 0xFFFF00, 0xFFFF00,
        0xFF0000, 0xFF0000, 0xFF0000, 0xFF0000, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF
    };
    if (id < 1 || id > 17)
        return {};
    return SectorColor(colors[id], tint);
}

inline ShapeColor GetSectorRim(int id, const ShapeColor& tint)
{
    return GetSectorInk(id == 9 ? 7 : id == 10 ? 8 : id, tint);
}

// Join matching corners without the one-pixel fade that AddFilled puts on every edge.
inline void AddSectorBand(AimShape& shape, const LineArt::Points& outside, const LineArt::Points& inside,
                          float unit, const ShapeColor& color)
{
    // AimShape only exposes a const view. The shape being built here is mutable.
    auto& points = const_cast<std::vector<ShapePoint>&>(shape.GetPoints());
    const auto at = [&](const std::pair<float, float>& p) {
        return ShapePoint{ p.first * unit, p.second * unit, color };
    };
    for (size_t i = 0; i < outside.size(); ++i)
    {
        const size_t j = (i + 1) % outside.size();
        const ShapePoint a = at(outside[i]), b = at(outside[j]);
        if (!inside.empty())
        {
            const ShapePoint c = at(inside[j]), d = at(inside[i]);
            points.insert(points.end(), { a, b, c, a, c, d });
        }
        else if (i && j)    // solid triangle or diamond
            points.insert(points.end(), { at(outside.front()), a, b });
    }
}

inline AimShape GetSectorShape(int id, float unit, const ShapeColor& tint, bool on = c_bSharpSectorIcons)
{
    AimShape shape;
    if (!on || unit <= 0.0f)
        return shape;

    LineArt art = GetSectorArt(id, on);
    const ShapeColor ink = GetSectorInk(id, tint);
    if (id >= 7 && id <= 10)
    {
        // Leave room for a pixel of each color even in the valleys between tips.
        LineArt::Points outside, inside, ring, hole;
        for (const auto& p : art.strokes.front().points)
        {
            const float x = p.first - 12.0f, y = 12.0f - p.second;
            const float radius = std::hypot(x, y);
            const float scale = radius < 5.0f ? 5.0f / radius : 1.1f;
            outside.emplace_back(x * 1.375f, y * 1.375f);
            inside.emplace_back(x * scale, y * scale);
            ring.emplace_back(x * 4.0f / radius, y * 4.0f / radius);
            hole.emplace_back(x * 3.0f / radius, y * 3.0f / radius);
        }
        if (id == 9)
        {
            AddSectorBand(shape, outside, ring, unit, GetSectorRim(id, tint));
            AddSectorBand(shape, ring, hole, unit, ink);
        }
        else
        {
            const ShapeColor outer = id == 10 ? GetSectorRim(id, tint) : SectorColor(id == 7 ? 0x8B0810 : 0xFF0000, tint);
            const ShapeColor inner = id == 10 ? ink : SectorColor(id == 7 ? 0xFF1008 : 0xFF8A00, tint);
            AddSectorBand(shape, outside, inside, unit, outer);
            AddSectorBand(shape, inside, ring, unit, inner);
        }
        return shape;
    }
    if (id >= 11 && id <= 14)
    {
        LineArt::Points outside;
        for (const auto& p : art.strokes.front().points)
            outside.emplace_back(p.first - 12.0f, 12.0f - p.second);
        LineArt::Points inside;
        if (id == 11)
            inside = { {0.0f,-5.8f}, {1.45f,-7.5f}, {-1.45f,-7.5f} };
        if (id == 12)
            inside = { {0.0f,-5.7f}, {1.3f,-7.0f}, {0.0f,-8.3f}, {-1.3f,-7.0f} };
        AddSectorBand(shape, outside, inside, unit, ink);
        if (!inside.empty())
            AddSectorBand(shape, inside, {}, unit, SectorColor(0x8B0810, tint));
        return shape;
    }
    if (id == 1)    // dark inside, so that the lines between the sectors end at the ring
        shape.AddDot(3.5f * unit, { 0x08 / 255.0f * tint.red, 0x0C / 255.0f * tint.green, 0x08 / 255.0f * tint.blue, tint.alpha });
    art.AddLines(shape, unit, unit, ink);
    art.AddInsides(shape, unit, ink);
    return shape;
}

#endif
