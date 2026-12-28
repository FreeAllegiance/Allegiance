#ifndef _MATCHSAVE_H_
#define _MATCHSAVE_H_

#include <string>

constexpr bool c_bSaveMatches = true;
constexpr int c_matchQuietMs = 1500;

struct MatchWait {
    int pilots = -1;
    int quiet = 0;
    bool done = false;
};

inline bool SaveDue(MatchWait& wait, int count, int elapsedMs, bool leaving, bool enabled = c_bSaveMatches)
{
    if (!enabled || wait.done)
        return false;
    if (count != wait.pilots) {
        wait.pilots = count;
        wait.quiet = 0;
    } else if (elapsedMs > 0) {
        wait.quiet = elapsedMs >= c_matchQuietMs - wait.quiet ? c_matchQuietMs : wait.quiet + elapsedMs;
    }
    wait.done = leaving || wait.quiet >= c_matchQuietMs;
    return wait.done;
}

inline std::string MatchLeaf(const std::string& utc, int serial, bool starred)
{
    if (serial < 0 || serial > 999 || utc.size() != 17 || utc.find_first_not_of("0123456789") != std::string::npos)
        return {};
    const int year = std::stoi(utc.substr(0, 4));
    const int month = std::stoi(utc.substr(4, 2));
    const int day = std::stoi(utc.substr(6, 2));
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int days[] = { 0, 31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (year < 2000 || month < 1 || month > 12 || day < 1 || day > days[month] ||
        utc.compare(8, 2, "23") > 0 || utc.compare(10, 2, "59") > 0 || utc.compare(12, 2, "59") > 0)
        return {};
    return utc + "-" + std::to_string(1000 + serial).substr(1) + (starred ? ".star.hrm" : ".hrm");
}

inline bool SplitMatchLeaf(const std::string& leaf, std::string& utc, int& serial, bool& starred)
{
    if (leaf.size() != 25 && leaf.size() != 30)
        return false;
    const std::string digits = leaf.substr(18, 3);
    if (digits.find_first_not_of("0123456789") != std::string::npos)
        return false;
    const int number = std::stoi(digits);
    const bool star = leaf.size() == 30;
    if (leaf != MatchLeaf(leaf.substr(0, 17), number, star))
        return false;
    utc = leaf.substr(0, 17);
    serial = number;
    starred = star;
    return true;
}

#endif
