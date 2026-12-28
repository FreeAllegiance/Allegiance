#ifndef _MATCHVIEW_H_
#define _MATCHVIEW_H_

#include "savedmatch.h"

#include <algorithm>
#include <numeric>

constexpr bool c_bOpenMatch = true;

inline std::string MatchOutcome(MatchResult result)
{
    switch (result) {
    case MatchResult::Won: return "Won";
    case MatchResult::Lost: return "Lost";
    case MatchResult::Draw: return "Draw";
    default: return "Finished";
    }
}

inline std::vector<int> MatchPilotOrder(const SavedMatch& match)
{
    std::vector<int> order(match.pilots.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&match](int a, int b) {
        return match.pilots[a].points > match.pilots[b].points;
    });
    return order;
}

inline std::vector<int> MatchTeamOrder(const SavedMatch& match)
{
    std::vector<int> order(match.teams.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&match](int a, int b) {
        return match.teams[a].kills > match.teams[b].kills;
    });
    return order;
}

inline std::string MatchOpenLabel(bool saved, bool enabled = c_bOpenMatch)
{
    return saved && enabled ? "Open match" : "";
}

#endif
