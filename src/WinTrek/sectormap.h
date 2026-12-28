#ifndef _sectormap_h_
#define _sectormap_h_

#include <mapclick.h>
#include <mapicons.h>

//////////////////////////////////////////////////////////////////////////////
//
// The rules of the sector map. The map drawn while flying, in the command
// view and over the older screens (SectorMapPane) and the one of the new
// hangar (sectormappanel.h) share them.
//
//////////////////////////////////////////////////////////////////////////////

// Our team knows of something there. Only these are on the older map
bool IsClusterKnown(IclusterIGC* pcluster);

// The new maps and the keys for the next and the previous sector have these: every sector that we may look at. See sectorlook.h
bool IsClusterOnMaps(IclusterIGC* pcluster);

// It's on the maps, but our team has found nothing there yet
bool HasFoundNothing(IclusterIGC* pcluster);

// So this ship can't fly there on its own, and gets no order to. A player's ship can if a ship there takes it in by ripcord, such as one of an ally
// that our team doesn't see: its autopilot does that.
bool HasNoWay(IclusterIGC* pcluster, IshipIGC* pship);
void TellNoWay(IclusterIGC* pcluster);

// The sides with the most stations there, or NA
void GetClusterOwners(IclusterIGC* pcluster, SideID& sideOwner, SideID& sideSecondaryOwner);

// The ships of a side last seen there, without pods and gunners
int GetClusterPopulation(IclusterIGC* pcluster, IsideIGC* pside);

ClusterWarning GetClusterWarning(IclusterIGC* pcluster);
bool IsClusterWarningMarked(ClusterWarning cw); // or it only shows in words

// The mark for it. The numbers are those in Artwork/flying/map.lua
enum class WarningMark { None, Combat, Miner, Bomber, Capital, Station };
WarningMark GetWarningMark(ClusterWarning cw);

// Clicking it does something now: there is a base to teleport to, or a rock for the base being placed or pointed at
bool IsClusterPickable(IclusterIGC* pcluster);

// Where our ship can ripcord to, and where it is ripcording to. While it isn't, CanShip marks the pickable ones. The numbers are
// those in Artwork/flying/map.lua
enum class RipcordMark { None, CanShip, CanBase, ToShip, ToBase };

// Reads our ship's ripcord once, for all sectors
class RipcordMarks {
private:
    ImodelIGC*                  m_pmodel;               // the goal, or NULL
    IclusterIGC*                m_pclusterGoal = NULL;
    std::vector<IclusterIGC*>   m_clustersWithShip;     // that we can ripcord to

public:
    RipcordMarks();
    RipcordMark Get(IclusterIGC* pcluster) const;
};

// It contains the target of our current or queued order
bool HasCommandTarget(IclusterIGC* pcluster, Command cmd);

// What the details under the map list: the stations, then the ships seen there
struct ClusterAsset {
    IObject*    picon;
    ZString     strName;
    IsideIGC*   pside;
    bool        bStation;
    int         sortOrder;  // among those of the same side
};
std::vector<ClusterAsset> GetClusterAssets(IclusterIGC* pcluster);

// The same as icons with counts, in the order of the old row or of the new one
typedef MapIconGroup<Surface*, IsideIGC*> ClusterIcon;
std::vector<ClusterIcon> GetClusterIcons(IclusterIGC* pcluster, bool bNewRow);

// The asteroids that are more than a place to build on, by what they are
struct SpecialAsteroids {
    Surface*    psurfaceIcon = NULL;
    int         count = 0;
    bool        bHelium = false;
};
std::vector<SpecialAsteroids> GetSpecialAsteroids(IclusterIGC* pcluster);
float GetHeliumInCluster(IclusterIGC* pcluster);
int GetProbesInCluster(IclusterIGC* pcluster);          // ours

void ChooseCluster(IclusterIGC* pcluster, bool order = false); // what a click on it does
bool HasOtherBase(IclusterIGC* pcluster);               // a base of ours there that a docked player can move to: one to launch a ship from
IstationIGC* GetClickedBase(IclusterIGC* pcluster);     // the one that a click moves a docked player to now, or null if it does something else
ZString GetClickProblem(IclusterIGC* pcluster);         // why a click doesn't move a docked player to our base there and only shows the sector, or empty
void PickCluster(IclusterIGC* pcluster);                // what a right click does
void MarkCluster(IclusterIGC* pcluster);                // what Ctrl + right click does
const char* GetClusterCursor(IclusterIGC* pcluster);    // the mouse cursor over a sector
FlightMapFacts GetFlightMapFacts(IclusterIGC* pcluster);    // for what a click there does while our ship is in space. See mapclick.h

// Which part of the map shows. It takes the places that the map's maker gave the sectors, where up is larger.
class SectorMapView {
private:
    Point   m_pointClusterMin = Point(0, 0);    // everything there is, with an edge around it
    Point   m_pointClusterMax = Point(1, 1);
    Point   m_pointMin = Point(0, 0);           // what shows
    Point   m_pointMax = Point(1, 1);
    Point   m_pointDrag = Point(0, 0);
    bool    m_bCanDrag = false;

public:
    // The aspect ratio is that of the room on the screen. The stretch is how much wider or higher than its maker drew it the
    // map can get to fill that.
    void Fit(const std::vector<Point>& sectors, float fDesiredAspectRatio, float fMaxStretch = 1.0f);

    bool CanDrag() const    { return m_bCanDrag; }  // the map is too large to show all of it
    Point GetSize() const   { return m_pointMax - m_pointMin; }

    // 0 for the left or the bottom, and 1 for the right or the top. The ones outside don't show.
    Point GetFraction(const Point& point) const;

    void Drag(const Point& pointDelta);
};

#endif
