#ifndef _HUDSTYLES_H_
#define _HUDSTYLES_H_

// The looks of the flying screen ("StyleFlying" in config.json, see newscreens.h). They take plain values and need no other header, so tests can call them.
// The numbers and their order match ../Artwork/cortui_huds.mdl.
enum HudStyle
{
    hudClassic = 0,
    hudRaveen  = 1,
    hudLess    = 2,
    hudGlass   = 3,
    hudParci   = 4,
    hudJello   = 5,
    hudModern  = 6
};

// What a player has who never chose one: the modern screen, for every new player. It was Classic.
const int c_hudStyleAtFirst = hudModern;

// Whether players can pick Modern in the menu.
const bool c_bModernHudInMenu = true;

// The style the menu goes to from this one: 0 to 5, then Modern if it is in the menu, then back to 0.
inline int NextHudStyle(int style, bool bModernInMenu)
{
    int last = bModernInMenu ? hudModern : hudJello;
    return (style >= hudClassic && style < last) ? style + 1 : hudClassic;
}

// The text saved for a style. A number that is no style saves as Classic.
inline const char* HudStyleSetting(int style)
{
    switch (style)
    {
        case hudRaveen: return "1.0";
        case hudLess:   return "2.0";
        case hudGlass:  return "3.0";
        case hudParci:  return "4.0";
        case hudJello:  return "5.0";
        case hudModern: return "6.0";
        default:        return "0.0";
    }
}

// The round bars and the reticle of the Modern flying screen ("StyleReticle" in config.json): the display in the middle, the crosshair and the
// marks where to aim. All of the seven looks have one: the six older ones are all that CortUI came with. The rest of the screen stays Modern.
// Which look the middle has:
inline int GetCenterStyle(int style, int reticle)
{
    return style == hudModern && reticle >= hudClassic && reticle < hudModern ? reticle : style;
}

// The parts of the Modern flying screen that can have an older look, each by itself, while the rest stays Modern. "HUD style" still changes all of
// them at once: in an older style, every part has that one. GetCenterStyle says which look a part has, for each of them.
enum class HudStylePart
{
    Center,     // the round bars and the reticle, see above
    Map,
    Weapons,    // and cargo, which is in the same list
    Target,
    Messages,   // big news, votes and tips
    Chat,
    Count       // also for a panel that has no choice of its own
};

struct HudPartLooks
{
    const char* szSetting;  // in config.json
    const char* szName;     // in the menu
    const char* szMember;   // the number in ../Artwork/dialog.mdl that has its look. Null if the old panel looks the same in every older style
    int         older;      // one bit for each older style with a look of its own. The line in the menu skips the others, because they would show
                            // the same as Normal or as one before them
};

// In the order of HudStylePart. The looks are those of the SwitchImages in dialog.mdl.
const HudPartLooks c_hudPartLooks[(int)HudStylePart::Count] =
{
    { "StyleReticle",  "Round bars and reticle", "CenterStyleHUD",  (1 << hudModern) - 1 },
    { "StyleMap",      "HUD map",                "MapStyleHUD",     1 << hudClassic | 1 << hudLess | 1 << hudGlass },
    { "StyleWeapons",  "HUD weapons and cargo",  "WeaponsStyleHUD", 1 << hudClassic | 1 << hudLess | 1 << hudGlass },
    { "StyleTarget",   "HUD target",             "TargetStyleHUD",  1 << hudClassic | 1 << hudRaveen | 1 << hudLess | 1 << hudGlass },
    { "StyleMessages", "HUD messages",           nullptr,           1 << hudClassic },
    { "StyleChat",     "HUD chat",               nullptr,           1 << hudClassic },
};

inline bool HasLook(HudStylePart part, int style)
{
    return style == hudModern || (style >= hudClassic && style < hudModern && (c_hudPartLooks[(int)part].older >> style & 1) != 0);
}

// What the player chose for a part, from the number in config.json. One that isn't a look of the part counts as Modern.
inline int ReadPartLook(HudStylePart part, int saved)
{
    return HasLook(part, saved) ? saved : hudModern;
}

// The look that a click in the menu goes to: Modern first, and then the older ones that the part has.
inline int NextPartLook(HudStylePart part, int look)
{
    do {
        look = look >= hudClassic && look < hudModern ? look + 1 : hudClassic;
    } while (!HasLook(part, look));
    return look;
}

inline const char* PartLookText(int look)
{
    switch (look)
    {
        case hudClassic: return "Normal";
        case hudRaveen:  return "Software";
        case hudLess:    return "Custom 1";
        case hudGlass:   return "Custom 2";
        case hudParci:   return "Custom 3";
        case hudJello:   return "Custom 4";
        default:         return "Modern";
    }
}

// The style during a training mission. Its pointers know the places of Classic and Modern (RenderTrainingOverlay in src/WinTrek/indicator.cpp), so
// the player only keeps one of those two.
inline int GetTrainingHudStyle(int style)
{
    return style == hudModern ? hudModern : hudClassic;
}

// What the menu says for a style.
inline const char* HudStyleMenuText(int style)
{
    switch (style)
    {
        case hudClassic: return "Style: Normal";
        case hudRaveen:  return "Style: Software";
        case hudLess:    return "Style: Custom Hud 1";
        case hudGlass:   return "Style: Custom Hud 2";
        case hudParci:   return "Style: Custom Hud 3";
        case hudJello:   return "Style: Custom Hud 4";
        case hudModern:  return "Style: Modern";
        default:         return "Style: Error";
    }
}

// Which version of a panel of the flying screen shows
enum class PanelLook
{
    Old,
    New,        // the Modern style's own
    Neither
};

// The rule for every panel that has a new version. bInNewView is a view where the new one belongs, such as the cockpit or third person.
// bHidden is the player's choice not to see the panel at all.
inline PanelLook GetPanelLook(bool bModern, bool bInNewView, bool bScriptLoaded, bool bScriptFailed, bool bHidden)
{
    if (bHidden)
        return PanelLook::Neither;
    return bModern && bInNewView && bScriptLoaded && !bScriptFailed ? PanelLook::New : PanelLook::Old;
}

// Where the player is, one bit each, so that a panel can name all the views that have its new version.
enum PanelView
{
    viewOther           = 0,    // the hangar and the loadout, which only have old panels
    viewFlight          = 1,    // the cockpit and third person
    viewCommandInFlight = 2,    // the command view (F3) of a player in space
    viewCommandInBase   = 4,    // and of one in a base
    viewLaunch          = 8,    // the camera that the game puts outside our ship for the first seconds after a launch
    viewLost            = 16,   // the same camera after our ship was destroyed. There is no ship to read then
    viewOutside         = 32,   // the player's own cameras outside the ship, such as the one that flies by
    viewCommand         = viewCommandInFlight | viewCommandInBase,
    viewAll             = viewFlight | viewCommand | viewLaunch | viewLost | viewOutside
};

// The game's own camera counts first, whatever the player was looking at.
inline PanelView GetPanelView(bool bInCockpitOrThirdPerson, bool bInFlightCommand, bool bInStationCommand, bool bGameCamera, bool bInSpace)
{
    if (bGameCamera)
        return bInSpace ? viewLaunch : viewLost;
    if (bInFlightCommand)
        return viewCommandInFlight;
    if (bInStationCommand)
        return viewCommandInBase;
    if (bInCockpitOrThirdPerson)
        return viewFlight;
    return bInSpace ? viewOutside : viewOther;
}

// The rule with a view. viewsNew are the ones that have the new version. In the others the old one shows where bOldInOther says that it
// belongs (viewOther) and nowhere else: it would only be seen sliding away when the player changes the view.
inline PanelLook GetPanelLook(bool bModern, PanelView view, int viewsNew, bool bOldInOther, bool bScriptLoaded, bool bScriptFailed, bool bHidden)
{
    const bool bInNewView = (view & viewsNew) != 0;
    if (bModern && !bScriptFailed && !bInNewView && !(view == viewOther && bOldInOther))
        return PanelLook::Neither;
    return GetPanelLook(bModern, bInNewView, bScriptLoaded, bScriptFailed, bHidden);
}

#endif
