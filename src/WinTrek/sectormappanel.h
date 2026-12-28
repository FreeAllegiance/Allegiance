#ifndef _sectormappanel_h_
#define _sectormappanel_h_

#include "sectormap.h"
#include "lookhere.h"
#include <mapnames.h>
#include <sectorpick.h>

//////////////////////////////////////////////////////////////////////////////
//
// The sector map of the new hangar, with the names of the sectors, and the one
// of the Modern flying screen (flyingpanels.h), which is too small for names.
// Their layouts are Artwork/menubase/sectormap.lua and Artwork/flying/map.lua.
// With the live base, that screen has the first one too: in the command view
// (Artwork/flying/command_map.lua), and smaller in flight (flight_map.lua).
// The older map is in sectormap.cpp, with the rules for all of them.
//
//////////////////////////////////////////////////////////////////////////////

struct MapSide {
    enum Kind { Own, Enemy, Other } kind = Other;   // Enemy is for the only other team. With more of them each keeps its color
    Color   color = Color::White();                 // of the Other ones

    bool operator==(const MapSide& other) const;
};

struct MapSector {
    int     id = 0;                 // its ObjectID
    ZString strName;
    Point   point = Point(0, 0);    // where the map's maker put it. Up is larger
    int     iOwner = -1;            // into the sides, -1 for nobody
    int     iSecondOwner = -1;
    int     rgcShips[c_cSidesMax] = {};
    bool    bRing = false;          // see IsClusterPickable
    int     idRingBase = -1;        // the station offered beside Teleport
    bool    bShown = false;         // the player looks at it, and it isn't our own one. It stays marked while the mouse is over another
    bool    bQuestion = false;      // nobody of our team was there yet
    bool    bWarning = false;
    WarningMark warning = WarningMark::None;    // which one. The hangar has the same mark for all
    RipcordMark ripcord = RipcordMark::None;    // only in flight, where it takes the place of the ring
    bool    bOrder = false;         // our current order is there
    bool    bQueuedOrder = false;
    ClusterHighlight highlight = c_chNone;
    LookHereKind lookHere = LookHereKind::None;
};

// A picture of what is in a sector, in the color of its side
struct MapIcon {
    TRef<Surface>   psurface;
    Color           color = Color::White();
    ZString         strCount;       // beside it, or empty
};

// What the panel shows
struct SectorMapInfo {
    bool    bModern = false;        // this one and not the old map, which leaves the ship in its place
    bool    bOpen = false;
    bool    bPaired = false;        // beside Teleport in the hangar
    bool    bInSpace = false;
    bool    bClassicOpen = false;   // the map key shows the old one, which the game draws over the ship
    int     version = 0;            // a new one whenever the rest can be different
    bool    bFlash = true;          // warnings show now, and marked sectors look normal. Otherwise the other way around
    std::vector<MapSide>                sides;  // by SideID
    std::vector<MapSector>              sectors;
    std::vector<std::pair<int, int>>    links;  // into the sectors
    int     iHere = -1;             // into the sectors, the one we are in
    int     iPointed = -1;          // the one under the mouse, or else the one that the player looks at
    bool    bPointed = false;       // the mouse is over it
    bool    bHasLarge = false;      // the button that opens the large map (largemap.h), or closes it on that one
    bool    bCovered = false;       // the large map lies over this one, so it doesn't show
    bool    bNearNames = false;     // if not all names fit, only those of our sector, its neighbours and the pointed one show
    ZString strHint;                // over the map
    ZString strName;                // the rest is under it, about the sector under the mouse or else the one we are in
    ZString strNote;                // beside the name
    bool    bNoteIsWarning = false;
    // in the hangar in words
    ZString strAssets;              // the bases and ships
    ZString strRocks;               // and probes
    // and in flight as icons
    std::vector<MapIcon> assets;
    ZString strHelium;
    std::vector<MapIcon> rocks;
};

enum class SectorMapAction {
    Point,      // the mouse went to another sector, or away from them all
    Choose,     // clicked
    Cancel,     // a missed click beside Teleport
    Look,       // the two choices on the named map in flight
    Orders,
    Pick,       // right click
    Mark,       // Ctrl + right click
    Large,      // the button for the large map
};

// These don't change the screen, so they needn't wait for the next frame.
inline bool RunsAtOnce(SectorMapAction action)
{
    return action == SectorMapAction::Point || action == SectorMapAction::Large;
}

// The values behind the layout. It knows nothing of the game, so previews use it too.
class SectorMapPanel : public IObject {
public:
    // The sector is its id, or -1. The last one tells whether the mouse is where it can drag the map.
    typedef std::function<void(SectorMapAction action, int idSector, bool bCanDrag)> Handler;

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    // The values of a sector that can change without making its images again
    struct Item {
        Changeable<float>   pfX, pfY, pfOwner, pfSecondOwner, pfHere, pfOrder, pfHighlight, pfWarning, pfRipcord;
        Changeable<bool>    pbShow, pbPointed, pbRing, pbShown, pbQuestion, pbWarning;
        Changeable<bool>    pbShowName;
        Changeable<float>   pfNameX, pfNameY, pfNameStrength;
        Changeable<float>   rgpfShips[c_cSidesMax], rgpfShipsY[c_cSidesMax];
        Changeable<float>   pfLookHere;
    };
    struct Link {
        int                 iFrom, iTo;
        Point               size = Point(0, 0); // how far it goes to the right and down
        Changeable<float>   pfX, pfY;
        bool operator==(const Link& other) const;
    };

    // The values of an icon. Another picture makes its images again
    struct IconItem {
        TRef<Surface>       psurface;
        Changeable<float>   pfRed, pfGreen, pfBlue, pfX;
        Changeable<ZString> pstrCount;
    };
    struct IconList {
        std::vector<IconItem>   items;
        TRef<ContainerList>     plist;
    };

    // Where a layout draws the map. There is one beside a panel and one in the whole hangar, and in the live base one more beside a small panel.
    struct Place {
        TRef<PointValue>    psize;
        TRef<FontValue>     pfont;      // of the names
        TRef<Number>        pscale;
    };
    static const int        c_cPlaces = 3;
    Place                   m_rgplace[c_cPlaces];
    int                     m_iPlace = 0;   // the one that shows

    // The room for the row of icons, only in flight. All icons take the same width.
    struct Row {
        TRef<Number>        pwidth;
        TRef<FontValue>     pfont;      // of the counts
        TRef<Number>        picon;
        TRef<Number>        pcountGap;  // between an icon and its count
        TRef<Number>        pgap;       // to the next icon
    };
    Row                     m_row;
    float                   m_rgfRow[4] = {};   // the numbers it had when the icons got their places
    TRef<IEngineFont>       m_pfontRow;

    SectorMapInfo           m_info;
    SectorMapView           m_view;
    Handler                 m_fnHandler;
    const bool              m_bSmall;       // the one in flight
    Point                   m_pointSize = Point(0, 0);  // of the place that shows
    float                   m_scale = 1.0f;
    TRef<IEngineFont>       m_pfont;
    std::vector<Point>      m_points;       // the sectors in it, in pixels from its top left corner
    std::vector<ZString>    m_names;        // shortened to fit
    MapNameArranger         m_nameArranger; // where they are. None on the small map
    Time                    m_timeNames = Time::Now();
    bool                    m_bNamesAtOnce = true;  // the map was closed or somewhere else, so they don't glide or fade

    std::vector<Item>       m_items;
    bool                    m_bNewSides = false;
    std::vector<Link>       m_links;
    TRef<ContainerList>     m_plistSectors;
    TRef<ContainerList>     m_plistLinks;
    Changeable<bool>        m_pbModern, m_pbOpen, m_pbClassicOpen, m_pbFlash, m_pbNoteIsWarning, m_pbHasLarge;
    Changeable<ZString>     m_pstrHint, m_pstrName, m_pstrNote, m_pstrAssets, m_pstrRocks;
    IconList                m_iconsAssets, m_iconsRocks;
    Changeable<ZString>     m_pstrMore;         // "+3" after the last icon, for those that don't fit
    Changeable<float>       m_pfMoreX;
    Changeable<ZString>     m_pstrHelium;
    Changeable<bool>        m_pbCountsOpen;     // the arrow button. Open at the start of every game, as in the old panel

    Changeable<bool>        m_pbInSpace, m_pbGivingOrders;
    bool                    m_bSectorsReady = false;

    // the mouse
    int                     m_idPointed = -1;
    int                     m_idPressed = -1;
    int                     m_idPressedBase = -1;
    void CancelPress();
    bool                    m_bDragging = false;

    struct EmptyClicks {
        DoubleClick clicks;
        Point first = Point(0, 0);
        bool down = false;
        bool second = false;
    };
    EmptyClicks             m_empty;
    bool NearFirstPress(const Point& point) const;
    void PressEmpty(const Point& point);
    void ReleaseEmpty(const Point& point);

    bool IsInside(const Point& point) const;
    Point GetEdge() const;                  // around that room, on the left and at the top
    Point GetRoom() const;                  // for the middles of the sectors, in pixels
    std::vector<ZString> ShortenNames() const;
    void FillSectors();
    void FillLinks();
    void PlaceNames(bool bAtOnce);
    void ShowNames();
    void Layout(bool bChanged);
    static void SetIcons(IconList& list, const std::vector<MapIcon>& icons);
    void LayoutIcons(bool bChanged);

    int  FindSector(const Point& point) const;
    void PointAt(int idSector);

public:
    SectorMapPanel(const SectorMapInfo& info, const Handler& fnHandler, bool bSmall = false);

    // Adds what sectormap.lua needs to the values of a screen. They keep the panel alive.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame. The place is the number that sectormap.lua got.
    void SetInfo(const SectorMapInfo& info, int iPlace);
};

// Where the player is, or in the command view from a base the sector that is looked at. May be null.
IclusterIGC* GetShownCluster();

// Reads the panel's contents from the game, and does what the mouse did on it.
class SectorMapReader {
private:
    const bool  m_bInFlight;            // or in the command view: a click does what it does there
    const bool  m_bAsInHangar;          // what it shows, with names and in words. Always in the hangar
    const bool  m_bLooksOnly;           // the large map: a click only keeps the details of a sector
    Time        m_timeRead = Time::Now();
    int         m_cTicks = 0;
    bool        m_bChanged = true;      // don't wait for the next tick
    bool        m_bCursorChanged = false;
    OverlayMask m_omRead = 0;
    int         m_idPointed = -1;
    int         m_idPicked = -1;        // clicked in the hangar, so it stays shown. See PicksOnly
    IclusterIGC* m_pclusterRead = NULL; // where we were then. Only to compare
    TRef<Surface> m_psurfaceProbe;      // null until it is needed
    std::function<bool(IclusterIGC*)> m_fnChooser;

    IclusterIGC* GetHere() const;
    IclusterIGC* GetHome() const;
    bool PicksOnly(IclusterIGC* pcluster) const;
    void ReadSectors(SectorMapInfo& info);
    void ReadDetails(SectorMapInfo& info);
    void ReadIcons(SectorMapInfo& info, IclusterIGC* pcluster);
    void SetCursor(const char* szCursor);

public:
    // The one in flight only fits the Modern flying screen and its command view, so its owner has to close it anywhere else.
    // bAsInHangar is for the map of the live base there, and bLooksOnly for the large map, which works in base too.
    explicit SectorMapReader(bool bInFlight = false, bool bAsInHangar = false, bool bLooksOnly = false);
    ~SectorMapReader();

    // Call it every frame. It reads the sectors five times a second, as often as the old map.
    void Read(SectorMapInfo& info);

    // The map went away, maybe from under the mouse, so this gives the usual cursor back.
    void Close(SectorMapInfo& info);

    // For a screen where clicking a sector does something else. It returns false for the ones where it doesn't.
    void SetChooser(const std::function<bool(IclusterIGC*)>& fnChooser) { m_fnChooser = fnChooser; }

    // As after clicking it: this sector shows when the mouse isn't on another one. -1 is the one we are in.
    void ShowDetails(int idSector);
    int  GetPicked() const { return m_idPicked; }

    // Choose can replace the screen, so only what RunsAtOnce can be called from the mouse event itself.
    void Do(SectorMapAction action, int idSector, bool bCanDrag);
};

#endif
