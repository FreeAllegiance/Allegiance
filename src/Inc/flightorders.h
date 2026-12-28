#ifndef _FLIGHTORDERS_H_
#define _FLIGHTORDERS_H_

constexpr bool c_bFlightOrders = true;

struct FlightBox { int x, y, width, height; };

// Fit a box from the 1920 by 1080 cockpit.
inline FlightBox FitFlightBox(FlightBox design, int roomX, int roomY)
{
    if (roomX <= 0 || roomY <= 0)
        return {};

    const double scaleX = roomX / 1920.0;
    const double scaleY = roomY / 1080.0;
    const double scale = scaleX < scaleY ? scaleX : scaleY;
    auto scaled = [scale](int size) { return int(size * scale + 0.5); };
    auto place = [scaled](int nearGap, int farGap, int room, int size) {
        if (nearGap == farGap)
            return (room - size + 1) / 2;
        return nearGap < farGap ? scaled(nearGap) : room - size - scaled(farGap);
    };
    const int width = scaled(design.width);
    const int height = scaled(design.height);
    return {
        place(design.x, 1920 - design.x - design.width, roomX, width),
        place(design.y, 1080 - design.y - design.height, roomY, height),
        width, height
    };
}

// The orders start at the top left.
inline FlightBox GetOrderBox(int roomX, int roomY, bool on = c_bFlightOrders)
{
    return on ? FitFlightBox({14, 14, 300, 84}, roomX, roomY) : FlightBox{};
}

#endif
