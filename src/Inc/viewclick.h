#ifndef _VIEWCLICK_H_
#define _VIEWCLICK_H_

#include "shipviews.h"
#include "flightorders.h"

constexpr bool c_bViewClick = true;
enum class ViewHit { Pass, Block, Fly, Map };

inline ViewHit GetViewHit(int view, const ShipViewLayout& layout, float x, float y, bool pointer, bool mapOwns, bool on = c_bViewClick)
{
    if (!on || !pointer || view != CleanShipView(view) || !HasSecondPicture(view)
        || layout.second.IsEmpty() || layout.large.IsEmpty())
        return ViewHit::Pass;

    auto inside = [x, y](const ViewArea& area) {
        return x >= area.left && x < area.right && y >= area.top && y < area.bottom;
    };
    if (inside(layout.second))
        return !IsShipLarge(view) ? ViewHit::Fly : mapOwns ? ViewHit::Block : ViewHit::Map;
    if (inside(layout.frame))
        return ViewHit::Block;
    if (inside(layout.large))
        return IsShipLarge(view) ? ViewHit::Fly : mapOwns ? ViewHit::Pass : ViewHit::Map;
    if (view == shipViewSideBySide && inside({ layout.second.right, layout.second.top, layout.large.left, layout.second.bottom }))
        return ViewHit::Block;
    return ViewHit::Pass;
}

inline ShipViewLayout FitHalves(int width, int height, bool on = c_bViewClick)
{
    ShipViewLayout layout = GetShipViewLayout(shipViewSideBySide, (float)width, (float)height);
    if (on && !layout.second.IsEmpty() && !layout.large.IsEmpty()) {
        const int middle = width / 2 + width % 2;
        const int gap = std::max(1, FitFlightBox({ 0, 0, 3, 3 }, width, height).width);
        layout.second.right = (float)(middle - gap);
        layout.large.left = (float)(middle + gap);
    }
    return layout;
}

inline FlightBox FlyPrompt(int width, int height, bool on = c_bViewClick)
{
    return on ? FitFlightBox({ 320, 66, 320, 34 }, width, height) : FlightBox{};
}

#endif
