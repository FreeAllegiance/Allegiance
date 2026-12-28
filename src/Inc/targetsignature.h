#ifndef _TARGETSIGNATURE_H_
#define _TARGETSIGNATURE_H_

#include "flyingtext.h"
#include <climits>
#include <string>

constexpr bool c_bTargetSignature = true;

struct TargetSight
{
    bool hasTarget = false, inScene = false, visible = false, canSee = false, current = false;
};

inline bool ShowsTargetSignature(const TargetSight& sight, bool enabled = c_bTargetSignature)
{
    return enabled && sight.hasTarget && sight.inScene && sight.visible && sight.canSee && sight.current;
}

// signature is GetSignature(), sideFactor is c_gaSignature or 1 without a side.
// Round the nonnegative percent with RoundFlyingNumber.
inline std::string GetTargetSignature(const TargetSight& sight, float signature, float sideFactor, bool enabled = c_bTargetSignature)
{
    if (!ShowsTargetSignature(sight, enabled) || !std::isfinite(signature) || signature < 0
        || !std::isfinite(sideFactor) || sideFactor <= 0)
        return {};
    const float percent = 100.0f * signature / sideFactor;
    if (!std::isfinite(percent) || (double)percent > INT_MAX)
        return {};
    return "Signature " + std::to_string(RoundFlyingNumber(percent)) + "%";
}

#endif
