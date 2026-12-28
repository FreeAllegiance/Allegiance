#ifndef _SMALLNAMES_H_
#define _SMALLNAMES_H_

#include <algorithm>
#include <cstddef>
#include <vector>

struct SmallMapThing { float x, y, half, width; int weight; };
struct SmallMapName { bool shown; float x, y; };

inline std::vector<SmallMapName> PlaceSmallNames(const std::vector<SmallMapThing>& things, float line,
    float left, float bottom, float right, float top)
{
    struct Box { float x1, y1, x2, y2; };
    std::vector<Box> taken;
    std::vector<std::size_t> order;
    std::vector<SmallMapName> names(things.size());
    for (std::size_t i = 0; i < things.size(); ++i) {
        const SmallMapThing& t = things[i];
        taken.push_back({ t.x - t.half, t.y - t.half, t.x + t.half, t.y + t.half });
        if (t.weight > 0 && t.width > 0 && t.width <= right - left && line > 0 && line <= top - bottom)
            order.push_back(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return things[a].weight > things[b].weight;
    });

    for (std::size_t i : order) {
        const SmallMapThing& t = things[i];
        const float gap = t.half + 3.0f;
        const float x = std::max(left, std::min(right - t.width, t.x - t.width / 2));
        const float y = std::max(bottom, std::min(top - line, t.y - line / 2));
        auto place = [&](float x1, float y1) {
            const Box box = { x1, y1, x1 + t.width, y1 + line };
            if (x1 < left || y1 < bottom || box.x2 > right || box.y2 > top)
                return false;
            for (const Box& other : taken)
                if (x1 < other.x2 && box.x2 > other.x1 && y1 < other.y2 && box.y2 > other.y1)
                    return false;
            taken.push_back(box);
            names[i] = { true, x1, y1 };
            return true;
        };
        if (place(x, t.y - gap - line) || place(x, t.y + gap) || place(t.x + gap, y))
            continue;
        place(t.x - gap - t.width, y);
    }
    return names;
}

#endif
