#ifndef _SHIPVIEWS_H_
#define _SHIPVIEWS_H_

#include <algorithm>
#include <cmath>
#include <markernames.h>

// The four ways to see your own ship while you look at a sector (job 11b): "ShipView" in config.json. This says where the two live pictures go,
// and what a click on the window does. src/WinTrek/secondview.cpp draws them. It takes plain values, and needs only the standard
// library and other plain rules, so tests can call it. The numbers are what config.json saves, so a new one goes at the end.
enum ShipView
{
    shipViewWindow      = 0,    // the sector is large, and your own view runs in a window at the lower right
    shipViewBars        = 1,    // no window, only the bars of your ship
    shipViewSwapped     = 2,    // you fly on the full screen, and the sector stands in the window, at the top right
    shipViewSideBySide  = 3,    // your ship in the left half, the sector in the right one
};

const int c_cShipViews = 4;
const int c_shipViewAtFirst = shipViewWindow;

// Whether a player has them who didn't set "Debug.ShipViews" in config.json: 1 or 0. With 0, F3 shows other sectors without your ship.
const int c_shipViewsAtFirst = 1;

// A number that is none of the four, from a file that was edited by hand
inline int CleanShipView(int view)
{
    return view >= 0 && view < c_cShipViews ? view : c_shipViewAtFirst;
}

inline int NextShipView(int view)
{
    return (CleanShipView(view) + 1) % c_cShipViews;
}

inline const char* GetShipViewMenuText(int view)
{
    switch (CleanShipView(view))
    {
        case shipViewBars:          return "Your ship while you look: Bars only";
        case shipViewSwapped:       return "Your ship while you look: The other way round";
        case shipViewSideBySide:    return "Your ship while you look: Side by side";
        default:                    return "Your ship while you look: Small live window";
    }
}

// Which picture fills the screen, or the larger part of it
inline bool IsShipLarge(int view)
{
    return CleanShipView(view) == shipViewSwapped;
}

// Whether two pictures are drawn. "Bars only" costs nothing.
inline bool HasSecondPicture(int view)
{
    return CleanShipView(view) != shipViewBars;
}

// What the player does with the window or the bars, and which view comes then
enum class ShipViewClick
{
    Window,     // on the picture in the window: large and small change places
    Close,      // on its closing button
    Bars,       // on the bars of the ship
    PickMap, PickHalf, PickShip, PickMapOnly,    // in order across the top
};

const int c_shipViewEndsLook = -1;

// c_shipViewEndsLook: the look is over, and the view stays what it was
inline int GetShipViewAfter(int view, ShipViewClick click)
{
    view = CleanShipView(view);
    switch (click)
    {
        case ShipViewClick::Window:
            return view == shipViewWindow ? shipViewSwapped : view == shipViewSwapped ? shipViewWindow : view;
        case ShipViewClick::Close:
            return view == shipViewWindow ? shipViewBars : view == shipViewSwapped ? c_shipViewEndsLook : view;
        case ShipViewClick::Bars:
            return view == shipViewBars ? shipViewWindow : view;
        default:    // the buttons pick a view directly
            return view;
    }
}

// In pixels of the window, down from its top left corner
struct ViewArea
{
    float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;

    float Width() const     { return right - left; }
    float Height() const    { return bottom - top; }
    bool  IsEmpty() const   { return right <= left || bottom <= top; }
    bool operator==(const ViewArea& other) const
    {
        return left == other.left && top == other.top && right == other.right && bottom == other.bottom;
    }
};

struct ShipViewLayout
{
    ViewArea    large;      // the picture that fills the screen, or its half
    ViewArea    second;     // the other live picture. Empty: there is none
    ViewArea    frame;      // around the window, with its title. Empty: there is no window
    float       title = 0.0f;       // how high the title is
    float       gauges = 0.0f;      // how large the round gauges are over the second picture, 1 as in the cockpit. 0: there are none
};

// The sizes are from the drawings of items 3 and 8 on "Helium Run, your new ideas", which are 1280 wide. A window that isn't as wide as those
// gets smaller ones, as the panels do (ui_scale in Artwork/global/global.lua). bLarger: the ship is under fire, and its window grows.
inline ShipViewLayout GetShipViewLayout(int view, float width, float height, bool bLarger = false)
{
    ShipViewLayout layout;
    layout.large = { 0.0f, 0.0f, width, height };
    view = CleanShipView(view);
    if (width < 1.0f || height < 1.0f || view == shipViewBars)
        return layout;

    const float scale = std::min(width / 1280.0f, height / 720.0f);
    const auto px = [scale](float size) { return std::floor(size * scale + 0.5f); };
    if (view == shipViewSideBySide)
    {
        const float middle = std::floor(width / 2.0f + 0.5f), line = std::max(1.0f, px(3.0f));
        layout.second = { 0.0f, 0.0f, middle - line, height };
        layout.large = { middle + line, 0.0f, width, height };
        layout.gauges = 0.6f;
        return layout;
    }

    // The window that shows the sector is larger, because there is more to see in it
    const bool bSwapped = view == shipViewSwapped;
    // Under fire it still starts to the right of the order buttons (flying/places.lua), which reach further in a narrow window
    const float largerWidth = width < height * 1.5f ? 336.0f : 394.0f;
    const float frameWidth = px(bSwapped ? 412.0f : bLarger ? largerWidth : 328.0f);
    const float frameHeight = px(bSwapped ? 262.0f : bLarger ? 284.0f : 250.0f);
    const float margin = px(15.0f), edge = std::max(1.0f, px(2.0f));
    layout.title = px(28.0f);
    layout.frame.right = width - margin;
    layout.frame.left = layout.frame.right - frameWidth;
    layout.frame.top = bSwapped ? margin : height - margin - frameHeight;
    layout.frame.bottom = layout.frame.top + frameHeight;
    layout.second = { layout.frame.left + edge, layout.frame.top + layout.title, layout.frame.right - edge, layout.frame.bottom - edge };
    layout.gauges = bSwapped ? 0.0f : bLarger ? 0.52f : 0.46f;
    return layout;
}

// How far the round gauges reach from the middle of the second picture, in pixels: gauges_scale in Artwork/flying/places.lua, and the outer
// ones in gauges.lua. The size that the player gives to the round bars is only for the large ones.
inline float GetViewGaugesReach(float gauges, float width, float height)
{
    const float scale = std::min(width / 1024.0f, height * 1366.0f / (768.0f * 1024.0f)) * (width < height * 1.5f ? 0.82f : 1.0f);
    return std::ceil(114.0f * scale * gauges);
}

// Where the name of the target goes in the picture of the pilot's view: beside the round gauges and not over them, because it is as large as in
// the cockpit and they aren't. It also keeps off the mark around the target, if there is room for that. All in pixels from the middle of the
// picture. xLast and yLast are how far it was moved in the last frame, or 0.
inline void MoveOffViewGauges(MarkerNameBox& name, const NameArea& mark, float reach, float gap, const NameArea& picture, float xLast, float yLast)
{
    if (reach <= 0.0f)
        return;
    std::vector<NameArea> areas(1, NameArea{ -reach - gap, -reach - gap, reach + gap, reach + gap });
    const std::vector<NameArea> gauges = areas;
    areas.push_back(mark);
    if (!MoveOffAreas(name, areas, picture, xLast, yLast, 2.0f * gap))
        MoveOffAreas(name, gauges, picture, xLast, yLast, 2.0f * gap);
}

#endif
