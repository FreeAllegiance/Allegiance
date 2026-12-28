#ifndef _CHARTDETAILS_H_
#define _CHARTDETAILS_H_

#include <string>

constexpr bool c_bLargeChart = true;

inline std::string GetChartCounts(int sectors, int links, bool enabled = c_bLargeChart)
{
    if (!enabled)
        return {};
    return std::to_string(sectors) + (sectors == 1 ? " sector, " : " sectors, ")
        + std::to_string(links) + (links == 1 ? " aleph" : " alephs");
}

inline int ChartDetailId(int picked, int pointed, int home, bool enabled = c_bLargeChart)
{
    if (enabled && picked != -1)
        return picked;
    return pointed != -1 ? pointed : picked != -1 ? picked : home;
}

inline bool SameChartSpot(float dx, float dy, int width, int height, bool enabled = c_bLargeChart)
{
    return enabled && width > 0 && height > 0
        && dx >= -width * 0.5f && dx <= width * 0.5f
        && dy >= -height * 0.5f && dy <= height * 0.5f;
}

#endif
