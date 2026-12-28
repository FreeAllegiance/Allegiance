#ifndef _RESETDISPLAY_H_
#define _RESETDISPLAY_H_

#include <string>
#include <vector>

constexpr bool c_bResetDisplay = true;

struct DisplayStart
{
    double value = 0;
    std::string label;
    bool places = false;
};

inline DisplayStart GetDisplayStart(const std::string& name, bool wine, bool has1366, bool enabled = c_bResetDisplay)
{
    if (!enabled) return {};
    if (name == "Screen") return { 0, "Window" };
    if (name == "Smooth edges") return { 0, "No AA" };
    if (name == "Wait for the screen (VSync)" || (name == "Background" && wine)) return { 0, "Off" };
    if (name == "Texture size") return { 3, "2048" };
    if (name == "Brighter" || name == "Darker") return { 1.13, "1.13" };
    if (has1366 && (name == "Higher resolution" || name == "Lower resolution")) return { 13660768, "1366x768" };
    if (name == "Debris") return { 1, "Medium" };
    if (name == "Smoke and particles") return { 3, "Medium Quality" };
    if (name == "Background" || name == "Posters" || name == "Stars" || name == "Engine trails" ||
        name == "Blinking lights" || name == "Lens flare" || name == "Light from two sides" ||
        name == "Round bars" || name == "Target in cockpit" || name == "Other sectors in F3" || name == "Radar in 3D in F3")
        return { 1, "On" };
    if (name == "Scan zones in F3") return { 0, "Off" };
    if (name == "HUD style" || name == "Round bars and reticle" || name == "HUD map" ||
        name == "HUD weapons and cargo" || name == "HUD target" || name == "HUD messages" || name == "HUD chat")
        return { 6, "Modern" };
    if (name == "Colors") return { 0, "Cyan" };
    if (name == "Marker colors") return { 0, "Team" };
    if (name == "Your ship while you look") return { 0, "Small live window" };
    if (name == "Escape menu") return { 0, "New" };
    if (name == "Home screen" || name == "Hangar") return { 1, "Classic" };
    if (name == "View in the new hangar") return { 0, "Live sector" };
    if (name == "Chat and map in flight" || name == "Map in the new hangar" || name == "Pictures in the new loadout" ||
        name == "Ship list in the new loadout" || name == "Buy button in the new loadout" || name == "Balance buttons of the team screen")
        return { 0, "Classic" };
    if (name == "Size of the round bars" || name == "Size of the aiming mark") return { 100, "100%", true };
    if (name == "Transparency") return { 0, "0%" };
    return {};
}

inline bool IncludeDisplayLine(const std::string& section, const std::string& page, bool places, bool single)
{
    return (section == "Graphics" || section == "HUD style") && (single || (!places && section == page));
}

inline bool AnyGroundChanged(const std::vector<int>& percent)
{
    for (int value : percent)
        if (value != 0)
            return true;
    return false;
}

#endif
