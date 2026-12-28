#ifndef _MAPICONS_H_
#define _MAPICONS_H_

#include <functional>
#include <vector>

// The row of icons that says what is in a sector: SectorInfoPane in src/WinTrek/sectormap.cpp has it, and so does the map of the
// Modern flying screen (src/WinTrek/sectormappanel.cpp). The rules take plain values and need only the standard library, so tests can call them.

// Bases or ships of one side with the same picture
template <typename Picture, typename Side>
struct MapIconGroup
{
    Picture picture;
    Side    side;
    int     count;
    int     order;
};

// Counts it with the others that look the same, or puts it before the first one with a higher order.
template <typename Picture, typename Side>
void AddMapIcon(std::vector<MapIconGroup<Picture, Side>>& groups, Picture picture, Side side, int order)
{
    for (auto& group : groups)
    {
        if (group.picture == picture && group.side == side)
        {
            ++group.count;
            return;
        }
    }
    auto before = groups.begin();
    while (before != groups.end() && before->order <= order)
        ++before;
    groups.insert(before, MapIconGroup<Picture, Side>{ picture, side, 1, order });
}

// Where an icon goes in the row. orderInSide is below 0x10000: the ship's type, or -1 for a base.
// The old row has the ships first, and ours last of the ships and of the bases, but the bases of side 0 come before our ships. The new
// one (picture 6 in the mockups of release-5-hud) is the other way around: the bases first, and ours first.
inline int GetMapIconOrder(bool bNewRow, bool bStation, bool bOurs, int idSide, int cSidesMax, int orderInSide)
{
    int place;
    if (bNewRow)
        place = (bStation ? 0 : cSidesMax + 1) + (bOurs ? 0 : idSide + 1);
    else
        place = (bStation ? cSidesMax : 0) + (bOurs ? cSidesMax : idSide);
    return place * 0x10000 + orderInSide;
}

// How many icons of these widths fit in a row, with a gap between them. If that isn't all of them, there is also room after
// them for a text such as "+3". Its width is asked with the number of icons that it stands for.
inline size_t FitMapIcons(const std::vector<float>& widths, float gap, float room, const std::function<float(int)>& fnMoreWidth)
{
    float all = 0.0f;
    for (float width : widths)
        all += width + gap;
    if (widths.empty() || all - gap <= room)
        return widths.size();

    size_t count = widths.size() - 1;
    float used = all - gap - widths.back();     // up to where the text goes: the gap after the last icon is part of it
    while (count > 0 && used + fnMoreWidth((int)(widths.size() - count)) > room)
    {
        --count;
        used -= widths[count] + gap;
    }
    return count;
}

#endif
