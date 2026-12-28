#ifndef _RESETPAGE_H_
#define _RESETPAGE_H_

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

constexpr bool c_bResetPage = true;
enum ResetBits : unsigned { resetControls=1, resetSound=2, resetGraphics=4, resetHud=8, resetPlaces=16, resetGame=32 };
struct ResetQuestion { unsigned ticks = 0; unsigned pending = 0; };

inline unsigned ResetSelection(unsigned ticks, bool everything, bool enabled = c_bResetPage)
{
    const unsigned usual = resetSound | resetGraphics | resetHud | resetGame;
    return enabled ? (ticks & (usual | resetControls | resetPlaces)) | (everything ? usual : 0) : 0;
}

inline int ResetTickCount(unsigned ticks)
{
    int count = 0;
    for (unsigned bit = 1; bit <= resetGame; bit <<= 1)
        if (ticks & bit)
            ++count;
    return count;
}

inline std::string ResetTickLabel(unsigned ticks)
{
    return "Reset the " + std::to_string(ResetTickCount(ticks)) + " ticked";
}

inline ResetQuestion TickReset(ResetQuestion state, unsigned bit)
{
    if (bit && bit <= resetGame && !(bit & (bit - 1))) {
        state.ticks ^= bit;
        state.pending = 0;
    }
    return state;
}

inline ResetQuestion AskReset(ResetQuestion state, bool everything, bool enabled = c_bResetPage)
{
    state.pending = ResetSelection(state.ticks, everything, enabled);
    return state;
}

inline unsigned FinishReset(ResetQuestion& state, bool yes, bool enabled = c_bResetPage)
{
    const unsigned selection = ResetSelection(state.pending, false, yes && enabled);
    state.pending = 0;
    if (selection)
        state.ticks = 0;
    return selection;
}

inline unsigned ResetGroup(const std::string& section, bool places)
{
    if (places) return resetPlaces;
    if (section == "Controls") return resetControls;
    if (section == "Sound") return resetSound;
    if (section == "Graphics") return resetGraphics;
    if (section == "HUD style") return resetHud;
    if (section == "Game and chat") return resetGame;
    return 0;
}

inline std::vector<std::string> ResetPlaceKeys(const std::string& extra)
{
    std::vector<std::string> names = { "chat", "map", "weapons", "cargo", "target", "news", "tips" }, keys;
    std::istringstream words(extra);
    for (std::string name; words >> name;)
        if (name != "order" && std::find(names.begin(), names.end(), name) == names.end())
            names.push_back(name);
    names.push_back("order");
    for (const char* screen : { "Flight", "Command", "Hangar" })
        for (const auto& name : names)
            keys.push_back(std::string("HudPlace") + screen + "_" + name);
    return keys;
}

#endif
