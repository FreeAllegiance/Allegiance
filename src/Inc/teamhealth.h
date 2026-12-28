#ifndef _TEAMHEALTH_H_
#define _TEAMHEALTH_H_

#include <string>

constexpr bool c_bTeamHealth = true;

inline int TeamHull(bool ours, bool current, float fraction, bool on = c_bTeamHealth);
inline bool TeamHit(int before, int now, int elapsedMs);
inline std::string TeamFigures(int bases, int kills, int research);

inline int TeamHull(bool ours, bool current, float fraction, bool on)
{
    if (!on || !ours || !current)
        return -1;
    if (fraction <= 0)
        return 0;
    return fraction >= 1 ? 100 : (int)(fraction * 100 + 0.5f);
}

inline bool TeamHit(int before, int now, int elapsedMs)
{
    return now >= 0 && before > now && elapsedMs >= 0 && elapsedMs < 3000;
}

inline std::string TeamFigures(int bases, int kills, int research)
{
    std::string figures = std::to_string(bases) + (bases == 1 ? " base, " : " bases, ");
    figures += std::to_string(kills) + (kills == 1 ? " kill" : " kills");
    if (research >= 0)
        figures += ", " + std::to_string(research) + " research running";
    return figures;
}

#endif
