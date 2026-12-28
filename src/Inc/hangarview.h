#ifndef _HANGARVIEW_H_
#define _HANGARVIEW_H_

#include <string>

// What the new hangar shows of the world outside: "View in the new hangar" in Graphics. Only the first one fills the window (livebase.h).
// The others are the hangar with its own background, and differ in what is in the ship's place.
enum class HangarView
{
    LiveSector,     // the sector behind the panels
    LiveWindow,     // a small picture of it (livewindow.h)
    SectorMap,      // the map is open there every time the hangar opens
    Ship,           // and the map only when it is asked for
};

// The setting has two parts. Ui.LiveBase is the older one, so a game from before the others were there still understands it, and shows
// the ship for all three. Ui.HangarPlace says what is in the ship's place while that is off.
inline HangarView GetHangarView(bool bLiveBase, const std::string& strPlace)
{
    return bLiveBase ? HangarView::LiveSector
        : strPlace == "window" ? HangarView::LiveWindow
        : strPlace == "map" ? HangarView::SectorMap
        : HangarView::Ship;
}

inline const char* GetHangarPlace(HangarView view)
{
    return view == HangarView::LiveWindow ? "window" : view == HangarView::SectorMap ? "map" : "ship";
}

// In the menu
inline const char* GetHangarViewText(HangarView view)
{
    switch (view)
    {
        case HangarView::LiveSector:    return "Live sector";
        case HangarView::LiveWindow:    return "Live window";
        case HangarView::SectorMap:     return "Sector map";
        default:                        return "Ship";
    }
}

// Each click in the menu goes one further
inline HangarView GetNextHangarView(HangarView view)
{
    return view == HangarView::Ship ? HangarView::LiveSector : (HangarView)((int)view + 1);
}

// Where the small window is in the picture, in pixels from its bottom left corner. The script counts from the top.
struct LiveWindowPlace
{
    float left, bottom, right, top;
};

inline LiveWindowPlace GetLiveWindowPlace(float x, float y, float width, float height, float heightScreen)
{
    return { x, heightScreen - y - height, x + width, heightScreen - y };
}

#endif
