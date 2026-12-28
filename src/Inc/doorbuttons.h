#ifndef _DOORBUTTONS_H_
#define _DOORBUTTONS_H_

#include "launchrules.h"

constexpr bool c_bDoorButtons = true;

inline int GetDoorCount(int slots, bool bFeature, bool bOn = c_bDoorButtons)
{
    return bOn && bFeature && slots >= 2 ? slots : 0;
}

inline int GetLitDoor(int count, int chosen)
{
    return HasDoor(chosen, count) ? chosen + 1 : 0;
}

inline bool CanPickDoor(int count, int button, int shownBase, int currentBase, bool bBusy)
{
    return !bBusy && shownBase >= 0 && shownBase == currentBase && count >= 2 && button >= 0 && button <= count;
}

inline int GetDoorSlot(int button)
{
    return button > 0 ? button - 1 : c_nextDoor;
}

#endif
