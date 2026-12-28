#ifndef _CARDLOOK_H_
#define _CARDLOOK_H_

#include <cmath>
#include <string>

constexpr bool c_bCardLook = true;

struct CardLook
{
    int ground = -1;
    int style = -1;
    bool cockpit = false;
};

inline CardLook GetCardLook(const std::string& name, bool hangar, bool command, bool enabled = c_bCardLook)
{
    if (!enabled)
        return {};
    if (hangar)
        return { name == "chat" ? 9 : -1 };

    // HudGround and HudStylePart, in that order.
    if (name == "map")     return { 0, 1 };
    if (name == "weapons") return { 1, 2 };
    if (name == "cargo")   return { 2, 2 };
    if (name == "target")  return { 3, command ? -1 : 3, !command };
    if (name == "news")    return { 4, 4 };
    if (name == "tips")    return { 5, 4 };
    if (name == "chat")    return { 6, 5 };
    if (name == "orders" && command) return { 10 }; // Only the command box has a ground.
    return {};
}

inline int CardTransparency(float fraction)
{
    if (fraction <= 0.0f) return 0;
    if (fraction >= 1.0f) return 100;
    return (int)std::floor(fraction * 100.0f + 0.5f);
}

#endif
