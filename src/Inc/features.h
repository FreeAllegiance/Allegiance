#ifndef _FEATURES_H_
#define _FEATURES_H_

// The new rules that a game can have or not, one entry each: the host picks them in Game setup, for everyone in the match. Only what changes
// what players know or can do. How your own screen looks stays yours. MissionParams::featuresChanged (igc.h) carries them to the server and
// to every player, as one bit each for the ones that aren't as in Helium Run. So 0 is a game with everything as it is without a choice.
// Plain values and the standard library, so tests can call them. The window code asks src/WinTrek/gamefeatures.h.
#include <string>

// The number is the bit, so a new one goes to the end, and the message version goes up (MessageVersion.h)
enum class Feature
{
    Radar3D,            // every radar shows as a real shape
    RadarShadows,       // the shape has a shadow behind each rock that blocks it. The rock hides ships either way
    ShadowsByResearch,  // a team gets those shadows only once it has researched them. Counts only with RadarShadows
    TargetSignature,    // the signature of the target, as a number
    FogOnGround,        // what our side can't see is dark on the map
    LaunchDoor,         // the player picks the door to launch from
    HangarCount,        // everyone starts in the hangar, and Launch opens after three seconds
    RideWithDrone,      // flying out of the base with a drone, and watching the ship from the map
    FlyFromSmallWindow, // flying goes on while the map is large
};
const int c_cFeatures = 9;

enum class FeatureGroup
{
    WhatYouKnow,
    WhatYouCanDo
};

// One line in Game setup
struct FeatureInfo
{
    Feature      feature;
    FeatureGroup group;
    const char*  szName;
    const char*  szText;        // the line under the name
    bool         bHeliumRun;    // on without a choice
    bool         bOfTheOneAbove; // it belongs to the entry above it, and is off while that one is
};

// The three cards over the switches
enum class FeatureChoice
{
    Classic,    // all of them off
    HeliumRun,  // all of them as they are without a choice
    Own
};

// The entry with this number in the order of the screen, 0 to c_cFeatures - 1
inline const FeatureInfo& GetFeatureInfo(int i)
{
    static const FeatureInfo s_info[] =
    {
        { Feature::Radar3D, FeatureGroup::WhatYouKnow, "Radar in 3D", "Every radar shown as a real shape", true, false },
        { Feature::RadarShadows, FeatureGroup::WhatYouKnow, "Asteroids cast radar shadows", "What hides behind a rock stays hidden", true, false },
        { Feature::ShadowsByResearch, FeatureGroup::WhatYouKnow, "as something you research", "Off: everyone has it from the start", false, true },
        { Feature::TargetSignature, FeatureGroup::WhatYouKnow, "Signature of your target", "Shown when you can see the ship", true, false },
        { Feature::FogOnGround, FeatureGroup::WhatYouKnow, "Fog on the ground", "What your side can't see is dark", true, false },
        { Feature::LaunchDoor, FeatureGroup::WhatYouCanDo, "Pick your launch door", "Click a door before you launch", true, false },
        { Feature::HangarCount, FeatureGroup::WhatYouCanDo, "Three, two, one", "Everyone in the hangar first", true, false },
        { Feature::RideWithDrone, FeatureGroup::WhatYouCanDo, "Ride out of base with a drone", "Watch your ship from the map", true, false },
        { Feature::FlyFromSmallWindow, FeatureGroup::WhatYouCanDo, "Fly from the small window", "Keep flying while you're on the map", true, false },
    };
    return s_info[i < 0 ? 0 : i >= c_cFeatures ? c_cFeatures - 1 : i];
}

inline bool IsFeatureOn(unsigned int changed, Feature feature)
{
    const FeatureInfo& info = GetFeatureInfo(int(feature));
    if (info.bOfTheOneAbove && !IsFeatureOn(changed, GetFeatureInfo(int(info.feature) - 1).feature))
        return false;

    return info.bHeliumRun != ((changed & (1u << int(info.feature))) != 0);
}

// The same bits with this one on or off. Nothing else changes
inline unsigned int SetFeature(unsigned int changed, Feature feature, bool bOn)
{
    const FeatureInfo& info = GetFeatureInfo(int(feature));
    unsigned int bit = 1u << int(info.feature);
    return bOn == info.bHeliumRun ? changed & ~bit : changed | bit;
}

inline unsigned int GetFeaturesOf(FeatureChoice choice)
{
    unsigned int changed = 0;
    if (choice == FeatureChoice::Classic)
    {
        for (int i = 0; i < c_cFeatures; ++i)
            changed = SetFeature(changed, GetFeatureInfo(i).feature, false);
    }
    return changed;
}

inline FeatureChoice GetFeatureChoice(unsigned int changed)
{
    bool bClassic = true;
    bool bHeliumRun = true;
    for (int i = 0; i < c_cFeatures; ++i)
    {
        const FeatureInfo& info = GetFeatureInfo(i);
        bool bOn = IsFeatureOn(changed, info.feature);
        if (bOn)
            bClassic = false;
        if (bOn != info.bHeliumRun)
            bHeliumRun = false;
    }
    if (bClassic)
        return FeatureChoice::Classic;
    return bHeliumRun ? FeatureChoice::HeliumRun : FeatureChoice::Own;
}

// For the server: without the bits that no entry has, whatever a player sends
inline unsigned int KeepKnownFeatures(unsigned int changed)
{
    return changed & ((1u << c_cFeatures) - 1);
}

// For the log: "Helium Run", "Classic", or the names of the ones that are off, as "without Radar in 3D, Three, two, one"
inline std::string GetFeaturesText(unsigned int changed)
{
    FeatureChoice choice = GetFeatureChoice(changed);
    if (choice == FeatureChoice::HeliumRun)
        return "Helium Run";
    if (choice == FeatureChoice::Classic)
        return "Classic";

    std::string text;
    for (int i = 0; i < c_cFeatures; ++i)
    {
        const FeatureInfo& info = GetFeatureInfo(i);
        if (info.feature != Feature::ShadowsByResearch && !IsFeatureOn(changed, info.feature))
        {
            text += text.empty() ? "without " : ", ";
            text += info.szName;
        }
    }
    if (IsFeatureOn(changed, Feature::ShadowsByResearch))
    {
        if (!text.empty())
            text += ", ";
        text += "with radar shadows as something you research";
    }
    return text;
}

#endif
