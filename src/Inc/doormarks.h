#ifndef _DOORMARKS_H_
#define _DOORMARKS_H_

#include <cmath>
#include <vector>

constexpr bool c_bDoorMarks = true;

struct DoorMark
{
    bool show = false;
    float x = 0, y = 0;   // middle of the button in window pixels, y down
};

inline DoorMark PlaceDoorMark(bool bInFront, float x, float y, float width, float height,
                              float reach, float left, float top, float right, float bottom,
                              bool bOn = c_bDoorMarks)
{
    x = width * 0.5f + x;
    y = height * 0.5f - y;
    if (bOn && bInFront && left < right && top < bottom &&
        x - reach >= left && x + reach <= right && y - reach >= top && y + reach <= bottom)
        return { true, x, y };
    return {};
}

// Whether every two doors that show are at least this far from each other
inline bool DoorMarksApart(const std::vector<DoorMark>& marks, float reach)
{
    for (size_t i = 0; i < marks.size(); ++i) {
        for (size_t j = i + 1; j < marks.size(); ++j) {
            const float dx = marks[j].x - marks[i].x, dy = marks[j].y - marks[i].y;
            if (marks[i].show && marks[j].show && dx * dx + dy * dy < reach * reach)
                return false;
        }
    }
    return true;
}

inline void SpreadDoorMarks(std::vector<DoorMark>& marks, float reach)
{
    // Moving a pair apart can bring one of them up against its neighbour.
    for (int pass = 0; pass < 32; ++pass) {
        bool moved = false;
        for (size_t i = 0; i < marks.size(); ++i) {
            DoorMark& a = marks[i];
            if (!a.show)
                continue;
            for (size_t j = i + 1; j < marks.size(); ++j) {
                DoorMark& b = marks[j];
                if (!b.show)
                    continue;
                const float dx = b.x - a.x, dy = b.y - a.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance >= 2 * reach)
                    continue;
                const float shift = reach - distance * 0.5f;
                const float x = distance > 0 ? dx / distance * shift : reach;
                const float y = distance > 0 ? dy / distance * shift : 0;
                a.x -= x;
                a.y -= y;
                b.x += x;
                b.y += y;
                moved = true;
            }
        }
        if (!moved)
            break;
    }
}

#endif
