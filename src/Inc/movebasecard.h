#ifndef _MOVEBASECARD_H_
#define _MOVEBASECARD_H_

#include <string>

constexpr bool c_bMoveWindow = true;

inline std::string MoveBaseLine(bool here, const std::string& note, float shield, float armor, bool enabled = c_bMoveWindow)
{
    if (!enabled)
        return {};
    if (here)
        return "You're here";
    if (!note.empty())
        return note;

    auto percent = [](float fraction) {
        return fraction <= 0 ? 0 : fraction >= 1 ? 100 : int(fraction * 100.0f + 0.5f);
    };
    return "Shield " + std::to_string(percent(shield)) + "%, armor " + std::to_string(percent(armor)) + "%";
}

inline std::string MoveLocation(const std::string& base, const std::string& sector, bool enabled = c_bMoveWindow)
{
    if (!enabled || base.empty() || sector.empty())
        return {};
    return "You're in " + base + ", " + sector;
}

#endif
