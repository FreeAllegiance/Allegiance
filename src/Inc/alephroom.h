#ifndef _ALEPHROOM_H_
#define _ALEPHROOM_H_

#include "markernames.h"

constexpr bool c_bAlephRoom = true;
constexpr float c_alephLine = 2.5f;

inline bool MakeAlephRoom(MarkerNameBox& box, const std::vector<NameArea>& plates, const std::vector<NameArea>& panels,
                          const NameArea& window, float gap, float lastX, float lastY, bool enabled = c_bAlephRoom)
{
    if (!enabled || plates.empty())
        return false;

    if (!std::any_of(plates.begin(), plates.end(), [&box, gap](const NameArea& plate) {
        return box.xMin < plate.xMax + gap && plate.xMin - gap < box.xMax &&
               box.yMin < plate.yMax + gap && plate.yMin - gap < box.yMax;
    }))
        return false;

    std::vector<NameArea> areas;
    areas.reserve(plates.size() + panels.size());
    for (const NameArea& plate : plates)
        areas.push_back({ plate.xMin - gap, plate.yMin - gap, plate.xMax + gap, plate.yMax + gap });
    areas.insert(areas.end(), panels.begin(), panels.end());
    return MoveOffAreas(box, areas, window, lastX, lastY, 2 * gap);
}

inline float AlephLineAlpha(float dx, float dy, float alpha)
{
    return dx != 0 || dy != 0 ? alpha : 0.0f;
}

#endif
