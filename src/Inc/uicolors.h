#ifndef _UICOLORS_H_
#define _UICOLORS_H_

// Which file a script gets when it asks for one (Loader::LoadScript in src/ui/UiEngine.cpp). All new screens have their colors from
// one script, so the player's choice "Colors of new screens: Original" only has to change that one.
// The rule takes plain values and needs no other header of the game, so tests can call it.

#include <string>

inline std::string GetScriptForColors(bool bOriginalColors, const std::string& strScript)
{
    if (bOriginalColors && strScript == "global/colors.lua")
        return "global/colors_original.lua";
    return strScript;
}

#endif
