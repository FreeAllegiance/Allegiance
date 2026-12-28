#ifndef _HUDGROUPS_H_
#define _HUDGROUPS_H_

#include <string>

constexpr bool c_bHudGroups = true;
enum class HudGroup { Flying, Maps, Hangar, Labels, SeeThrough, None };

inline const char* HudGroupName(HudGroup group)
{
    switch (group) {
    case HudGroup::Flying:     return "Flying";
    case HudGroup::Maps:       return "Maps";
    case HudGroup::Hangar:     return "Hangar";
    case HudGroup::Labels:     return "Labels";
    case HudGroup::SeeThrough: return "See-through";
    default:                   return "";
    }
}

inline HudGroup GetHudGroup(const std::string& name, bool enabled = c_bHudGroups)
{
    if (!enabled)
        return HudGroup::None;
    if (name == "HUD style" || name == "The original's eye" || name == "Round bars and reticle" || name == "HUD weapons and cargo" ||
        name == "HUD target" || name == "HUD messages" || name == "HUD chat" ||
        name == "Size of the round bars" || name == "Size of the aiming mark" ||
        name == "Places of the HUD" || name == "Escape menu" || name == "Home screen")
        return HudGroup::Flying;
    if (name == "HUD map" || name == "Chat and map in flight" || name == "Your ship while you look" ||
        name == "Other sectors in F3" || name == "Radar in 3D in F3" || name == "Scan zones in F3")
        return HudGroup::Maps;
    if (name == "Hangar" || name == "View in the new hangar" || name == "Map in the new hangar" ||
        name == "Pictures in the new loadout" || name == "Ship list in the new loadout" ||
        name == "Buy button in the new loadout" || name == "Balance buttons of the team screen")
        return HudGroup::Hangar;
    if (name == "Colors" || name == "Marker colors")
        return HudGroup::Labels;
    if (name == "Transparency")
        return HudGroup::SeeThrough;
    return HudGroup::None;
}

inline bool ShowHudOption(HudGroup group, HudGroup selected, bool searching)
{
    return group != HudGroup::None && (searching || group == selected);
}

#endif
