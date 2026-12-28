// In appmsg.cpp the game's rules take effect when SetMissionParams puts MISSIONDEF or MISSIONPARAMS
// settings in the core. Until then, as in a lesson, MissionParams::Reset leaves featuresChanged at 0 (Helium Run).
#ifndef _GAMEFEATURES_H_
#define _GAMEFEATURES_H_

#include <features.h>
#include "WinTrek.h"

inline bool IsFeatureOn(Feature feature)
{
    return IsFeatureOn(trekClient.GetCore()->GetMissionParams()->featuresChanged, feature);
}

#endif
