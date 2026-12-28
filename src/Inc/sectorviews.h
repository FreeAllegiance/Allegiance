#ifndef _SECTORVIEWS_H_
#define _SECTORVIEWS_H_

#include <algorithm>
#include <map>

#include "commandturn.h"
#include "mapdrag.h"

//////////////////////////////////////////////////////////////////////////////
//
// How the player left the view of each sector, in the command view (F3) and
// behind the hangar's panels. It stays like that until the match ends. A sector
// where they moved nothing isn't in here, and starts as it always did.
// src/WinTrek/WinTrek.cpp keeps and shows them. Plain values, for the tests in
// src/UnitTests/sectorviews_tests.cpp.
//
//////////////////////////////////////////////////////////////////////////////

struct SectorView
{
    CommandTurn turn;
    float       roll = 0.0f;
    float       distance = 0.0f;                // of the camera from the point that it looks at
    bool        bWhole = false;                 // all of the sector, so the distance is worked out again
    float       share = 0.0f;                   // how far the hangar's panels move the middle of the view, see GetLiveViewShare. 0 in flight
    bool        bPlaced = false;                // the player moved that point. Else it's where the view starts, over our ship for one
    float       x = 0.0f, y = 0.0f, z = 0.0f;   // that point then
    int         idFollowed = -1;                // the ship that the view follows
    float       dx = 0.0f, dy = 0.0f, dz = 0.0f; // how far beside it
    bool        bFree = false;                  // the free camera
};

class SectorViews
{
private:
    std::map<int, SectorView> m_views;          // by the sector's number

public:
    void Keep(int idSector, const SectorView& view)     { m_views[idSector] = view; }
    void Forget(int idSector)                           { m_views.erase(idSector); }
    void Clear()                                        { m_views.clear(); }

    // Null if the player moved nothing there
    const SectorView* Find(int idSector) const
    {
        auto it = m_views.find(idSector);
        return it != m_views.end() ? &it->second : NULL;
    }
};

// How far the free camera flies for one notch of the wheel: a fifth of the way to the sector's plane, as the zoom of the other views, but never so
// little or so much that the player loses their place. z is how high it is, and aheadZ is that of its direction, which is 1 long.
inline float GetFreeCameraNotch(float z, float aheadZ)
{
    const float way = std::fabs(z) / std::max(std::fabs(aheadZ), 0.1f);
    return std::min(std::max(0.2f * way, 400.0f), 3000.0f);
}

// Shift and a held right button pull the map once the mouse has gone this far, in pixels and in a straight line, as PickObject measures it. Then letting go
// isn't a click, so it gives no order.
const float c_pullStart = 10.0f;

class MapPull
{
private:
    bool    m_bReady = false, m_bPulls = false;
    float   m_x = 0.0f, m_y = 0.0f;

    bool IsFar(float x, float y) const
    {
        const float dx = x - m_x, dy = y - m_y;
        return dx * dx + dy * dy >= c_pullStart * c_pullStart;
    }

public:
    void Start(float x, float y)    { m_bReady = true; m_bPulls = false; m_x = x; m_y = y; }
    bool IsReady() const            { return m_bReady; }
    bool Pulls() const              { return m_bPulls; }

    // True if the map moves now, from what was under (xFrom, yFrom) to under (x, y)
    bool Move(float x, float y, float& xFrom, float& yFrom)
    {
        if (!m_bReady || (!m_bPulls && !IsFar(x, y)) || (x == m_x && y == m_y))
            return false;
        m_bPulls = true;
        xFrom = m_x;
        yFrom = m_y;
        m_x = x;
        m_y = y;
        return true;
    }

    // Whether it was one
    bool Stop()
    {
        const bool bPulled = m_bPulls;
        m_bReady = m_bPulls = false;
        return bPulled;
    }
};

#endif
