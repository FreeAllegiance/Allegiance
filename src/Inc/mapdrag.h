#ifndef _MAPDRAG_H_
#define _MAPDRAG_H_

constexpr bool c_bMapRightDrag = true;
constexpr float c_mapHeightWait = 1.0f / 3.0f;
constexpr float c_mapRingAfter = 0.12f;
constexpr float c_mapRingRadius = 30.0f;
constexpr float c_mapRingWidth = 7.0f;

enum class MapDrag { Wait, Height, Slide, Turn };

inline bool IsMapRecipient(bool bIndividualOrGroup, bool bInMission, bool bOwnSide, bool bSelf, bool bCanGo)
{
    return bIndividualOrGroup && bInMission && bOwnSide && !bSelf && bCanGo;
}

inline MapDrag GetMapDrag(MapDrag last, bool bSelected, float seconds, float dx, float dy, float start, bool bCtrl)
{
    if (last == MapDrag::Height)
        return last;
    if (last == MapDrag::Wait)
    {
        if (dx * dx + dy * dy < start * start)
            return MapDrag::Wait;
        if (bSelected || seconds >= c_mapHeightWait)
            return MapDrag::Height;
    }
    return bCtrl ? MapDrag::Turn : MapDrag::Slide;
}

inline float GetMapRing(MapDrag drag, float seconds)
{
    if (drag != MapDrag::Wait)
        return -1.0f;
    if (seconds <= 0.0f)
        return 0.0f;
    return seconds >= c_mapHeightWait ? 360.0f : 360.0f * (seconds / c_mapHeightWait);
}

inline bool ShowMapRing(MapDrag drag, float seconds)
{
    return drag == MapDrag::Wait && seconds >= c_mapRingAfter;
}

#endif
