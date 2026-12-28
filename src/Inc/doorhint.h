#ifndef _DOORHINT_H_
#define _DOORHINT_H_

#include "launchrules.h"
#include <string>
#include <vector>

constexpr bool c_bDoorHint = true;
constexpr float c_doorFacing = 0.8660254f;

struct DoorAleph
{
    float cosine = 0.0f;
    std::string sector;
};

inline std::string GetDoorHint(int slot, int count, const std::vector<DoorAleph>& alephs, bool bOn = c_bDoorHint)
{
    if (!bOn || count < 2 || !HasDoor(slot, count))
        return "";

    const DoorAleph* best = nullptr;
    for (const DoorAleph& aleph : alephs)
    {
        if (!aleph.sector.empty() && aleph.cosine >= c_doorFacing && (!best || aleph.cosine > best->cosine))
            best = &aleph;
    }
    return best ? "Exit " + std::to_string(slot + 1) + " faces the aleph to " + best->sector : "";
}

#endif
