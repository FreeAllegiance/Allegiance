#ifndef _PODFRIEND_H_
#define _PODFRIEND_H_

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

constexpr float c_podCallInterval = 10.0f;

struct PodFriend
{
    int id = -1;
    float metres = 0;
    float speed = 0;
    bool pilot = false;
    bool friendly = false;
    bool visibleHere = false;
    bool rescues = false;
};

inline bool IsPodFriend(const PodFriend& ship)
{
    return ship.id >= 0 && std::isfinite(ship.metres) && ship.metres >= 0
        && ship.pilot && ship.friendly && ship.visibleHere && ship.rescues;
}

inline int NearestPodFriend(const std::vector<PodFriend>& ships)
{
    const PodFriend* nearest = nullptr;
    for (const PodFriend& ship : ships) {
        if (IsPodFriend(ship) && (!nearest || ship.metres < nearest->metres
            || (ship.metres == nearest->metres && ship.id < nearest->id)))
            nearest = &ship;
    }
    return nearest ? nearest->id : -1;
}

inline std::string PodDistance(float metres)
{
    if (!std::isfinite(metres) || metres < 0)
        return "";
    char digits[48];
    std::snprintf(digits, sizeof(digits), "%.0f", std::round(metres) + 0.0);
    std::string distance(digits);
    for (size_t i = distance.size(); i > 3; i -= 3)
        distance.insert(i - 3, ",");
    return distance + " m";
}

inline std::string PodTravel(float metres, float speed)
{
    if (!std::isfinite(metres) || metres < 0 || !std::isfinite(speed) || speed <= 0)
        return "";
    const double seconds = std::ceil(double(metres) / speed);
    char digits[96];
    std::snprintf(digits, sizeof(digits), "%.0f", seconds + 0.0);
    return std::string(digits) + (seconds == 1 ? " second" : " seconds");
}

inline bool CanCallPod(bool livePod, bool pointer, bool connected, float sinceCall)
{
    return livePod && pointer && connected && sinceCall >= c_podCallInterval;
}

#endif
