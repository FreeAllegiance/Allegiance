#ifndef _HANGARBUTTONS_H_
#define _HANGARBUTTONS_H_

#include "startrules.h"
#include <string>

inline bool UsesHangarStart(bool bFeature, bool bRoom, bool bTraining, bool bOn = c_bHangarCount)
{
    return bOn && bFeature && !bRoom && !bTraining;
}

inline bool HangarLaunchOpen(float secondsLeft)
{
    return secondsLeft <= 0.0f;
}

inline bool IsHangarLaunchAction(const std::string& action)
{
    return action == "launch" || action == "live.launch.1" || action == "live.launch.2";
}

inline int GetVisibleHangarNumber(float secondsLeft, bool bAtStart, bool bInHangar, bool bCovered)
{
    return bAtStart && bInHangar && !bCovered && secondsLeft > 0.0f ? GetHangarNumber(secondsLeft) : 0;
}

#endif
