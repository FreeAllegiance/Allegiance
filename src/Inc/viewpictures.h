#ifndef _VIEWPICTURES_H_
#define _VIEWPICTURES_H_

#include "viewbuttons.h"

constexpr bool c_bViewPictures = true;

struct ViewTile { FlightBox first = {}, inset = {}; bool firstShip = false; };

inline ViewTile GetViewTile(int slot, int width, int height, bool on = c_bViewPictures)
{
    if (!on || slot < 0 || slot >= c_cShipViews || width <= 0 || height <= 0)
        return {};
    const FlightBox grid = FitFlightBox({280, 124, 1360, 832}, width, height);
    const int x = (slot % 2) * 700, y = (slot / 2) * (332 + 84);
    // Scale the ends so the halves meet even when they round to different widths.
    auto box = [&](int left, int top, int right, int bottom) {
        const FlightBox from = FitFlightBox({0, 0, x + left, y + top}, width, height);
        const FlightBox to = FitFlightBox({0, 0, x + right, y + bottom}, width, height);
        return FlightBox{grid.x + from.width, grid.y + from.height, to.width - from.width, to.height - from.height};
    };
    switch (slot) {
        case 0: return {box(0, 0, 660, 332), box(430, 200, 660, 332), false};
        case 1: return {box(0, 0, 330, 332), box(330, 0, 660, 332), true};
        case 2: return {box(0, 0, 660, 332), box(430, 0, 660, 132), true};
        default: return {box(0, 0, 660, 332), {}, false};
    }
}

inline int PointedView(int x, int y, int width, int height, bool on = c_bViewPictures)
{
    auto inside = [x, y](FlightBox box) {
        return x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
    };
    for (int slot = 0; slot < c_cShipViews; ++slot) {
        const ViewTile tile = GetViewTile(slot, width, height, on);
        if (inside(tile.first) || inside(tile.inset))
            return ViewAtButton(slot);
    }
    return -1;
}

struct PictureHold { bool showing = false; bool waitUp = false; };

inline int ChoosePicture(PictureHold& state, bool allowed, bool down, int pointed, bool on = c_bViewPictures)
{
    const bool pick = on && allowed && state.showing && !down;
    state.waitUp = on && down && (!allowed || state.waitUp);
    state.showing = on && down && !state.waitUp;
    return pick && pointed >= 0 && pointed < c_cShipViews ? pointed : -1;
}

#endif
