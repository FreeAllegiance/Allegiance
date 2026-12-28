#ifndef _ARCGAUGE_H_
#define _ARCGAUGE_H_

#include <algorithm>
#include <cmath>

// The shape of a round gauge: an arc of segments that fill one after another (src/ui/ns_gauge.hpp draws it).
// They take plain values and need only the standard library, so tests can call them.
//
// Angles are in degrees, as GDI+ has them: 0 is to the right, and they grow clockwise. A gauge starts where it is filled first,
// and its sweep is below zero if it fills counterclockwise.

// How much of a segment is filled, 0 to 1. The first one to fill is 0. A fraction that isn't a number fills nothing.
inline float GetSegmentFill(float fraction, int iSegment, int cSegments)
{
    const float fill = fraction * cSegments - iSegment;
    return fill > 0.0f ? std::min(fill, 1.0f) : 0.0f;
}

// How wide the bars of the Modern flying screen are, in percent of what they were on December 24, 2026 ("BarWidth" in config.json, which the
// game reads when it starts). 75, 55 and 35 are the three to choose from. For ../Artwork/flying/gauges.lua it is a part of 1.
const int c_barWidthPercent = 55;

inline float GetBarWidth(int percent)
{
    return std::max(10, std::min(percent, 100)) / 100.0f;
}

struct ArcSegment
{
    float start;
    float sweep;    // below zero if the gauge's is
};

// Where a segment is. The gaps are between segments only, so the first one starts and the last one ends with the gauge.
inline ArcSegment GetSegmentArc(float start, float sweep, float gap, int iSegment, int cSegments)
{
    const float direction = sweep < 0.0f ? -1.0f : 1.0f;
    const float length = std::max(0.0f, (std::fabs(sweep) - gap * (cSegments - 1)) / cSegments);
    return { start + direction * iSegment * (length + gap), direction * length };
}

struct ArcBox
{
    float left, top, right, bottom;
};

// The smallest box around a part of a ring. The angles are those of an ArcSegment.
inline ArcBox GetArcBox(float xCenter, float yCenter, float innerRadius, float outerRadius, const ArcSegment& arc)
{
    const float low = std::min(arc.start, arc.start + arc.sweep);
    const float high = std::max(arc.start, arc.start + arc.sweep);
    ArcBox box = { xCenter, yCenter, xCenter, yCenter };
    bool bFirst = true;
    const auto add = [&](float angle, float radius) {
        const float x = xCenter + radius * std::cos(angle * 0.01745329252f);
        const float y = yCenter + radius * std::sin(angle * 0.01745329252f);
        box.left = bFirst ? x : std::min(box.left, x);
        box.top = bFirst ? y : std::min(box.top, y);
        box.right = bFirst ? x : std::max(box.right, x);
        box.bottom = bFirst ? y : std::max(box.bottom, y);
        bFirst = false;
    };
    for (const float angle : { low, high })
    {
        add(angle, innerRadius);
        add(angle, outerRadius);
    }
    // It reaches furthest where it is straight to the right, down, left or up
    for (float angle = 90.0f * std::ceil(low / 90.0f); angle < high; angle += 90.0f)
    {
        add(angle, outerRadius);
    }
    return box;
}

#endif
