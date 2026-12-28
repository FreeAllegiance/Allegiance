#ifndef _MATCHFIND_H_
#define _MATCHFIND_H_

#include "savedmatch.h"
#include <algorithm>
#include <string>
#include <vector>

constexpr bool c_bFindMatches = true;
constexpr int c_matchQuery = 64;

enum class MatchFilter { All, Won, Lost, Starred };

inline bool MatchFits(const SavedMatch& match, bool star, MatchFilter filter, const std::string& query,
    bool enabled = c_bFindMatches)
{
    if (!enabled)
        return true;
    if (query.size() > c_matchQuery || (filter == MatchFilter::Won && match.result != MatchResult::Won) ||
        (filter == MatchFilter::Lost && match.result != MatchResult::Lost) || (filter == MatchFilter::Starred && !star))
        return false;

    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c; };
    auto contains = [&](const std::string& name) {
        return std::search(name.begin(), name.end(), query.begin(), query.end(),
            [lower](char a, char b) { return lower(a) == lower(b); }) != name.end();
    };
    if (query.empty() || contains(match.map))
        return true;
    for (const auto& pilot : match.pilots)
        if (contains(pilot.name))
            return true;
    return false;
}

inline bool EditMatchQuery(std::string& query, int ch)
{
    if (ch == 8 && !query.empty())
        query.pop_back();
    else if (ch >= 32 && ch <= 126 && query.size() < c_matchQuery)
        query += (char)ch;
    else
        return false;
    return true;
}

inline int PickMatch(const std::vector<std::string>& keys, const std::string& selected)
{
    auto found = std::find(keys.begin(), keys.end(), selected);
    return found == keys.end() ? (keys.empty() ? -1 : 0) : (int)(found - keys.begin());
}

#endif
