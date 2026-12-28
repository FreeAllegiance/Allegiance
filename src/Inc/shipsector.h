#ifndef _SHIPSECTOR_H_
#define _SHIPSECTOR_H_

constexpr bool c_bShipSector = true;

struct ShipViewBox { int x, y, w, h; };
struct ShipViewsAtBase { ShipViewBox ship, sector; };

inline ShipViewsAtBase GetShipViewsAtBase(ShipViewBox room, bool large, bool list, bool on = c_bShipSector)
{
    if (!on || room.w < 9 || room.h < 1)
        return { room, {} };
    const int width = room.w / 3;
    const ShipViewBox inset = { room.x + room.w - width, room.y, width, room.h };
    room.w -= width + 4;
    return large && !list ? ShipViewsAtBase{ inset, room } : ShipViewsAtBase{ room, inset };
}

inline bool ShowShipSector(int wanted, int received, bool docked, bool on = c_bShipSector)
{
    return on && docked && wanted >= 0 && wanted == received;
}

#endif
