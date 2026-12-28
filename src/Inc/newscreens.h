#ifndef _NEWSCREENS_H_
#define _NEWSCREENS_H_

// Whether the player uses the new screens where they are now. What pops up over a screen, such as a message box or the main menu,
// has the look of that screen. The rule takes plain values and needs no other header of the game, so tests can call it.

#include "hudstyles.h"

// The settings for the classic home screen and for the flying screen's style, under names of their own. The standard version of the game
// shares config.json with this one and writes Ui.UseOldUi and StyleHUD there at every start, with its classic look. With those names nobody
// who comes from it would see the new screens, and whoever goes back to it would find its look changed.
const char* const c_szClassicHomeSetting = "Ui.ClassicHome";
const char* const c_szHudStyleSetting = "StyleFlying";

enum class ScreenPlace
{
    Home,       // the home screen, and the other screens outside a match
    Base,       // the hangar, the loadout, and the map while docked
    Flight
};

// The settings Ui.ClassicHome, Ui.UseOldBaseUi and StyleFlying. Each place has its own.
inline bool AreNewScreensInUse(ScreenPlace place, bool bOldHome, bool bOldBase, int hudStyle)
{
    switch (place)
    {
        case ScreenPlace::Home:     return !bOldHome;
        case ScreenPlace::Base:     return !bOldBase;
        case ScreenPlace::Flight:   return hudStyle == hudModern;
    }
    return false;
}

// Whether the Escape key opens the new menu. It doesn't follow the hangar or the flying screen: who has the new home screen has it everywhere,
// also over a classic hangar. bClassicMenu is the player's own choice, Ui.ClassicEscapeMenu.
inline bool OpensNewEscapeMenu(bool bClassicMenu, ScreenPlace place, bool bOldHome, bool bOldBase, int hudStyle)
{
    return !bClassicMenu && (!bOldHome || AreNewScreensInUse(place, bOldHome, bOldBase, hudStyle));
}

// Shift+Escape opens the classic menu where the new one would open, for when something is wrong with that one.
inline bool IsClassicMenuKey(int vk, bool bDown, bool bShift, bool bControl, bool bAlt)
{
    return vk == 0x1B && bDown && bShift && !bControl && !bAlt;
}

// Whether the screen itself says that a game is being created or joined: the newer home screen does, over its list of games. It has that
// list only while signed in to the lobby, so not while it joins a game on the local network. Then a box says it, as on the classic screens.
inline bool ScreenShowsJoining(bool bNewerHome, bool bSignedIn, bool bJoining)
{
    return bNewerHome && bSignedIn && bJoining;
}

#endif
