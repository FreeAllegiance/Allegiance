#ifndef _LAUNCHRULES_H_
#define _LAUNCHRULES_H_

#include <string>
#include <vector>

// Whether a docked player can launch a ship from a base of their team, and why not. The map and the Teleport list only move them to a base
// where they can. They take plain values and need only the standard library, so tests can call them. src/WinTrek/teleportpane.h asks them
// about a real base.

// The best one first
enum class BaseShips
{
    OwnShip,        // the base keeps the ship they have
    OtherShip,      // it doesn't, but it has another one for them
    TooExpensive,   // every ship there costs more than they have
    NoShips,        // it sells none that their team can have now
    NoHangar        // no ship starts there, as from a refinery
};

// A lifepod is no ship here: with one they need a base that has another.
inline BaseShips ChooseBaseShips(bool bHasHangar, bool bKeepsOwn, bool bSellsOne, bool bSellsOneInBudget)
{
    if (!bHasHangar)
        return BaseShips::NoHangar;
    if (bKeepsOwn)
        return BaseShips::OwnShip;
    if (bSellsOneInBudget)
        return BaseShips::OtherShip;
    return bSellsOne ? BaseShips::TooExpensive : BaseShips::NoShips;
}

inline bool CanLaunch(BaseShips ships)
{
    return ships == BaseShips::OwnShip || ships == BaseShips::OtherShip;
}

// Which of the bases in a sector counts: the first of the best. -1 if there are none.
inline int FindBestBase(const std::vector<BaseShips>& bases)
{
    int iBest = -1;
    for (int i = 0; i < (int)bases.size(); ++i)
    {
        if (iBest == -1 || bases[i] < bases[iBest])
            iBest = i;
    }
    return iBest;
}

// Why not, or empty if they can. The line under the map has room for about 42 letters.
inline std::string GetNoLaunchText(BaseShips ships, const std::string& strBase)
{
    switch (ships)
    {
        case BaseShips::TooExpensive: return "You can't afford a ship at " + strBase;
        case BaseShips::NoShips:      return strBase + " has no ship for you";
        case BaseShips::NoHangar:     return "No ship can launch from " + strBase;
        default:                      return "";
    }
}

// The same for the base they are in, under Launch. They know which one that is, and there is room for about 30 letters.
inline const char* GetNoLaunchHereText(BaseShips ships)
{
    switch (ships)
    {
        case BaseShips::TooExpensive: return "You can't afford a ship here";
        case BaseShips::NoShips:
        case BaseShips::NoHangar:     return "This base has no ship for you";
        default:                      return "";
    }
}

// The same behind the name of the base in the Teleport list
inline const char* GetNoLaunchNote(BaseShips ships)
{
    switch (ships)
    {
        case BaseShips::TooExpensive: return "(ships cost too much)";
        case BaseShips::NoShips:
        case BaseShips::NoHangar:     return "(no ship for you)";
        default:                      return "";
    }
}

// Behind the name of any base in that list. They can go to one that can't keep their ship, but they read it first. In a lifepod there is
// nothing to lose.
inline const char* GetBaseNote(BaseShips ships, bool bHasShip)
{
    return ships == BaseShips::OtherShip && bHasShip ? "(can't keep your ship)" : GetNoLaunchNote(ships);
}

// The door of the base that a ship leaves by (roadmap item 12). A player can choose one, and without a choice the doors take turns, as always.
// The server decides (CstationIGC::Launch), whatever a player sends.
const int c_nextDoor = -1;      // whose turn it is

inline bool HasDoor(int door, int cDoors)
{
    return door >= 0 && door < cDoors;
}

inline int PickDoor(int chosen, int turn, int cDoors)
{
    return HasDoor(chosen, cDoors) ? chosen : turn;
}

// Whose turn it is after that ship. A chosen door takes nobody's turn.
inline int GetNextTurn(int chosen, int turn, int cDoors)
{
    return HasDoor(chosen, cDoors) ? turn : (turn + 1) % cDoors;
}

// Many can choose the same door at the same moment, so a ship there starts where none of those is that left before: they fly on outward at
// the speed that the base gives them. Two ships that only took their turns start where they always did. One of these for each door.
class DoorRoom
{
    struct Place
    {
        float from;     // where the ship is by now, and where the next one has room again
        float to;
        float seconds;  // since it left
        bool  bChosen;
    };
    std::vector<Place> m_places;

public:
    // How much farther out than from this ship starts. secondsSince: since the last one left by this door. from: how far out from the door its
    // near side would be. That isn't the same for every ship, the base starts one farther out if another has just left
    float Take(bool bChosen, float secondsSince, float speed, float radius, float from)
    {
        const float c_secondsKept = 30.0f;
        const float length = 2.0f * radius + 10.0f;     // each starts up to 5 off, to any side

        std::vector<Place> places;
        for (Place place : m_places)
        {
            place.seconds += secondsSince;
            place.from += secondsSince * speed;
            place.to += secondsSince * speed;
            if (secondsSince >= 0.0f && place.seconds <= c_secondsKept)
                places.push_back(place);
        }

        float start = from;
        for (size_t i = 0; i < places.size(); ++i)      // each round passes at least one of them
        {
            for (const Place& place : places)
            {
                if ((bChosen || place.bChosen) && start < place.to && place.from < start + length)
                    start = place.to;
            }
        }
        places.push_back({ start, start + length, 0.0f, bChosen });
        m_places = places;
        return start - from;
    }
};

#endif
