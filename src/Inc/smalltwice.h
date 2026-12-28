#ifndef _SMALLTWICE_H_
#define _SMALLTWICE_H_

#include <cmath>

constexpr bool c_bSmallTwice = true;
enum class SectorPart { Other, Space, Title };

struct SectorTap
{
    SectorPart part = SectorPart::Other;
    int sector = -1;
    float x = 0, y = 0;
    unsigned time = 0;
};

inline bool SectorTwice(SectorTap& first, SectorTap next, bool isSmall, bool on = c_bSmallTwice)
{
    if (!on || !isSmall || next.sector < 0 || next.part == SectorPart::Other) {
        first = {};
        return false;
    }
    const bool twice = first.part == next.part && first.sector == next.sector
        && next.time - first.time < 250u
        && std::abs(next.x - first.x) <= 6 && std::abs(next.y - first.y) <= 6;
    first = twice ? SectorTap{} : next;
    return twice;
}

#endif
