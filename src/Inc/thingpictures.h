#ifndef _THINGPICTURES_H_
#define _THINGPICTURES_H_

#include "thingicons.h"
#include <string>

constexpr bool c_bSharpThingPictures = true;

inline std::string GetThingFile(ThingIcon icon, bool on = c_bSharpThingPictures, bool shapes = c_bSharpThingIcons)
{
    if (!on || !shapes)
        return {};

    switch (icon)
    {
        case ThingIcon::Rock:      return "space-rock";
        case ThingIcon::Helium:    return "space-helium";
        case ThingIcon::Uranium:   return "space-uranium";
        case ThingIcon::Silicon:   return "space-silicon";
        case ThingIcon::Carbon:    return "space-carbon";
        case ThingIcon::Aleph:     return "space-aleph";
        case ThingIcon::Probe:     return "space-probe";
        case ThingIcon::Pickup:    return "space-pickup";
        case ThingIcon::Pulse:     return "space-pulse";
        case ThingIcon::Mine:      return "space-mine";
        case ThingIcon::Missile:   return "space-missile";
        case ThingIcon::Tech:      return "space-tech";
        case ThingIcon::Power:     return "space-power";
        case ThingIcon::Artifact:  return "space-artifact";
        case ThingIcon::Cash:      return "space-cash";
        case ThingIcon::Flag:      return "space-flag";
        case ThingIcon::Point:     return "space-point";
        default: return {};
    }
}

#endif
