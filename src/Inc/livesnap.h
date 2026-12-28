#ifndef _LIVESNAP_H_
#define _LIVESNAP_H_

#include "flightorders.h"
#include "hudplaces.h"

constexpr bool c_bLiveSnap = true;

inline FlightBox SnapLiveBox(FlightBox box, int width, int height, bool moving, bool on = c_bLiveSnap)
{
    if (!on || !moving || width <= 0 || height <= 0 || box.width <= 0 || box.height <= 0)
        return box;

    const FlightBox fit = FitFlightBox({14, 14, 32, 32}, width, height);
    const int inset = fit.x;
    const int tolerance = fit.width;
    const int right = width - box.width - inset;
    const int bottom = height - box.height - inset;
    if (right < inset || bottom < inset)
        return box;

    auto nearer = [inset](int at, int farSide) {
        return at <= inset + (farSide - inset) / 2 ? inset : farSide;
    };
    const int x = nearer(box.x, right);
    const int y = nearer(box.y, bottom);
    if (box.x < x - tolerance || box.x > (long long)x + tolerance
        || box.y < y - tolerance || box.y > (long long)y + tolerance)
        return box;
    return {x, y, box.width, box.height};
}

#endif
