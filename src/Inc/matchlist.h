#ifndef _MATCHLIST_H_
#define _MATCHLIST_H_

#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

constexpr bool c_bMatchList = true;
constexpr int c_keepMatches = 100;
constexpr int c_matchPage = 7;

struct MatchItem {
    std::string key;
    bool star = false;
};

inline std::vector<int> NewestMatches(const std::vector<MatchItem>& items)
{
    std::vector<int> order(items.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&items](int a, int b) {
        return items[a].key > items[b].key;
    });
    return order;
}

inline std::vector<int> ExpiredMatches(const std::vector<MatchItem>& items, bool complete, bool enabled = c_bMatchList)
{
    if (!enabled || !complete || items.size() <= c_keepMatches)
        return {};
    const auto order = NewestMatches(items);
    std::vector<int> expired;
    for (size_t i = 1; i < order.size(); ++i) {
        if (items[order[i]].key == items[order[i - 1]].key)
            return {};
        if (i >= c_keepMatches && !items[order[i]].star)
            expired.push_back(order[i]);
    }
    return expired;
}

inline int MatchPageStart(int count, int page)
{
    if (count <= 0 || page <= 0)
        return 0;
    return (std::min)(page, (count - 1) / c_matchPage) * c_matchPage;
}

inline std::string SkippedMatches(int count)
{
    return count <= 0 ? "" : "Skipped " + std::to_string(count) + (count == 1 ? " file" : " files");
}

#endif
