#ifndef _WEAPONRANGE_H_
#define _WEAPONRANGE_H_

constexpr bool  c_bRangeCountsSpeed = true;     // false: the range of a ship that stands still, as before
constexpr float c_rangeArrowFrom = 1.0f;        // the arrow shows from so many metres more on

struct ShotFacts
{
    float speed = 0.0f;
    float lifespan = 0.0f;
    float shipForward = 0.0f;
    bool bIgnoresShip = false;
};

inline float GetRangeStanding(const ShotFacts& shot)
{
    return shot.speed * shot.lifespan;
}

inline float GetRangeNow(const ShotFacts& shot, bool bCountsSpeed = c_bRangeCountsSpeed)
{
    if (!bCountsSpeed || shot.bIgnoresShip)
        return GetRangeStanding(shot);

    const float speed = shot.speed + shot.shipForward;
    return speed > 0.0f ? speed * shot.lifespan : 0.0f;
}

inline bool IsRangeLonger(float rangeNow, float rangeStanding)
{
    return rangeNow - rangeStanding >= c_rangeArrowFrom;
}

#endif
