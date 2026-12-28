#ifndef _TEAMCHOICES_H_
#define _TEAMCHOICES_H_

#include <string>

constexpr bool c_bTeamChoices = true;

struct TeamChoice {
    bool other = false;    // a valid selection other than self
    bool ours = false;
    bool human = false;
    bool request = false;
    bool training = false;
    bool wing = false;     // our wing is valid and different
    bool leaderAllowed = false;
};

// Buttons 0 order, 1 message, 2 invite, 3 hand over.
inline bool CanTeamChoice(int button, const TeamChoice& who, bool on = c_bTeamChoices)
{
    if (!on || !who.other || who.request || who.training)
        return false;
    switch (button) {
    case 0: return who.ours;
    case 1: return who.human;
    case 2: return who.ours && who.human && who.wing;
    case 3: return who.ours && who.human && who.leaderAllowed;
    default: return false;
    }
}

inline std::string TeamVote(bool take, bool playing, bool waiting, bool leader, bool training, bool on = c_bTeamChoices)
{
    if (!on || training || (take && leader))
        return {};
    if (waiting)
        return take ? "#command" : "";
    if (!playing)
        return {};
    return take ? "#mutiny" : "#resign";
}

inline bool CanTeamFollow(bool allowed, bool visibleHere, bool movingView, bool following)
{
    return allowed && visibleHere && movingView && !following;
}

#endif
