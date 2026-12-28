#ifndef _HUDGROUND_H_
#define _HUDGROUND_H_

#include "hudplaces.h"
#include "hudstyles.h"

// How much of space the player sees through the panels of the HUD ("Transparency" in the Escape menu, under Graphics). Each part has a number of its
// own in config.json: 0 is the look that the part was drawn with, and 100 leaves next to nothing of its ground and its border. Letters, bars and
// warnings keep all of their color, and text gets a thin dark edge instead of the ground (Artwork/global/ground.lua). Plain values and no other
// header of the game but the two above, so tests can call it. src/WinTrek/hudgrounds.h does the rest.

enum class HudGround
{
    Map,
    Weapons,
    Cargo,
    Target,
    News,       // and votes, and the waiting-room text
    Messages,
    Chat,
    RoundBars,  // the dark line under each bar
    Window,     // the frame of the small picture while the player looks at another sector
    Hangar,     // all panels of the live hangar, which has the sector behind it
    Others,     // where you are, lives and kills, and in the command view the orders and the ship
    Count
};

struct HudGroundInfo
{
    const char*  szSetting;     // in config.json
    const char*  szName;        // in the menu
    const char*  szValue;       // of the scripts, after "Ground "
    HudStylePart stylePart;     // while the player has an older look of this part, there is nothing to see through. Count: it has no look of its own
};

// In the order of HudGround
const HudGroundInfo c_hudGrounds[(int)HudGround::Count] =
{
    { "HudTransparencyMap",       "Map",                    "map",      HudStylePart::Map },
    { "HudTransparencyWeapons",   "Weapons",                "weapons",  HudStylePart::Weapons },
    { "HudTransparencyCargo",     "Cargo",                  "cargo",    HudStylePart::Weapons },
    { "HudTransparencyTarget",    "Target",                 "target",   HudStylePart::Target },
    { "HudTransparencyNews",      "News and votes",         "news",     HudStylePart::Messages },
    { "HudTransparencyMessages",  "Messages",               "messages", HudStylePart::Messages },
    { "HudTransparencyChat",      "Chat",                   "chat",     HudStylePart::Chat },
    { "HudTransparencyRoundBars", "Round bars",             "bars",     HudStylePart::Center },
    { "HudTransparencyWindow",    "Sector window",          "window",   HudStylePart::Count },
    { "HudTransparencyHangar",    "Live hangar",            "hangar",   HudStylePart::Count },
    { "HudTransparencyOthers",    "Everything else",        "others",   HudStylePart::Count },
};

// So little stays at 100 that the part can still be found on a dark sky
const float c_hudGroundLeast = 0.05f;

inline int ReadHudTransparency(int saved)
{
    return std::min(std::max(saved, 0), 100);
}

// How much of its own opacity a ground has left: exactly 1 at 0, so the first look stays what it was to the last bit
inline float GetHudGroundShare(int percent)
{
    return 1.0f - (1.0f - c_hudGroundLeast) * ReadHudTransparency(percent) / 100.0f;
}

// The slider for all of them: their average, and whether each has it. works says which of them the player can move now, because a gray one that keeps
// its older number would make the others look mixed. Without it all of them count
struct HudTransparencyOfAll
{
    int  percent = 0;
    bool bSame = true;
};

inline HudTransparencyOfAll GetHudTransparencyOfAll(const std::vector<int>& percents, const std::vector<bool>& works = {})
{
    HudTransparencyOfAll all;
    int sum = 0, count = 0, first = 0;
    for (size_t i = 0; i < percents.size(); ++i) {
        if (i < works.size() && !works[i])
            continue;
        if (count == 0)
            first = percents[i];
        all.bSame = all.bSame && percents[i] == first;
        sum += percents[i];
        ++count;
    }
    if (count > 0)
        all.percent = (int)floorf(sum / (float)count + 0.5f);
    return all;
}

// Whether the part has the look that lets space through. bModernStyle is "HUD style", look the player's own choice for the part (hudstyles.h), and
// bLiveHangar whether "View in the new hangar" is the live sector: the other views have no space behind their panels
inline bool HasHudGround(HudGround ground, bool bModernStyle, int look, bool bLiveHangar)
{
    if (ground == HudGround::Hangar)
        return bLiveHangar;
    return bModernStyle && (c_hudGrounds[(int)ground].stylePart == HudStylePart::Count || look == hudModern);
}

#endif
