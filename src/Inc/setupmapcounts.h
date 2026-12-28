#ifndef _SETUPMAPCOUNTS_H_
#define _SETUPMAPCOUNTS_H_

#include <queue>
#include <string>
#include <utility>
#include <vector>

constexpr bool c_bSetupMapCounts = true;

struct SetupMapCounts
{
    int sectors = 0, alephs = 0, jumps = -1;
};

inline SetupMapCounts CountSetupMap(int sectors, const std::vector<std::pair<int, int>>& links,
                                    const std::vector<int>& first, const std::vector<int>& second,
                                    bool enabled = c_bSetupMapCounts)
{
    SetupMapCounts counts;
    if (!enabled || sectors <= 0)
        return counts;

    counts.sectors = sectors;
    auto valid = [sectors](int i) { return i >= 0 && i < sectors; };
    std::vector<std::vector<int>> neighbors(sectors);
    for (const auto& link : links) {
        if (!valid(link.first) || !valid(link.second))
            continue;
        ++counts.alephs;
        neighbors[link.first].push_back(link.second);
        neighbors[link.second].push_back(link.first);
    }

    std::vector<int> distance(sectors, -1);
    std::queue<int> pending;
    for (int start : first) {
        if (valid(start) && distance[start] < 0) {
            distance[start] = 0;
            pending.push(start);
        }
    }
    while (!pending.empty()) {
        int here = pending.front();
        pending.pop();
        for (int next : neighbors[here]) {
            if (distance[next] < 0) {
                distance[next] = distance[here] + 1;
                pending.push(next);
            }
        }
    }
    for (int end : second) {
        if (valid(end) && distance[end] >= 0 && (counts.jumps < 0 || distance[end] < counts.jumps))
            counts.jumps = distance[end];
    }
    return counts;
}

inline std::string SetupMapText(const SetupMapCounts& counts)
{
    if (counts.sectors <= 0)
        return {};

    std::string text = std::to_string(counts.sectors) + (counts.sectors == 1 ? " sector" : " sectors");
    text += " / " + std::to_string(counts.alephs) + (counts.alephs == 1 ? " aleph" : " alephs");
    if (counts.jumps >= 0)
        text += " / " + std::to_string(counts.jumps) + (counts.jumps == 1 ? " jump" : " jumps");
    return text;
}

#endif
