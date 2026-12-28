#ifndef _PLAYERCLICK_H_
#define _PLAYERCLICK_H_

#include "flightorders.h"
#include <string>

constexpr bool c_bPlayerClick = true;

enum class PlayerChoice { order = 1, money, follow, message, mute };

struct PlayerFacts { bool live, human, self, ownSide, donate, seenHere, map, busy, muted; };

inline FlightBox GetPlayerBox(int width, int height, bool on = c_bPlayerClick)
{
    return on ? FitFlightBox({1586, 520, 300, 264}, width, height) : FlightBox{};
}

inline bool CanChoosePlayer(PlayerChoice choice, const PlayerFacts& facts, bool on = c_bPlayerClick)
{
    if (!on || !facts.live || !facts.human || facts.self)
        return false;

    switch (choice) {
        case PlayerChoice::order:   return !facts.busy && facts.ownSide;
        case PlayerChoice::money:   return facts.donate;
        case PlayerChoice::follow:  return !facts.busy && facts.seenHere && facts.map;
        case PlayerChoice::message: return !facts.busy;
        case PlayerChoice::mute:    return true;
    }
    return false;
}

inline std::string PlayerChoiceText(PlayerChoice choice, bool muted)
{
    switch (choice) {
        case PlayerChoice::order:   return "Give an order";
        case PlayerChoice::money:   return "Give money";
        case PlayerChoice::follow:  return "Follow on the map";
        case PlayerChoice::message: return "Message";
        case PlayerChoice::mute:    return muted ? "Unmute" : "Mute";
    }
    return {};
}

#endif
