#ifndef _LOOKHEREMARK_H_
#define _LOOKHEREMARK_H_

#include <aimshapes.h>

// The two marks of "look here" (job 11c): the commander's is two rings with four arrows that point in, and a player's is one slightly smaller ring
// with one arrow. This is how they look and where they go on the screen. src/WinTrek/lookhere.cpp draws them, and what the server sends about them
// is in src/clintlib/sectorlook.cpp. Everything here takes plain values, so tests can call it.

// Two violets: close to each other, and far from every team's color, the friend and enemy colors, and the gold of cash
inline ShapeColor GetLookHereColor(bool bCommander, float alpha = 1.0f)
{
    if (bCommander)
        return { 214.0f / 255.0f, 140.0f / 255.0f, 1.0f, alpha };
    return { 168.0f / 255.0f, 158.0f / 255.0f, 1.0f, alpha };
}

// From the middle to the far end of the arrows, for the scale of GetAimScale
inline float GetLookHereReach(bool bCommander, float scale)
{
    return (bCommander ? 43.0f : 39.0f) * scale;
}

// The mark around the middle point, which stays empty: that is the spot. A dark edge keeps it readable in front of a sun or a planet.
inline AimShape GetLookHereMark(bool bCommander, float scale, const ShapeColor& color, const ShapeColor& edge)
{
    AimShape shape;
    const float radius = (bCommander ? 27.0f : 23.0f) * scale;
    const float width = std::fmax(2.6f * scale, 2.0f);
    const float length = 15.0f * scale;
    const float middle = GetLookHereReach(bCommander, scale) - length / 2.0f; // of an arrow

    const auto addRings = [&](float widthRing, const ShapeColor& colorRing) {
        shape.AddArc(radius, 0.0f, 360.0f, widthRing, colorRing);
        if (bCommander)
            shape.AddArc(radius * 0.62f, 0.0f, 360.0f, widthRing, colorRing);
    };
    addRings(width * 1.9f, edge);
    addRings(width, color);

    // from the top, and the commander's from all four sides
    const float sides[][2] = { { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, -1.0f }, { -1.0f, 0.0f } };
    for (int i = 0; i < (bCommander ? 4 : 1); ++i)
        shape.Append(GetArrow(-sides[i][0], -sides[i][1], length, color, edge), sides[i][0] * middle, sides[i][1] * middle);
    return shape;
}

// How strong it is with this much time left: it fades out in the last second, in steps, so that its triangles needn't be made again for every frame
inline float GetLookHereAlpha(float secondsLeft)
{
    if (secondsLeft >= 1.0f)
        return 1.0f;
    return secondsLeft <= 0.0f ? 0.0f : std::ceil(secondsLeft * 8.0f) / 8.0f;
}

// How far along a line of sight the grid is, in lengths of the direction. False for a look past it. The grid is at 0
inline bool FindGridSpot(float heightCamera, float heightDirection, float& t)
{
    if (heightDirection == 0.0f)
        return false;
    t = -heightCamera / heightDirection;
    return t > 0.0f;
}

struct LookHerePlace
{
    float   x, y;   // from the middle of the window, y up
};

// x and y are where the spot is on the screen, or its direction if it is behind the camera. The two halves are of the room for the middle of the mark.
// If the spot itself isn't in there, the mark waits at the edge, on the side where the spot is.
inline LookHerePlace PlaceLookHere(float x, float y, bool bInFront, float halfWidth, float halfHeight)
{
    if (bInFront && std::fabs(x) <= halfWidth && std::fabs(y) <= halfHeight)
        return { x, y };
    if (x == 0.0f && y == 0.0f)
        return { 0.0f, -halfHeight };    // right behind us
    const float toSide = x == 0.0f ? 1.0e30f : halfWidth / std::fabs(x);
    const float toTop = y == 0.0f ? 1.0e30f : halfHeight / std::fabs(y);
    const float t = std::fmin(toSide, toTop);
    return { x * t, y * t };
}

#endif
