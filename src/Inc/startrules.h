#ifndef _STARTRULES_H_
#define _STARTRULES_H_

// What has to be right before a match starts. The server decides (src/FedSrv/readycheck.cpp), for each way a match can start, and the
// game's own screens only say the same beforehand. Plain values and the standard library, so tests can call them.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// Somebody alone, or a game with only one team open, can always start: sizes and balance need two teams.
inline bool StartsAtAnySize(int cOpenTeams, int cPlayers)
{
    return cPlayers >= 1 && (cPlayers == 1 || cOpenTeams == 1);
}

// The last seconds in a waiting room, once everyone has been asked: they all see 3, 2, 1, and at zero the match starts for all of them
constexpr float c_secondsToMatch = 3.0f;

// Off: the match starts as soon as everyone has been asked, without a waiting room count. For the server and the game.
constexpr bool c_bMatchCountdown = false;

// Which number that is, with this long to go. The 1 stays for a moment if the start is late, and 0 is none.
inline int GetMatchCount(float secondsLeft)
{
    if (secondsLeft <= -1.0f)
        return 0;
    return std::min(std::max((int)std::ceil(secondsLeft), 1), (int)c_secondsToMatch);
}

// Three, two, one in the hangar (roadmap item 15): the match has started, everyone is in the hangar of their base, and Launch opens for all of
// them at zero. Not in a waiting room. A game can be played without it (Feature::HangarCount). The hangar takes about two seconds to appear, and
// the numbers begin at 3 after that.
constexpr float c_secondsInHangar = 5.0f;

// The server and the game both wait for the count in the hangar.
constexpr bool c_bHangarCount = true;

// The clocks of the server and a player differ a little, so the server lets a ship go this much early
constexpr float c_secondsLaunchEarly = 0.25f;

// How long Launch stays shut, 0 when it is open. bCounts: a real match with this rule. secondsPlayed: since the match started
inline float GetSecondsToLaunch(bool bCounts, float secondsPlayed)
{
    return bCounts ? std::min(std::max(c_secondsInHangar - secondsPlayed, 0.0f), c_secondsInHangar) : 0.0f;
}

// The number that shows, and 0 for none
inline int GetHangarNumber(float secondsToLaunch)
{
    return std::min((int)std::ceil(secondsToLaunch), 3);
}

// What the server asks
inline bool CanLaunchYet(bool bCounts, float secondsPlayed)
{
    return GetSecondsToLaunch(bCounts, secondsPlayed) <= c_secondsLaunchEarly;
}

inline std::string CountPlayers(int count)
{
    return std::to_string(count) + (count == 1 ? " player" : " players");
}

// A team that is too small or too large, with the owner's own number
inline std::string GetTooSmallText(const std::string& strTeam, int cPlayers, int cSmallest)
{
    return strTeam + " has " + CountPlayers(cPlayers) + " and needs " + std::to_string(cSmallest);
}

inline std::string GetTooLargeText(const std::string& strTeam, int cPlayers, int cLargest)
{
    return strTeam + " has " + CountPlayers(cPlayers) + " and can have " + std::to_string(cLargest);
}

inline std::string GetUnevenText(const std::string& strLargest, int cLargest, const std::string& strSmallest, int cSmallest, int cMostAhead)
{
    return strLargest + " has " + CountPlayers(cLargest) + " and " + strSmallest + " has " + std::to_string(cSmallest) + ", but a team may be only "
        + std::to_string(cMostAhead) + " ahead";
}

// A waiting room, where the server makes the teams: whether its players are enough for the smallest size of each open team. Empty if so.
// cInRoom: how many there are with those who weren't ready
inline std::string GetTooFewText(int cOpenTeams, int cSmallest, int cPlayers, int cInRoom)
{
    const int cNeeded = cOpenTeams * cSmallest;
    if (StartsAtAnySize(cOpenTeams, cPlayers) || cPlayers >= cNeeded)
        return "";
    return std::to_string(cOpenTeams) + " teams of at least " + std::to_string(cSmallest) + " need " + CountPlayers(cNeeded) + ", and "
        + (cPlayers < cInRoom ? "only " + std::to_string(cPlayers) + " of " + std::to_string(cInRoom) + (cPlayers == 1 ? " is ready" : " are ready")
            : std::to_string(cPlayers) + (cPlayers == 1 ? " is here" : " are here"));
}

// What everyone reads when a waiting room's ready check, or the countdown after it, is called off for want of ready players.
// cNeeded: how many ready ones it takes. With fewer players than that, it doesn't matter who was ready.
inline std::string GetCalledOffText(int cReady, int cPlayers, int cNeeded)
{
    if (cPlayers < cNeeded)
        return "Too few players are left. The match waits for more.";
    return "Only " + std::to_string(cReady) + " of " + std::to_string(cPlayers) + " players were ready. The match waits for more.";
}

// Who could command a team when the match starts
struct CommandCandidate
{
    int  rank = 1;
    bool bVolunteered = false;  // said "I'll command", or a commander gave them the team
    bool bDeclined = false;     // said "I won't command"
    bool bLeads = false;        // leads it now, as whoever was first on a team does
};

// Which of them does: whoever volunteered, and without anyone the highest rank. Somebody who declined only if everyone did. Of the
// same rank it is who leads now, and else who comes first. -1 for an empty team.
inline int PickMatchCommander(const std::vector<CommandCandidate>& candidates)
{
    int best = -1;
    auto IsBetter = [](const CommandCandidate& a, const CommandCandidate& b) {
        if (a.bVolunteered != b.bVolunteered)
            return a.bVolunteered;
        if (a.bDeclined != b.bDeclined)
            return b.bDeclined;
        return a.rank != b.rank ? a.rank > b.rank : a.bLeads && !b.bLeads;
    };
    for (size_t i = 0; i < candidates.size(); ++i) {
        if (best == -1 || IsBetter(candidates[i], candidates[best]))
            best = (int)i;
    }
    return best;
}

// The faction a team plays: what its commander chose, and without a choice, or with one that doesn't exist, the one it started with
inline int GetFactionAtStart(int chosen, bool bExists, int startedWith)
{
    return bExists ? chosen : startedWith;
}

// Whether everyone is told why the match doesn't start, or only who pressed Start. Pressing again and again shouldn't fill the chat.
inline bool TellsEveryone(float secondsSinceLast)
{
    return secondsSinceLast < 0.0f || secondsSinceLast >= 5.0f;
}

#endif
