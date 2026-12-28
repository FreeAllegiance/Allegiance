#ifndef _SHIPPLACES_H_
#define _SHIPPLACES_H_

constexpr bool c_bShipPlaces = true;

struct ShipBands { int picture, height, stats, upgrades, saved, bottom; };

inline ShipBands GetShipBands(bool narrow, bool list, bool on = c_bShipPlaces)
{
    if (!on)
        return {};
    if (list)
        return narrow ? ShipBands{ 132, 112, 456, 0, 0, 596 } : ShipBands{ 140, 120, 456, 0, 0, 596 };
    return narrow ? ShipBands{ 132, 204, 398, 492, 558, 596 } : ShipBands{ 140, 222, 406, 496, 560, 596 };
}

#endif
