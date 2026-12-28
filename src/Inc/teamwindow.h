#ifndef _TEAMWINDOW_H_
#define _TEAMWINDOW_H_

#include <string>

constexpr bool c_bLargeTeams = true;

inline bool ShowTeamWindow(bool requested, bool shortList, bool open, bool on = c_bLargeTeams);
inline std::string TeamClock(int seconds);
inline std::string TeamKills(bool human, int kills);

inline bool ShowTeamWindow(bool requested, bool shortList, bool open, bool on)
{
    return on && requested && open && !shortList;
}

inline std::string TeamClock(int seconds)
{
    if (seconds < 0)
        seconds = 0;
    return "Match time " + std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60);
}

inline std::string TeamKills(bool human, int kills)
{
    return human ? std::to_string(kills) : "";
}

#endif
