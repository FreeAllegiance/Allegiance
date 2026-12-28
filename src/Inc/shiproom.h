#ifndef SHIPROOM_H
#define SHIPROOM_H

constexpr bool c_bShipRoom = true;

struct ShipRoomBox { int x, y, w, h; };
struct ShipRoom { ShipRoomBox menu, map, launch; };

inline ShipRoom GetShipRoom(int width, int height, bool narrow, bool on = c_bShipRoom)
{
    if (!on || width < 1024 || height < 768)
        return {};
    const int left = narrow ? 196 : 236;
    const int right = narrow ? 200 : 244;
    const int x = width - right + 8;
    const int launch = height - 12 - 64;
    return {
        { left + 8, 116, width - left - right - 16, height - 116 - 188 },
        { x, launch - 8 - 176, right - 16, 176 },
        { x, launch, right - 16, 64 }
    };
}

#endif
