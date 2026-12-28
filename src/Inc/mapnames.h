#ifndef _MAPNAMES_H_
#define _MAPNAMES_H_

#include "mapclick.h"
#include "markernames.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

// Where the names of the sectors are on the new maps, and how they come and go (SectorMapPanel in src/WinTrek/sectormappanel.cpp). All of it
// is in pixels, down from the map's top left corner. The rules take plain values and need only the standard library, so tests can call them.

struct MapNameSector
{
    int      id;
    float    x;         // its middle, in whole pixels
    float    y;
    bool     bInside;   // that is in the part of the map that shows. Otherwise the sector has no name
    float    width;     // of its name
    NameArea disc;      // the sector alone
    NameArea marks;     // with its ring and the other marks around it
    NameArea shown;     // the same, with the ring that it gets when the player looks at it
    NameArea ships;     // without any it has no width
};

struct MapNameRoom
{
    float width;        // of the map, in whole pixels
    float height;
    float line;         // how high a name is, in whole pixels
    float gap;          // from the middle of a sector to a name above or below it
    float edge;         // beside a name
};

// How a name is drawn now
struct MapNameLook
{
    NameArea place;     // where it is or goes to. Without a place it has no width
    float    x;         // its top left corner now, in whole pixels
    float    y;
    float    strength;  // 0 if it isn't drawn
};

// Finds a place beside each sector where its name covers no other name and no sector with its marks. A name keeps its place while that's
// free. It moves away from ships if there is room, and otherwise lies on them. A new place also leaves room for the ring around the sector that
// the player looks at, so that names stay where they are while the player clicks through the sectors. Without a place a name fades: pointing at
// the sector still shows it beside the map.
class MapNameArranger
{
private:
    struct Spot
    {
        int   side = -1;    // one of the places around the sector (GetSpot), or -1 for none
        float x = 0.0f;     // from the middle of the sector
        float y = 0.0f;
    };

    struct Name
    {
        bool  bPlace = false;
        Spot  spot;             // the last one, if it has none now
        float width = 0.0f;     // the size it had there
        float line = 0.0f;
        float xGlide = 0.0f;    // how far it still is from there
        float yGlide = 0.0f;
        float glide = 0.0f;     // the seconds that are left for that
        float strength = 0.0f;
    };

    static const int c_cSides = 8;

    // What names keep off besides each other. Each one goes for those before it too.
    enum Avoid
    {
        avoidDiscs,     // as if there were no ships, rings and other marks
        avoidMarks,
        avoidShips,
        avoidShown,
    };

    std::map<int, Name>         m_names;    // by the sector's id
    std::vector<MapNameSector>  m_sectors;
    MapNameRoom                 m_room = {};
    std::vector<MapNameLook>    m_looks;    // of the sectors
    bool                        m_bMoving = false;

    static bool HasShips(const MapNameSector& sector)
    {
        return sector.ships.xMax > sector.ships.xMin;
    }

    static bool IsTouching(const NameArea& a, const NameArea& b)
    {
        return a.xMin < b.xMax && b.xMin < a.xMax && a.yMin < b.yMax && b.yMin < a.yMax;
    }

    static const NameArea& GetMarks(const MapNameSector& sector, Avoid avoid)
    {
        return avoid == avoidDiscs ? sector.disc : avoid == avoidShown ? sector.shown : sector.marks;
    }

    // The places around a sector, the best one first
    Spot GetSpot(const MapNameSector& sector, int side, Avoid avoid) const
    {
        const NameArea& marks = GetMarks(sector, avoid);
        const float xEnd = avoid >= avoidShips && HasShips(sector) ? std::max(marks.xMax, sector.ships.xMax) : marks.xMax;
        const float above = std::floor(std::min(-m_room.gap, marks.yMin - sector.y)) - m_room.line;
        const float below = std::ceil(std::max(m_room.gap, marks.yMax - sector.y));
        const float xMiddle = -std::floor(0.5f * sector.width);
        const float yMiddle = -std::floor(0.5f * m_room.line);
        switch (side)
        {
        case 0:  return { side, xMiddle, below };
        case 1:  return { side, xMiddle, above };
        case 2:  return { side, std::floor(marks.xMin - sector.x - m_room.edge) - sector.width, yMiddle };
        case 3:  return { side, std::ceil(xEnd - sector.x + m_room.edge), yMiddle };
        case 4:  return { side, -sector.width, below };
        case 5:  return { side, 0.0f, below };
        case 6:  return { side, -sector.width, above };
        default: return { side, 0.0f, above };
        }
    }

    // A name that would stick out of the map moves in from its left or right edge.
    NameArea GetArea(const MapNameSector& sector, const Spot& spot) const
    {
        const float x = KeepBetween(sector.x + spot.x, sector.width, 0.0f, m_room.width);
        const float y = sector.y + spot.y;
        return { x, y, x + sector.width, y + m_room.line };
    }

    bool IsFree(const NameArea& area, const std::vector<NameArea>& names, Avoid avoid) const
    {
        if (area.yMin < 0.0f || area.yMax > m_room.height)
            return false;
        const NameArea wider = { area.xMin - m_room.edge, area.yMin, area.xMax + m_room.edge, area.yMax };
        return std::none_of(names.begin(), names.end(), [&](const NameArea& other) { return IsTouching(wider, other); })
            && std::none_of(m_sectors.begin(), m_sectors.end(), [&](const MapNameSector& sector) {
                return IsTouching(area, GetMarks(sector, avoid)) || (avoid >= avoidShips && HasShips(sector) && IsTouching(area, sector.ships));
            });
    }

    // Where the names of these sectors go, what matters most first. With bKeep they come from their last places. avoidMost is what they keep off
    // if there is room. Otherwise they keep off less, but always off the marks.
    std::vector<Spot> Find(const std::vector<int>& order, bool bKeep, Avoid avoidMost) const
    {
        // The names that can stay have their places first, and then the ones that only ships are in the way of.
        struct Turn
        {
            int         i;
            int         group;
            const Name* pname;
        };
        std::vector<Turn> turns;
        for (const int i : order)
        {
            const MapNameSector& sector = m_sectors[i];
            if (!sector.bInside)
                continue;
            const auto it = m_names.find(sector.id);
            const Name* const pname = bKeep && it != m_names.end() && it->second.spot.side != -1 ? &it->second : nullptr;
            int group = 2;
            if (pname && pname->bPlace && IsSameSize(*pname, sector))
            {
                const NameArea area = GetArea(sector, pname->spot);
                group = IsFree(area, {}, avoidShips) ? 0 : IsFree(area, {}, avoidMarks) ? 1 : 2;
            }
            turns.push_back({ i, group, pname });
        }
        std::stable_sort(turns.begin(), turns.end(), [](const Turn& a, const Turn& b) { return a.group < b.group; });

        std::vector<Spot> spots(m_sectors.size());
        std::vector<NameArea> names;
        for (const Turn& turn : turns)
        {
            const MapNameSector& sector = m_sectors[turn.i];
            Spot& spot = spots[turn.i];
            const auto take = [&](const Spot& other, Avoid avoid) {
                const NameArea area = GetArea(sector, other);
                if (spot.side != -1 || !IsFree(area, names, avoid))
                    return;
                spot = other;
                names.push_back(area);
            };
            const bool bLast = turn.pname && IsSameSize(*turn.pname, sector);
            if (bLast)
                take(turn.pname->spot, avoidShips);
            for (int avoid = avoidMost; avoid >= std::min(avoidMost, avoidMarks) && spot.side == -1; avoid--)
            {
                if (bLast)
                    take(turn.pname->spot, (Avoid)avoid);
                if (turn.pname)
                    take(GetSpot(sector, turn.pname->spot.side, (Avoid)avoid), (Avoid)avoid);
                for (int side = 0; side < c_cSides; side++)
                    take(GetSpot(sector, side, (Avoid)avoid), (Avoid)avoid);
            }
        }
        return spots;
    }

    bool IsSameSize(const Name& name, const MapNameSector& sector) const
    {
        return name.width == sector.width && name.line == m_room.line;
    }

    // Which of the first of these sectors have a place. Those outside of the map don't need one.
    std::vector<bool> GetPlaced(const std::vector<Spot>& spots, const std::vector<int>& order, size_t count) const
    {
        std::vector<bool> placed;
        for (size_t i = 0; i < count; i++)
            placed.push_back(spots[order[i]].side != -1 || !m_sectors[order[i]].bInside);
        return placed;
    }

    bool HasRoomForAll(const std::vector<int>& order) const
    {
        const std::vector<bool> placed = GetPlaced(Find(order, false, avoidDiscs), order, order.size());
        return std::find(placed.begin(), placed.end(), false) == placed.end();
    }

    void SetLooks()
    {
        m_looks.clear();
        m_bMoving = false;
        for (const MapNameSector& sector : m_sectors)
        {
            const Name& name = m_names[sector.id];
            const NameArea area = GetArea(sector, name.spot);
            const NameArea none = { area.xMin, area.yMin, area.xMin, area.yMin };
            m_looks.push_back({ name.bPlace ? area : none, std::floor(area.xMin + name.xGlide + 0.5f), std::floor(area.yMin + name.yGlide + 0.5f),
                name.strength });
            m_bMoving = m_bMoving || name.glide > 0.0f || name.strength != (name.bPlace ? 1.0f : 0.0f);
        }
    }

public:
    // Call it when something on the map changed. iHere is the sector that we are in and iPointed the one under the mouse, as numbers into the
    // sectors, or -1. With bNearNames, only our sector, its neighbours and the pointed one have names if there isn't room for all. With bAtOnce,
    // as on a map that was closed, nothing glides or fades.
    void Place(const std::vector<MapNameSector>& sectors, const std::vector<std::pair<int, int>>& links, int iHere, int iPointed, bool bNearNames,
               const MapNameRoom& room, bool bAtOnce)
    {
        m_sectors = sectors;
        m_room = room;

        // The one we are in comes first. Where the sectors are so close together that not even the near ones have room, all that do have a name.
        // Ships and marks don't count for this, so that names don't come and go with them.
        const int cSectors = (int)sectors.size();
        std::vector<int> order = GetMapNameOrder(cSectors, bNearNames ? links : std::vector<std::pair<int, int>>(), iHere, -1, false);
        size_t cNeeded = order.size();
        if (bNearNames && iHere != -1 && !HasRoomForAll(order))
        {
            const std::vector<int> nearby = GetMapNameOrder(cSectors, links, iHere, -1, true);
            if (HasRoomForAll(nearby))
            {
                order = GetMapNameOrder(cSectors, links, iHere, iPointed, true);
                cNeeded = nearby.size();  // the others stay where they are when the mouse moves
            }
        }

        // If the last places leave a name without one, all of them move if that shows more names, or what matters more.
        std::vector<Spot> spots = Find(order, true, avoidShown);
        const std::vector<bool> placed = GetPlaced(spots, order, cNeeded);
        const auto cPlaced = std::count(placed.begin(), placed.end(), true);
        if (cPlaced < (std::ptrdiff_t)cNeeded)
        {
            const std::vector<Spot> spotsNew = Find(order, false, avoidShown);
            const std::vector<bool> placedNew = GetPlaced(spotsNew, order, cNeeded);
            const auto cPlacedNew = std::count(placedNew.begin(), placedNew.end(), true);
            if (cPlacedNew > cPlaced || (cPlacedNew == cPlaced && placedNew > placed))
                spots = spotsNew;
        }

        for (size_t i = 0; i < m_sectors.size(); i++)
        {
            Name& name = m_names[m_sectors[i].id];
            name.bPlace = spots[i].side != -1;
            if (name.bPlace)
            {
                if (spots[i].x != name.spot.x || spots[i].y != name.spot.y)
                {
                    // It starts from where it's seen now, which at the edge of the map isn't the same as from its spot.
                    const NameArea before = GetArea(m_sectors[i], name.spot);
                    const NameArea after = GetArea(m_sectors[i], spots[i]);
                    name.xGlide += before.xMin - after.xMin;
                    name.yGlide += before.yMin - after.yMin;
                    name.glide = c_secondsNameGlide;
                }
                name.spot = spots[i];
                name.width = m_sectors[i].width;
                name.line = m_room.line;
            }
            if (bAtOnce)
                name.strength = name.bPlace ? 1.0f : 0.0f;
            if (bAtOnce || name.strength <= 0.0f)
                name.glide = name.xGlide = name.yGlide = 0.0f;
        }
        SetLooks();
    }

    // Whether a name glides or fades now
    bool IsMoving() const { return m_bMoving; }

    // The time that went by since the last frame. It's only needed while something moves.
    void Step(float seconds)
    {
        for (const MapNameSector& sector : m_sectors)
        {
            Name& name = m_names[sector.id];
            const float left = name.glide > seconds ? 1.0f - seconds / name.glide : 0.0f;
            name.xGlide *= left;
            name.yGlide *= left;
            name.glide = std::max(name.glide - seconds, 0.0f);
            const float fade = seconds / c_secondsNameFade;
            name.strength = name.bPlace ? std::min(name.strength + fade, 1.0f) : std::max(name.strength - fade, 0.0f);
        }
        SetLooks();
    }

    // In the order of the sectors
    const std::vector<MapNameLook>& GetLooks() const { return m_looks; }
};

#endif
