#ifndef _POINTNAME_H_
#define _POINTNAME_H_

#include "steadynames.h"
#include <string>
#include <vector>

constexpr bool c_bPointName = true;
constexpr float c_pointRing = 24.0f;

struct PointCandidate
{
    float x, y, radius;
    bool visible;
};

inline int PointNameIndex(const std::vector<PointCandidate>& items, float x, float y, float minimum)
{
    int best = -1;
    float nearest = FLT_MAX;
    for (size_t i = 0; i < items.size(); ++i)
    {
        const PointCandidate& item = items[i];
        if (!item.visible)
            continue;
        const float r = std::max(item.radius, minimum);
        if (x < item.x - r || x > item.x + r || y < item.y - r || y > item.y + r)
            continue;
        const float dx = item.x - x, dy = item.y - y;
        const float distance = dx * dx + dy * dy;
        if (distance <= nearest)
        {
            nearest = distance;
            best = (int)i;
        }
    }
    return best;
}

inline std::string PointNameText(const std::string& name, const std::string& material)
{
    return name.empty() || material.empty() ? name : name + ", " + material;
}

inline bool PointNamePlace(float x, float y, float width, float height, float screenWidth, float screenHeight,
                           const std::vector<NameArea>& panels, float gap, float& left, float& top)
{
    if (width <= 0 || height <= 0 || width > screenWidth || height > screenHeight)
        return false;
    left = KeepBetween(x - width / 2, width, 0, screenWidth);
    std::vector<NameArea> areas = panels;
    areas.push_back({ 0, screenHeight + gap, screenWidth, FLT_MAX });
    return PlacePointedName(left + width / 2, y, width, height, areas, gap, top);
}

inline bool PointerNames(bool bMouseIn, bool bFlying, bool bCursorShows)
{
    return bMouseIn && (!bFlying || bCursorShows);
}

#endif
