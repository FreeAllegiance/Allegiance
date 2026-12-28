#ifndef _STEADYNAMES_H_
#define _STEADYNAMES_H_

#include "markernames.h"

constexpr bool c_bSteadyNames = true;

struct NameMotion
{
    float x = 0, y = 0, alpha = 0;
    bool started = false;
};

inline float NameAlpha(float before, bool wanted, float seconds)
{
    const float fade = std::max(seconds, 0.0f) / c_secondsNameFade;
    return KeepBetween(before + (wanted ? fade : -fade), 0.0f, 0.0f, 1.0f);
}

inline NameMotion StepName(NameMotion before, float x, float y, float line, float seconds, bool wanted)
{
    const float alpha = NameAlpha(before.alpha, wanted, seconds);
    if (!wanted)
        return { before.x, before.y, alpha, alpha > 0.0f };
    if (!before.started)
        return { x, y, alpha, true };

    const float step = line * std::max(seconds, 0.0f) / c_secondsNameGlide;
    return { KeepBetween(x, 0.0f, before.x - step, before.x + step),
             KeepBetween(y, 0.0f, before.y - step, before.y + step), alpha, true };
}

#endif
