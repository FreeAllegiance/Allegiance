#ifndef _PODCLOCK_H_
#define _PODCLOCK_H_

#include <climits>
#include <cmath>
#include <string>

constexpr bool c_bPodLayout = true;

struct PodClock
{
    float fraction = 0.0f;
    int seconds = 0;
    std::string text;
};

inline PodClock GetPodClock(float endurance, float lifetime)
{
    PodClock clock;
    if (std::isfinite(endurance) && std::isfinite(lifetime) && endurance > 0 && lifetime > 0) {
        clock.fraction = endurance > 1 ? 1 : endurance;
        const double seconds = std::ceil(clock.fraction * lifetime);
        clock.seconds = seconds > INT_MAX ? INT_MAX : (int)seconds;
    }
    const int rest = clock.seconds % 60;
    clock.text = std::to_string(clock.seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
    return clock;
}

inline bool ShowPodCockpit(bool inPod, bool flight, bool enabled = c_bPodLayout)
{
    return enabled && inPod && flight;
}

inline bool OpenPodMap(bool cockpit, bool pointer, bool stillInPod)
{
    return cockpit && pointer && stillInPod;
}

#endif
