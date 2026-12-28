#ifndef _BASELOOK_H_
#define _BASELOOK_H_

#include <string>

constexpr bool c_bBaseLooks = true;

enum class BaseMapUse { Old, Ignore, Home, Look };

inline BaseMapUse GetBaseMapUse(bool docked, bool locked, bool home, bool enabled = c_bBaseLooks)
{
    if (!enabled || !docked)
        return BaseMapUse::Old;
    if (locked)
        return BaseMapUse::Ignore;
    return home ? BaseMapUse::Home : BaseMapUse::Look;
}

// Key files from before the move window can have the chase view on F8, where the original has Teleport. In base there is nothing to chase, so that key
// opens the window while Teleport has none of its own
inline bool ChaseKeyMoves(bool docked, bool hasMoveKey, bool enabled = c_bBaseLooks)
{
    return enabled && docked && !hasMoveKey;
}

inline std::string BaseLookHint(bool locked, const std::string& looking, const std::string& home, bool enabled = c_bBaseLooks,
                                const std::string& moveKey = "F8")
{
    if (!enabled || locked)
        return {};
    if (looking.empty() || looking == home)
        return "Click a sector to look." + (moveKey.empty() ? std::string() : " " + moveKey + " to move.");
    return "Looking at " + looking + ". Still in " + home + ".";
}

#endif
