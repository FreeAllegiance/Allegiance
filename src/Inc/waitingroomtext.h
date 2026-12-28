#ifndef _WAITINGROOMTEXT_H_
#define _WAITINGROOMTEXT_H_

#include <string>
#include <vector>

// The text at the top of the screen in a waiting room, for every look of the flying screen (src/WinTrek/indicator.cpp and
// flyingpanels.cpp). It takes plain values and needs only the standard library, so tests can call it.

struct WaitingRoomState
{
    std::string strTitle;                   // "Waiting room: 3 players"
    std::string strCountdown;               // when the match starts, or who is ready. Empty if neither
    bool        bCanStartMatch = false;
    bool        bCanOpenSetup = false;
    bool        bCanVolunteer = false;
    bool        bCommandsTeam = false;      // in the match
    bool        bHasSetup = false;          // the game setup arrived, so the teams have names
    std::string strCommandedTeam;           // the name of that team, if both are true
    bool        bMissedReadyCheck = false;
    std::string strTeamPick;                // which team we get, or who has to accept us first. Empty if we picked none
    bool        bTeamPickWaits = false;     // someone has to accept us first
    int         cAsking = 0;                // players who ask to play on our team
    bool        bHasVolunteered = false;
    bool        bFlying = false;
    bool        bNewMenu = false;           // Esc opens the menu with the search box, where letters are typed text and not shortcuts
};

enum class WaitingRoomLineKind
{
    Title,
    Countdown,
    Hint,       // what to press
    Notice,     // needs attention
    Plain
};

struct WaitingRoomLine
{
    std::string         strText;
    WaitingRoomLineKind kind;
};

// "a", "a or b", "a, b or c"
inline std::string JoinWithOr(const std::vector<std::string>& parts)
{
    std::string str;
    for (size_t i = 0; i < parts.size(); ++i)
        str += (i == 0 ? "" : i + 1 == parts.size() ? " or " : ", ") + parts[i];
    return str;
}

// For a player who is ready, with the names of everyone who still has to answer. The seconds that are left and how many they are come first,
// because a screen without room for all of it cuts the end.
inline std::string GetReadyWaitText(const std::vector<std::string>& names, int seconds)
{
    const size_t c_cNames = 3;
    if (names.empty())
        return "Everyone is ready";
    std::string str = "Ready (" + std::to_string(seconds) + "). Waiting for ";
    if (names.size() > 1)
        str += std::to_string(names.size()) + ": ";
    for (size_t i = 0; i < names.size() && i < c_cNames; ++i)
        str += (i == 0 ? "" : ", ") + names[i];
    return names.size() > c_cNames ? str + ", ..." : str;
}

// From top to bottom.
inline std::vector<WaitingRoomLine> GetWaitingRoomLines(const WaitingRoomState& state)
{
    std::vector<WaitingRoomLine> lines;
    lines.push_back({ state.strTitle, WaitingRoomLineKind::Title });
    if (!state.strCountdown.empty())
        lines.push_back({ state.strCountdown, WaitingRoomLineKind::Countdown });
    if (state.bNewMenu) {
        std::vector<std::string> match;
        if (state.bCanStartMatch)
            match.push_back("start the match now");
        if (state.bCanOpenSetup)
            match.push_back("set up the game");
        if (state.bCanVolunteer)
            match.push_back("command a team");
        if (!match.empty())
            lines.push_back({ "Press Esc to " + JoinWithOr(match), WaitingRoomLineKind::Hint });
    }
    else {
        if (state.bCanStartMatch)
            lines.push_back({ "Press Esc, then M, to start the match now", WaitingRoomLineKind::Hint });
        if (state.bCanOpenSetup)
            lines.push_back({ "Press Esc, then E, for the game setup", WaitingRoomLineKind::Hint });
    }
    if (state.bCanVolunteer && !state.bNewMenu)
        lines.push_back({ "Press Esc, then V, to command a team in the match", WaitingRoomLineKind::Hint });
    else if (!state.bCanVolunteer && state.bCommandsTeam && state.bHasSetup)
        lines.push_back({ "You will command " + state.strCommandedTeam + " in the match", WaitingRoomLineKind::Plain });
    if (state.bMissedReadyCheck)
        lines.push_back({ state.bNewMenu ? "You weren't ready, so you don't count for the start. Press Esc when you are"
            : "You weren't ready, so you don't count for the start. Press Esc, then Y, when you are", WaitingRoomLineKind::Notice });
    if (!state.strTeamPick.empty() && !state.bCommandsTeam)
        lines.push_back({ state.strTeamPick, state.bTeamPickWaits ? WaitingRoomLineKind::Notice : WaitingRoomLineKind::Plain });
    if (state.cAsking != 0)
        lines.push_back({ std::to_string(state.cAsking) + (state.cAsking == 1 ? " player asks" : " players ask")
            + (state.bNewMenu ? " to play on your team. Press Esc to answer" : " to play on your team. Press Esc, then C, to answer"), WaitingRoomLineKind::Notice });
    if (state.bNewMenu) {
        if (!state.bHasVolunteered || state.bFlying)
            lines.push_back({ state.bHasVolunteered ? "Press Esc to pick another ship" : state.bFlying ? "Press Esc to pick your team or another ship"
                : "Press Esc to pick your team", WaitingRoomLineKind::Hint });
        return lines;
    }
    if (!state.bHasVolunteered)
        lines.push_back({ "Press Esc, then T, to pick your team, or J, to join a friend's", WaitingRoomLineKind::Hint });
    if (state.bFlying)
        lines.push_back({ "Press Esc, then B, to pick another ship", WaitingRoomLineKind::Hint });
    return lines;
}

#endif
