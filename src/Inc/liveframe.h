#ifndef _LIVEFRAME_H_
#define _LIVEFRAME_H_

#include "flightorders.h"
#include "shipviews.h"
#include "hudplaces.h"

constexpr bool c_bLiveFrame = true;

inline FlightBox FirstLiveBox(int width, int height, bool on = c_bLiveFrame)
{
    return on ? FitFlightBox({ 1486, 806, 420, 260 }, width, height) : FlightBox{};
}

inline ShipViewLayout LiveLayout(int width, int height, FlightBox box, bool hit, bool on = c_bLiveFrame)
{
    if (!on)
        return GetShipViewLayout(shipViewWindow, (float)width, (float)height, hit);

    ShipViewLayout layout;
    layout.large = { 0, 0, (float)width, (float)height };
    if (width <= 0 || height <= 0)
        return layout;
    if (box.width <= 0 || box.height <= 0)
        box = FirstLiveBox(width, height, on);

    const float wide = (float)std::min(box.width, width);
    const float high = (float)std::min(box.height, height);
    const float x = KeepHudInside((float)box.x, (float)width, wide);
    const float y = KeepHudInside((float)box.y, (float)height, high);
    layout.frame = { x, y, x + wide, y + high };
    const FlightBox trim = FitFlightBox({ 0, 0, 3, 30 }, width, height);
    const float edge = (float)std::max(1, trim.width);
    layout.title = (float)trim.height;
    if (wide <= edge * 2 || high <= layout.title + edge)
        return layout;

    layout.second = { x + edge, y + layout.title, x + wide - edge, y + high - edge };
    const float room = std::floor(std::min(layout.second.Width(), layout.second.Height()) / 2);
    layout.gauges = 0.46f;
    const float reach = GetViewGaugesReach(layout.gauges, (float)width, (float)height);
    if (reach > room)
        layout.gauges *= room / reach;
    return layout;
}

#endif
