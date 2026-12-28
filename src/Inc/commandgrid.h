#ifndef _COMMANDGRID_H_
#define _COMMANDGRID_H_

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

// The ground of the command view in the Modern style: "command-view-flight" in the mockups of release-10-command. src/WinTrek/cmdview.cpp draws it.
// x grows to the east and y to the north, from the middle of the sector. The rules need only the standard library, so tests can call them.

enum class GridLineKind
{
    Minor,
    Major,
    Edge,       // the circle around the sector
    Letter,     // of NORTH, which lies on the ground so that players can say where something is however the view is turned
};

struct GridLine
{
    float           x1, y1, x2, y2;
    GridLineKind    kind;
};

// The lines are where the old grid has them, because players measure distances with it: cSegments from side to side, and every fifth is a major one.
inline std::vector<GridLine> GetCommandGrid(float radius, int cSegments)
{
    const int c_perMajor = 5, c_edge = 120;
    const float c_pi = 3.14159265f;
    std::vector<GridLine> lines;

    for (int segment = 1; segment < cSegments; ++segment)
    {
        const float place = (float(segment) / cSegments - 0.5f) * 2.0f * radius;
        const float reach = std::sqrt(std::fmax(radius * radius - place * place, 0.0f));
        const GridLineKind kind = segment % c_perMajor == 0 ? GridLineKind::Major : GridLineKind::Minor;
        lines.push_back({ place, -reach, place, reach, kind });
        lines.push_back({ -reach, place, reach, place, kind });
    }

    for (int i = 0; i < c_edge; ++i)
    {
        const float angle1 = 2.0f * c_pi * i / c_edge, angle2 = 2.0f * c_pi * (i + 1) / c_edge;
        lines.push_back({ radius * std::cos(angle1), radius * std::sin(angle1), radius * std::cos(angle2), radius * std::sin(angle2), GridLineKind::Edge });
    }

    // a letter is 1 high and 0.7 wide
    typedef std::vector<std::vector<std::pair<float, float>>> Strokes;
    const Strokes letters[] = {
        { { { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 0.7f, 0.0f }, { 0.7f, 1.0f } } },
        { { { 0.2f, 0.0f }, { 0.0f, 0.2f }, { 0.0f, 0.8f }, { 0.2f, 1.0f }, { 0.5f, 1.0f }, { 0.7f, 0.8f }, { 0.7f, 0.2f }, { 0.5f, 0.0f }, { 0.2f, 0.0f } } },
        { { { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 0.5f, 1.0f }, { 0.7f, 0.85f }, { 0.7f, 0.63f }, { 0.5f, 0.48f }, { 0.0f, 0.48f } }, { { 0.4f, 0.48f }, { 0.7f, 0.0f } } },
        { { { 0.0f, 1.0f }, { 0.7f, 1.0f } }, { { 0.35f, 1.0f }, { 0.35f, 0.0f } } },
        { { { 0.0f, 0.0f }, { 0.0f, 1.0f } }, { { 0.7f, 0.0f }, { 0.7f, 1.0f } }, { { 0.0f, 0.5f }, { 0.7f, 0.5f } } },
    };
    const float height = radius * 0.055f, step = height * 1.15f;
    const float left = -(step * 4.0f + height * 0.7f) / 2.0f, bottom = radius * 0.86f;
    for (int letter = 0; letter < 5; ++letter)
    {
        const float start = left + step * letter;
        for (const auto& stroke : letters[letter])
        {
            for (size_t i = 1; i < stroke.size(); ++i)
                lines.push_back({ start + stroke[i - 1].first * height, bottom + stroke[i - 1].second * height,
                                  start + stroke[i].first * height, bottom + stroke[i].second * height, GridLineKind::Letter });
        }
    }
    return lines;
}

// The dashes of a line of this length: where each starts and ends. A line with more than cMost dashes gets longer ones instead. It always starts and
// ends with a dash, so that one can see what it leads to.
inline std::vector<std::pair<float, float>> GetDashes(float length, float dash, float gap, int cMost)
{
    std::vector<std::pair<float, float>> dashes;
    if (!(length > 0.0f) || !(dash > 0.0f) || !(gap > 0.0f) || cMost < 1)
        return dashes;

    const float wanted = std::fmin((length + gap) / (dash + gap), float(cMost));
    const int count = std::max(1, (int)(wanted + 0.5f));
    if (count == 1)
    {
        dashes.push_back({ 0.0f, length });
        return dashes;
    }
    // count dashes and count - 1 gaps, in the same proportion
    const float stretch = length / (count * dash + (count - 1) * gap);
    for (int i = 0; i < count; ++i)
    {
        const float start = i * (dash + gap) * stretch;
        dashes.push_back({ start, i == count - 1 ? length : start + dash * stretch });
    }
    return dashes;
}

#endif
