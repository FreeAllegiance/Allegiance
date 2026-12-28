#ifndef _SMALLSIZE_H_
#define _SMALLSIZE_H_

#include "viewclick.h"

constexpr bool c_bSmallSize = true;
enum class SizeRequest { Keep, Open, Shrink, Escape, Menu };     // Menu: Escape went down while a menu lies open, and the menu gets it
struct SectorSize { bool large = false, ateEscape = false; };

inline bool SizeSector(SectorSize& state, bool shown, SizeRequest request, bool on = c_bSmallSize)
{
    if (!on) {
        state = {};
        return false;
    }
    if (request == SizeRequest::Escape && state.ateEscape)
        return true;
    if (!shown) {
        state.large = false;
        return false;
    }
    if (request == SizeRequest::Menu) {
        state.ateEscape = true;     // a held key repeats, and the repeats must not make the sector small as well
        return false;
    }
    const bool open = request == SizeRequest::Open;
    if (request == SizeRequest::Keep || state.large == open)
        return false;
    state.large = open;
    if (request == SizeRequest::Escape)
        state.ateEscape = true;
    return true;
}

inline ShipViewLayout SectorLayout(int width, int height, bool large, bool on = c_bSmallSize)
{
    ShipViewLayout layout = GetShipViewLayout(shipViewSwapped, (float)width, (float)height);
    if (!on || !large)
        return layout;
    const FlightBox box = FitFlightBox({ 216, 86, 1488, 907 }, width, height);
    const float edge = layout.second.left - layout.frame.left;
    layout.frame = { (float)box.x, (float)box.y, (float)(box.x + box.width), (float)(box.y + box.height) };
    layout.second = { layout.frame.left + edge, layout.frame.top + layout.title, layout.frame.right - edge, layout.frame.bottom - edge };
    return layout.title > 0 && !layout.second.IsEmpty() ? layout : ShipViewLayout{};
}

inline FlightBox SectorButton(int width, int height, bool large, bool on = c_bSmallSize)
{
    if (!on)
        return {};
    const FlightBox box = FitFlightBox({ 0, 0, large ? 160 : 118, 32 }, width, height);
    return box.width > 0 && box.height > 0 ? box : FlightBox{};
}

#endif
