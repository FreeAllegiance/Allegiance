#ifndef _MAPCLICK_H_
#define _MAPCLICK_H_

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

// Where the mouse finds a sector on the new maps with names: its ring, and its name if there was room for it
struct MapSectorSpot
{
    int     id;
    float   x, y, radius;
    bool    bNamed;
    float   xNameMin, yNameMin, xNameMax, yNameMax;
};

// The sector whose ring or name is nearest, up to this far from it, or -1. Between two that are as near, the one with the nearer middle:
// there is never more than one.
inline int FindMapSector(const std::vector<MapSectorSpot>& spots, float x, float y, float reach)
{
    int idFound = -1;
    float nearest = reach, nearestMiddle = 0.0f;
    for (const MapSectorSpot& spot : spots)
    {
        const float middle = std::hypot(x - spot.x, y - spot.y);
        float distance = std::max(0.0f, middle - spot.radius);
        if (spot.bNamed)
        {
            const float right = std::max(0.0f, std::max(spot.xNameMin - x, x - spot.xNameMax));
            const float down = std::max(0.0f, std::max(spot.yNameMin - y, y - spot.yNameMax));
            distance = std::min(distance, std::hypot(right, down));
        }
        if (distance < nearest || (distance == nearest && (idFound == -1 || middle < nearestMiddle)))
        {
            idFound = spot.id;
            nearest = distance;
            nearestMiddle = middle;
        }
    }
    return idFound;
}

// The sectors of a map in the order in which their names get a place, as numbers into its list: the one we are in (or -1), the ones next to
// it, the one under the mouse (or -1) and then the others, unless bNearOnly leaves those out.
inline std::vector<int> GetMapNameOrder(int cSectors, const std::vector<std::pair<int, int>>& links, int iHere, int iPointed, bool bNearOnly)
{
    std::vector<int> order;
    const auto add = [&order, cSectors](int i) {
        if (i >= 0 && i < cSectors && std::find(order.begin(), order.end(), i) == order.end())
            order.push_back(i);
    };
    add(iHere);
    for (const auto& link : links)
    {
        if (link.first == iHere)
            add(link.second);
        else if (link.second == iHere)
            add(link.first);
    }
    add(iPointed);
    for (int i = 0; !bNearOnly && i < cSectors; ++i)
        add(i);
    return order;
}

// What a click on a sector of the map does for a docked player, on the old map and on the new ones. The live base has its own rule
// (GetLiveMapClick in livebaserules.h), as it shows other sectors itself. They take plain values, so tests can call them.

struct DockedMapFacts
{
    bool    bBaseThere = false;     // a base of ours that isn't in the sector we are in, as in the Teleport list
    bool    bConnected = false;     // training missions have no server that moves us
    bool    bAboard = false;        // someone else's ship: a stray click must not take us out of it
    bool    bNoLivesLeft = false;   // the Teleport list doesn't open for them either
    bool    bPickingRock = false;   // for a new base, so the sector has to show
    bool    bInCommand = false;     // the command view, where a click only looks, so that commanders lose nothing
    bool    bLockedDown = false;    // on our way already, or loading out
};

enum class DockedMapClick
{
    Nothing,
    Move,   // to the base there, as from the Teleport list
    Look,   // at the sector, in the command view
};

inline DockedMapClick GetDockedMapClick(const DockedMapFacts& facts)
{
    if (!facts.bBaseThere || !facts.bConnected || facts.bAboard || facts.bNoLivesLeft || facts.bPickingRock || facts.bInCommand)
        return DockedMapClick::Look;
    return facts.bLockedDown ? DockedMapClick::Nothing : DockedMapClick::Move;
}

// The line under the new hangar's map. strLosesShip is the ship that the base there can't keep, or empty.
inline std::string GetHangarMapHint(bool bShowsPicked, bool bPointingAtMove, const std::string& strLosesShip, bool bAboard)
{
    if (bPointingAtMove)
        return strLosesShip.empty() ? "Click to move to this base" : "This base can't keep your " + strLosesShip;
    if (bShowsPicked)
        return "Click it again to see it in Command";
    return bAboard ? "Click a sector to see it" : "Click your base to move there, any other to see it";
}

// What a click on a sector does while our ship is in space. In the command view (F3) it shows that sector, and the ship flies on
// ("Other sectors in F3"). In the cockpit, in training and without that setting it sends the ship there, as it always did.
struct FlightMapFacts
{
    bool    bLooks = false;         // the setting, in the command view, with a server that shows us the sector
    bool    bAwake = true;          // or killed, and not in a base yet
    bool    bRipcording = false;    // and not on autopilot, so the click picks where we come out
    bool    bOwnSector = false;     // the one our ship is in
    bool    bNoWay = false;         // it's on the map, but our team has found nothing there yet, and no ship there takes ours in by ripcord
};

enum class FlightMapClick
{
    Nothing,
    NoWay,  // only a line that says so
    Ripcord,
    Order,  // to fly there
    Home,   // look at our own sector again
    Look,   // at that one
};

inline FlightMapClick GetFlightMapClick(const FlightMapFacts& facts)
{
    if (!facts.bAwake)
        return FlightMapClick::Nothing;
    if (facts.bRipcording)
        return facts.bNoWay ? FlightMapClick::NoWay : FlightMapClick::Ripcord;
    if (facts.bLooks)
        return facts.bOwnSector ? FlightMapClick::Home : FlightMapClick::Look;
    if (facts.bOwnSector)
        return FlightMapClick::Nothing;
    return facts.bNoWay ? FlightMapClick::NoWay : FlightMapClick::Order;
}

inline std::string GetNoWayText(const std::string& strSector)
{
    return "Nobody knows the way to " + strSector + " yet";
}

// The line on the map in the command view of a ship in space, before each click. The sectors are their names.
struct FlightMapLine
{
    FlightMapFacts facts;           // of the sector under the mouse. Without one, bOwnSector doesn't count
    std::string strLooking;         // the other sector that shows, or empty at our own
    std::string strPointed;         // the one under the mouse, or empty
    bool        bRipcordThere = false;  // it has something to come out at. Otherwise the ripcord takes the nearest one
};

inline std::string GetFlightMapLine(const FlightMapLine& line)
{
    const bool bPointed = !line.strPointed.empty();
    switch (GetFlightMapClick(line.facts))
    {
    case FlightMapClick::Nothing:
        return "";
    case FlightMapClick::NoWay:
        return GetNoWayText(line.strPointed);
    case FlightMapClick::Ripcord:
        return !bPointed ? "Click where you want to come out"
            : (line.bRipcordThere ? "Click to ripcord to " : "Click to ripcord close to ") + line.strPointed;
    default:
        break;
    }
    if (!bPointed)
        return line.strLooking.empty() ? "Click a sector to look at it" : "Looking at " + line.strLooking + ". F3 goes to your ship";
    if (line.strPointed == line.strLooking)
        return "Looking at " + line.strLooking;
    if (line.facts.bOwnSector)
        return line.strLooking.empty() ? "Your ship is here" : "Click to see your own sector";
    return "Click to look at " + line.strPointed;
}

// The line over the large map, which is only there to look at. It shows cSectors, and the team knows cKnown of them.
inline std::string GetLargeMapHint(int cSectors, int cKnown)
{
    if (cKnown < cSectors)
        return "Your team knows " + std::to_string(cKnown) + " of the " + std::to_string(cSectors)
            + " sectors. Click one to keep its details below";
    if (cSectors == 1)
        return "The only sector your team knows so far";
    return "The " + std::to_string(cSectors) + " sectors your team knows. Click one to keep its details below";
}

// The line over the map in the command view, when that is the map of the live base
struct CommandMapFacts
{
    std::string strShown;           // from a base the sector that is looked at, and else the one the ship is in
    std::string strPointed;         // the other sector under the mouse, or empty
    bool        bInBase = false;
    bool        bRipcording = false;    // the click gives our ripcord another goal
    bool        bAboard = false;    // someone else's ship, which our autopilot doesn't fly
    bool        bFlyingThere = false;   // our autopilot is on, with an order to there
};

inline std::string GetCommandMapHint(const CommandMapFacts& facts)
{
    if (facts.strPointed.empty())
        return (facts.bInBase ? "Currently viewing: " : "Current location: ") + facts.strShown;
    if (facts.bInBase)
        return "Click to look at " + facts.strPointed;
    if (facts.bRipcording)
        return "Click to ripcord to " + facts.strPointed;
    if (facts.bFlyingThere)
        return "Flying to " + facts.strPointed + " on autopilot";
    return facts.bAboard ? "Click to make " + facts.strPointed + " your order" : "Click to fly to " + facts.strPointed + " on autopilot";
}

#endif
