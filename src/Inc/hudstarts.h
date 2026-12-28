#ifndef _HUDSTARTS_H_
#define _HUDSTARTS_H_

#include <vector>

constexpr bool c_bHudStarts = true;

enum class HudStart { Pilot, Commander, Classic };

struct HudStartValues
{
    int style;
    int size;
    int bars;
    std::vector<int> grounds;
};

inline HudStartValues GetHudStart(HudStart start, bool enabled = c_bHudStarts)
{
    if (enabled) {
        switch (start) {
            case HudStart::Pilot:     return { 6, 100, 100, std::vector<int>(11, 100) };
            case HudStart::Commander: return { 6, 75, 70, { 10, 10, 10, 10, 10, 100, 100, 10, 0, 10, 10 } };
            case HudStart::Classic:   return { 0, 100, 100, std::vector<int>(11, 0) };
        }
    }
    return { -1, 0, 0, {} };
}

inline bool MatchesHudStart(const HudStartValues& start, int style, const std::vector<int>& sizes,
                            int bars, const std::vector<int>& grounds)
{
    if (start.style < 0 || start.style != style || start.bars != bars || start.grounds != grounds)
        return false;
    for (int size : sizes)
        if (size != start.size)
            return false;
    return true;
}

#endif
