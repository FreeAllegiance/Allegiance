#ifndef _NAMELEVELS_H_
#define _NAMELEVELS_H_

constexpr bool c_bNameLevels = true;
enum class NameLevel { Off = -1, All = 0, Normal = 1, Target = 2, None = 3 };

struct NameFacts
{
    bool important = false, ship = false, friendly = false, onScreen = false, close = false, original = false;
};

inline const char* NameLevelText(int level, bool enabled = c_bNameLevels)
{
    switch (static_cast<NameLevel>(level))
    {
        case NameLevel::All:    return "Radar mode: All";
        case NameLevel::Normal: return enabled ? "Radar mode: Normal" : "Radar mode: Default";
        case NameLevel::Target: return "Radar mode: Target";
        case NameLevel::None:   return "Radar mode: None";
        default:                return "";
    }
}

inline bool ShowLevelName(int level, const NameFacts& facts, bool enabled = c_bNameLevels)
{
    if (!enabled)
        return facts.original;
    if (level < int(NameLevel::All) || level > int(NameLevel::None))
        return false;
    if (facts.important)
        return true;
    if (!facts.ship)
        return facts.original;

    switch (static_cast<NameLevel>(level))
    {
        case NameLevel::All:    return true;
        case NameLevel::Normal: return facts.onScreen || facts.close;
        case NameLevel::Target: return !facts.friendly && facts.close;
        default:                return false;
    }
}

inline bool ShowLevelBase(int level, bool ownOrAllied, bool original, bool enabled = c_bNameLevels)
{
    return original || (enabled && ownOrAllied && level == int(NameLevel::Normal));
}

#endif
