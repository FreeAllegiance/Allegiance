#ifndef _VIEWSCAN_H_
#define _VIEWSCAN_H_

#include "flightorders.h"
#include "shipviews.h"

constexpr bool c_bViewScan = true;

inline FlightBox GetShowRow(int view, int width, int height, bool on = c_bViewScan)
{
    const bool half = view == shipViewSideBySide;
    if (!on || (!half && view != shipViewWindow && view != shipViewBars))
        return {};

    FlightBox row = FitFlightBox({ half ? 49 : 3, 46, 424, 32 }, width, height);
    if (!row.width || !row.height)
        return {};
    row.x = half ? (width + 1) / 2 + row.x : (width - row.width + 1) / 2 - row.x;
    return row;
}

inline FlightBox FitShowButton(FlightBox row, FlightBox design, int width, int height)
{
    if (!row.width || !row.height)
        return {};
    FlightBox box = FitFlightBox(design, width, height);
    if (!box.width || !box.height)
        return {};
    box.x = row.x + (std::min)(box.x, row.width - box.width);
    box.y = row.y + (std::min)(box.y, row.height - box.height);
    return box;
}

inline FlightBox GetScanButton(int view, int width, int height, bool on = c_bViewScan)
{
    return FitShowButton(GetShowRow(view, width, height, on), { 126, 3, 112, 26 }, width, height);
}

inline FlightBox GetShadowButton(int view, int width, int height, bool on = c_bViewScan)
{
    return FitShowButton(GetShowRow(view, width, height, on), { 246, 3, 100, 26 }, width, height);
}

#endif
