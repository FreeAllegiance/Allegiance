#ifndef _SETUPRULES_H_
#define _SETUPRULES_H_

// The rules of the team screen and game setup in the new look (src/WinTrek/setupscreen.cpp). They take plain values and need nothing else
// of the game, so tests can call them. What starts a game is still up to the server and the classic screens: this only says it.
#include "startrules.h"
#include <algorithm>
#include <string>
#include <vector>

// A team that is switched on
struct SetupTeam
{
    int  cPlayers = 0;
    int  rank = 0;              // of everyone on it together
    bool bReady = false;
    bool bCommander = false;
    bool bRandomFaction = false;
};

struct SetupFacts
{
    std::vector<SetupTeam> teams;
    int  cPlayers = 0;          // on all teams, or in the waiting room
    int  minPerTeam = 1;
    int  maxPerTeam = 100;
    int  maxImbalance = 0x7fff; // how many more players a team may have
    bool bByRank = false;       // that depends on the ranks instead
    int  rankThreshold = 0;
    bool bWaitingRoom = false;  // everyone flies on one team, and the server makes the teams when the match starts
    bool bReadyCheck = false;   // which it does after asking everyone whether they are ready
    int  cReady = 0;
};

struct SetupCheck
{
    std::string strLabel;
    std::string strValue;
    bool        bDone = false;
};

enum { c_cSetupChecks = 5 };

// "Both teams", "All 3 teams" or "1 of 2 teams"
inline std::string CountTeams(int count, int cTeams)
{
    return count < cTeams ? std::to_string(count) + " of " + std::to_string(cTeams) + " teams"
        : cTeams == 2 ? "Both teams" : cTeams == 1 ? "The team" : "All " + std::to_string(cTeams) + " teams";
}

// What a match needs, always the same five in this order. Without a waiting room, they are done exactly when nothing keeps the game from
// starting (TeamScreen::GetStartBlockers). Somebody alone, or with one team, can always start (startrules.h).
inline std::vector<SetupCheck> GetSetupChecks(const SetupFacts& facts)
{
    const int cTeams = (int)facts.teams.size();
    const int cNeeded = facts.minPerTeam * cTeams;
    const bool bAnySize = StartsAtAnySize(cTeams, facts.cPlayers);
    bool bTooFew = facts.bWaitingRoom && facts.cPlayers < cNeeded;
    bool bTooMany = false;
    int cFewest = facts.maxPerTeam, cMost = 0;
    int lowest = 1000000, highest = 1;
    int cReady = 0, cCommanders = 0, cRandom = 0;
    for (const SetupTeam& team : facts.teams) {
        if (!facts.bWaitingRoom) {
            bTooFew = bTooFew || team.cPlayers < facts.minPerTeam;
            bTooMany = bTooMany || team.cPlayers > facts.maxPerTeam;
        }
        cFewest = std::min(cFewest, team.cPlayers);
        cMost = std::max(cMost, team.cPlayers);
        lowest = std::min(lowest, team.rank);
        highest = std::max(highest, team.rank);
        cReady += team.bReady ? 1 : 0;
        cCommanders += team.bCommander ? 1 : 0;
        cRandom += team.bRandomFaction ? 1 : 0;
    }

    if (bAnySize)
        bTooFew = bTooMany = false;

    const std::string strPlayers = std::to_string(facts.cPlayers);
    const bool bBalanced = facts.bWaitingRoom || bAnySize
        || (facts.bByRank ? highest - lowest <= facts.rankThreshold : cFewest + facts.maxImbalance >= cMost);
    std::vector<SetupCheck> checks;
    checks.push_back({ "Players",
        bTooMany ? "Too many on a team" : !bTooFew ? strPlayers
            : facts.cPlayers < cNeeded ? strPlayers + ", needs " + std::to_string(cNeeded) : "Too few on a team",
        !bTooFew && !bTooMany });
    checks.push_back({ "Teams", facts.bWaitingRoom ? "Made at the start" : bBalanced ? "Balanced" : "Not balanced", bBalanced });
    // after a waiting room the highest rank commands a team that nobody asked for
    checks.push_back({ "Commanders", cCommanders != 0 ? CountTeams(cCommanders, cTeams) : facts.bWaitingRoom ? "The highest ranks" : "Nobody yet",
        cCommanders == cTeams || facts.bWaitingRoom || bAnySize });
    checks.push_back({ "Factions", cRandom == 0 ? "All chosen" : cRandom == cTeams ? "All random" : std::to_string(cRandom) + " random", true });
    if (!facts.bWaitingRoom)
        checks.push_back({ "Ready", cReady != 0 ? CountTeams(cReady, cTeams) : bAnySize ? "Not needed" : "Nobody yet", cReady == cTeams || bAnySize });
    else if (facts.bReadyCheck)
        checks.push_back({ "Ready", std::to_string(facts.cReady) + " of " + strPlayers, facts.cReady >= facts.cPlayers });
    else
        checks.push_back({ "Ready", "Asked at the start", true });
    return checks;
}

inline std::string GetSetupChecksTitle(const std::vector<SetupCheck>& checks)
{
    const int cDone = (int)std::count_if(checks.begin(), checks.end(), [](const SetupCheck& check) { return check.bDone; });
    return "Ready to start: " + std::to_string(cDone) + " of " + std::to_string(checks.size());
}

// How far the ranks of two teams may differ when a game is balanced by rank, as the server works it out
inline int GetSetupRankThreshold(int highest, int sum, int cPlayers)
{
    const int average = cPlayers > 0 ? sum / cPlayers : 1;
    return highest + average * average / (highest + average);
}

// How something that can be pressed looks. The scripts get it as a number.
enum class SetupButton { Hidden, Disabled, Enabled, DisabledOn, EnabledOn };

inline SetupButton GetSetupButton(bool bShown, bool bEnabled, bool bOn = false)
{
    return !bShown ? SetupButton::Hidden : bEnabled ? (bOn ? SetupButton::EnabledOn : SetupButton::Enabled)
        : bOn ? SetupButton::DisabledOn : SetupButton::Disabled;
}

inline bool CanPress(SetupButton button)
{
    return button == SetupButton::Enabled || button == SetupButton::EnabledOn;
}

// Where the card of a team goes. The cards of a row are as high as the one with the most players needs.
struct SetupPlace
{
    int column = 0;
    int row = 0;
    int cLines = 0;         // of players there is room for
    int cLinesAbove = 0;    // in the rows above
};

inline int GetSetupColumns(int cTeams)
{
    return cTeams == 1 || cTeams == 2 || cTeams == 4 ? 2 : 3;
}

inline std::vector<SetupPlace> PlaceSetupCards(const std::vector<int>& players, int cFewestLines)
{
    const size_t cColumns = GetSetupColumns((int)players.size());
    std::vector<SetupPlace> places(players.size());
    int cLinesAbove = 0;
    for (size_t first = 0; first < players.size(); first += cColumns) {
        const size_t last = std::min(first + cColumns, players.size());
        const int cLines = std::max(cFewestLines, *std::max_element(players.begin() + first, players.begin() + last));
        for (size_t i = first; i < last; ++i) {
            places[i].column = (int)(i - first);
            places[i].row = (int)(first / cColumns);
            places[i].cLines = cLines;
            places[i].cLinesAbove = cLinesAbove;
        }
        cLinesAbove += cLines;
    }
    return places;
}

// The line over the teams: someone waits for our answer, or what we picked
struct SetupNewsFacts
{
    std::string strAsker;       // the first who asks to play on our team
    int         cAsking = 0;
    std::string strOurTeam;
    std::string strWaitsFor;    // the team that has to let us in
    std::string strPicked;      // the team that we get
    std::string strFriend;      // whose team we get
    bool        bCommander = false;
    bool        bWaitingRoom = false;
    bool        bOnTeam = false;    // without a waiting room
};

struct SetupNews
{
    std::string strText;
    std::string strYes;         // the labels of its buttons, or empty
    std::string strNo;
};

inline SetupNews GetSetupNews(const SetupNewsFacts& facts)
{
    if (!facts.strAsker.empty()) {
        const int cMore = facts.cAsking - 1;
        return { facts.strAsker + (cMore > 0 ? " and " + std::to_string(cMore) + " more want" : " wants") + " to join " + facts.strOurTeam,
            "Accept", "Reject" };
    }
    if (!facts.strWaitsFor.empty())
        return { "Waiting for the commander of " + facts.strWaitsFor + " to let you in", "", "Cancel" };
    if (facts.bCommander)
        return { "You command " + facts.strOurTeam };
    if (!facts.strFriend.empty())
        return { "You will play on the same team as " + facts.strFriend, "", "Any team" };
    if (!facts.strPicked.empty())
        return { "You picked " + facts.strPicked, "", "Any team" };
    if (facts.bWaitingRoom)
        return { "You get any team when the match starts. Pick one below if you like" };
    return { facts.bOnTeam ? "You are on " + facts.strOurTeam : "Pick a team below to play" };
}

// Of a list that is too long for one menu: the first item of the page and how many there are
struct SetupPage
{
    int  first = 0;
    int  count = 0;
    bool bMore = false;
};

inline SetupPage GetSetupPage(int count, int page, int cPerPage)
{
    SetupPage result;
    const int cPages = std::max(1, (count + cPerPage - 1) / cPerPage);
    result.first = std::max(0, page) % cPages * cPerPage; // after the last page comes the first
    result.count = std::min(cPerPage, count - result.first);
    result.bMore = cPages > 1;
    return result;
}

inline int GetSetupPageOf(int index, int cPerPage)
{
    return index < 0 ? 0 : index / cPerPage;
}

// What the smallest team can be set to in Game setup, if the server allows this many on a team. What it is now is always one of them
inline std::vector<int> GetSmallestTeams(int most, int now)
{
    std::vector<int> sizes;
    for (int size : { 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 75, 100 }) {
        if (size <= most)
            sizes.push_back(size);
    }
    if (now >= 1 && now <= most && std::find(sizes.begin(), sizes.end(), now) == sizes.end())
        sizes.insert(std::upper_bound(sizes.begin(), sizes.end(), now), now);
    return sizes;
}

// The one that a save sends. More teams can leave less room than the owner chose. The old screens have no list for it, so there it becomes 1 again:
// otherwise a game left at 10 couldn't be started by two players, and its owner couldn't change it.
inline int GetSmallestTeam(int chosen, int most, bool bCanChoose)
{
    return bCanChoose ? std::max(1, std::min(chosen, most)) : 1;
}

// How many of the settings that a game type sets have another value now
inline int CountDifferences(const std::vector<float>& now, const std::vector<float>& type)
{
    int count = 0;
    for (size_t i = 0; i < now.size() && i < type.size(); ++i)
        count += now[i] == type[i] ? 0 : 1;
    return count;
}

// The type that settings of their own are nearest to, the first of those that are as near. -1 without any
inline int FindNearestType(const std::vector<float>& now, const std::vector<std::vector<float>>& types)
{
    int nearest = -1;
    for (size_t i = 0; i < types.size(); ++i) {
        if (nearest == -1 || CountDifferences(now, types[i]) < CountDifferences(now, types[nearest]))
            nearest = (int)i;
    }
    return nearest;
}

// Not "the same as Conquest": a type sets how to win and a few rules, and not friendly fire, money or the map's size, for example
inline std::string GetDifferencesText(int cDifferences, const std::string& strType, bool bFeaturesChanged = false)
{
    if (cDifferences == 0)
        return strType + (bFeaturesChanged ? "'s own settings, with changed features" : "'s own settings are unchanged");
    return std::to_string(cDifferences) + (cDifferences == 1 ? " setting differs from " : " settings differ from ") + strType
        + (bFeaturesChanged ? ", and changed features" : "");
}

// "42 seconds", "1:05"
inline std::string GetSetupTime(int seconds)
{
    if (seconds < 60)
        return std::to_string(seconds) + (seconds == 1 ? " second" : " seconds");
    return std::to_string(seconds / 60) + (seconds % 60 > 9 ? ":" : ":0") + std::to_string(seconds % 60);
}

#endif
