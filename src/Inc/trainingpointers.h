#ifndef _TRAININGPOINTERS_H_
#define _TRAININGPOINTERS_H_

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include "aimshapes.h"
#include "markernames.h"

// The training pointers of the Modern flying screen (RenderModernTrainingOverlay in src/WinTrek/indicator.cpp): the words, and where the line and
// the words go. Everything here is in pixels of the window, down from its top left corner, as the scripts of the panels measure.
// The rules take plain values and need only the standard library, so tests can call them.

// Classic's words are all capitals. These are the same words as in the picture: "Throttle gauge". The names of keys and "HUD" stay as they are.
inline std::string GetPointerWords(const std::string& strClassic)
{
    std::string strWords = strClassic;
    bool bFirst = true;
    for (size_t start = 0; start < strWords.size();)
    {
        size_t end = start;
        while (end < strWords.size() && std::isalpha((unsigned char)strWords[end]))
            ++end;
        if (end == start)
        {
            ++start;
            continue;
        }
        const bool bKeep = end - start == 1 || strWords.compare(start, end - start, "HUD") == 0;
        for (size_t i = start + (bFirst ? 1 : 0); i < end && !bKeep; ++i)
            strWords[i] = (char)std::tolower((unsigned char)strWords[i]);
        bFirst = false;
        start = end;
    }
    return strWords;
}

// Where the dot is, and where the line from there turns level (places.point_at in ../Artwork/flying/places.lua). For the words of an instruction,
// which point at nothing: their middle, and the first and the last row that they may have.
struct PointerPlace
{
    float x;
    float y;
    float xBend;
    float yBend;
};

// 1 in the design for a window of 1024 by 768, as places.scale in that file
inline float GetPointerScale(float widthWindow, float heightWindow)
{
    return GetAimScale(widthWindow, heightWindow) * (widthWindow < 1.5f * heightWindow ? 1366.0f / 1024.0f : 1.0f);
}

inline float GetPointerDotRadius(float scale)
{
    return std::fmax(3.7f * scale, 3.0f);
}

// For the marks in the middle of the window, which no script draws. radius is how far the mark goes from there. The line goes up between the round
// gauges and over the name of the one at the left (gauges.lua).
inline PointerPlace GetPointerAtMiddle(float radius, float widthWindow, float heightWindow)
{
    const float scale = GetAimScale(widthWindow, heightWindow);
    const float xWay = -70.0f, yWay = -150.0f, length = std::hypot(xWay, yWay);
    const float reach = radius * scale + GetPointerDotRadius(GetPointerScale(widthWindow, heightWindow));
    const float x = widthWindow / 2.0f, y = heightWindow / 2.0f;
    return { x + xWay / length * reach, y + yWay / length * reach, x + xWay * scale, y + yWay * scale };
}

struct PointerLayout
{
    float xEnd;     // where the level part of the line ends, at the box with the words
    float xBox;     // the top left corner of that box, in whole pixels
    float yBox;
};

// The words come after the line, on the side that it goes to, with their middle at its height. They stay in the window, and then the level part
// gets shorter.
inline PointerLayout GetPointerLayout(const PointerPlace& place, float widthBox, float heightBox, float widthWindow, float heightWindow, float scale)
{
    const float side = place.xBend < place.x ? -1.0f : 1.0f;
    const float edge = std::floor(4.0f * scale);
    PointerLayout layout;
    layout.xEnd = place.xBend + side * 29.0f * scale;
    layout.xBox = std::floor(KeepBetween(side > 0.0f ? layout.xEnd : layout.xEnd - widthBox, widthBox, edge, widthWindow - edge) + 0.5f);
    layout.yBox = std::floor(KeepBetween(place.yBend - heightBox / 2.0f, heightBox, edge, heightWindow - edge) + 0.5f);
    layout.xEnd = side > 0.0f ? layout.xBox : layout.xBox + widthBox;
    if (side * (layout.xEnd - place.xBend) < 0.0f)
        layout.xEnd = place.xBend;
    return layout;
}

// The first row of an instruction. It stays where Classic has it, this far under the middle of the window, unless a panel is there.
const float c_yInstruction = 172.0f;

inline float GetInstructionTop(const PointerPlace* proom, float heightBox, float heightWindow)
{
    const float top = std::floor(heightWindow / 2.0f + c_yInstruction);
    return std::floor(proom ? KeepBetween(top, heightBox, proom->y, proom->yBend) : top);
}

#endif
