#ifndef _SECTORLOOK_H_
#define _SECTORLOOK_H_

#include <cstddef>
#include <map>
#include <vector>

// The rules for looking at other sectors, for the marks of ships that slipped out of sight, and for what a player may ask of the team.
// The server and the game both use them. The tests are in src/UnitTests/sectorlook_tests.cpp.

// Who may look at which sector. The one place for it, as it may change: now everyone may look at every sector, for nothing, from the first
// minute of a match, in a base or in flight, as a pilot, a gunner or in a pod.
struct SectorLookFacts
{
    bool bMatchRunning = false;
    bool bOnTeam = false;       // not in the lobby side
    bool bSectorExists = false;
};

inline bool MayLookAtSector(const SectorLookFacts& facts)
{
    return facts.bMatchRunning && facts.bOnTeam && facts.bSectorExists;
}

// Which sectors are on the game's maps, and in the order of the keys for the next and the previous one: every sector that the player may look
// at. bLooks is false where a player can't look at other sectors ("Other sectors in F3" is off, or it's a lesson). Then it's only what the team
// knows, as before. Whether the team knows a sector is another question: warnings, wormholes and orders still go by that.
inline bool ShowsSectorOnMaps(bool bLooks, const SectorLookFacts& facts, bool bTeamKnows)
{
    return bTeamKnows || (bLooks && MayLookAtSector(facts));
}

// Whether a team sees something. Each team of the match is asked for what its own radar shows, and this says whether that counts.
struct TeamSightFacts
{
    bool bOwn = false;          // that team is the one that wants to know
    bool bAllied = false;       // or an ally of it
    bool bMatchShares = false;  // in this match allies share what they see
    bool bSees = false;         // that team's own radar shows it
};

inline bool SharesSight(const TeamSightFacts& facts)
{
    return facts.bOwn || (facts.bAllied && facts.bMatchShares);
}

inline bool SeesForTeam(const TeamSightFacts& facts)
{
    return facts.bSees && SharesSight(facts);
}

const float c_secondsMarkWithRadar = 30.0f; // how long a mark shows in a sector where the team has radar
const float c_secondsLookHere = 10.0f;      // how long "look here" shows

const unsigned int c_msLookUpdate = 250;    // how often the server sends the ships of a sector that somebody looks at
const unsigned int c_msThingsUpdate = 2000; // and the damage of its bases and probes

const int c_cLookMost = 1;                  // looks at a sector that the server answers: this many in this time, for each player. The newest waits
const unsigned int c_msLookLimit = 500;
const int c_cLookHereMost = 3;              // "look here": this many in this time, for each player
const unsigned int c_msLookHereLimit = 10000;
const int c_cAskProbeMost = 1;              // the same for asking for a probe
const unsigned int c_msAskProbeLimit = 10000;

// Whether the mark of a ship that was last seen this long ago shows now. Without radar there, it's all that the team knows of the sector.
inline bool ShowsShipMark(bool bRadar, float secondsSinceSeen)
{
    return !bRadar || secondsSinceSeen < c_secondsMarkWithRadar;
}

// Whether a ship is that far (squared) from where it was a quarter of a second ago because it jumped. One that flies
// more than 400 a second counts as well, which only means that the server looks again who sees it.
inline bool ShipJumped(float distanceSquared)
{
    return distanceSquared > 100.0f * 100.0f;
}

// Whether "look here" can be at this place, that far (squared) from the middle of the sector. Not for a number that isn't one, either.
inline bool MayLookHereAt(float distanceSquared)
{
    return distanceSquared < 90000.0f * 90000.0f; // as far as a ship can be
}

// Which target an order may name. It's what the game offers.
struct OrderTargetFacts
{
    bool bWaypoint = false;     // a waypoint has no side, and no radar shows it
    bool bTeamUses = false;     // that waypoint is in an order of a ship of the team
    bool bOurs = false;         // the target is of the team, or of an ally who shares what they see
    bool bTeamSees = false;     // the team sees it, or saw it before if it can't move
    bool bShipSees = false;     // the ship of the player who gives the order sees it
};

inline bool MayOrderTo(const OrderTargetFacts& facts)
{
    return facts.bWaypoint ? facts.bTeamUses : facts.bOurs || facts.bTeamSees || facts.bShipSees;
}

// The game stops showing a sector: the view of it ends, or a look at it. Its ships leave with it, as nothing tells us about them any more.
// This says which ships stay, whatever sector that was.
struct ShipStaysFacts
{
    bool bOurs = false;         // the ship that we fly, or are aboard
    bool bWhereWeFly = false;   // it's in the sector that our ship is in
    bool bWhereWeLook = false;  // it's in the sector that we look at, or are about to
};

inline bool ShipStays(const ShipStaysFacts& facts)
{
    return facts.bOurs || facts.bWhereWeFly || facts.bWhereWeLook;
}

// Lets through no more than this many in this time. The time is a clock in milliseconds, which may start again at 0.
class AskLimit
{
public:
    AskLimit(int cMost, unsigned int msTime) : m_msTime(msTime), m_times(cMost), m_next(0), m_cUsed(0) {}

    bool Allow(unsigned int msNow)
    {
        if (m_cUsed == m_times.size() && msNow - m_times[m_next] < m_msTime)
            return false;
        m_times[m_next] = msNow;
        m_next = (m_next + 1) % m_times.size();
        if (m_cUsed < m_times.size())
            m_cUsed++;
        return true;
    }

private:
    unsigned int              m_msTime;
    std::vector<unsigned int> m_times; // of the last ones, the oldest at m_next
    size_t                    m_next;
    size_t                    m_cUsed;
};

// What one team remembers of the ships that aren't its own: where each was when it was last seen, and a mark there once it's out of sight.
// Sight is what has to be remembered of a ship. The server goes through all ships a few times a second:
//
//   Begin(), then See or Hide for each ship in the match, then End()
//
// Leave tells it that a ship docked, was destroyed or went aboard another one. What came of all that is in TakeNews.
template <class Sight>
class LostShips
{
public:
    struct Mark
    {
        int   id;       // each mark has its own, and never gets another's
        int   shipID;   // -1 if that ship isn't in the match any more
        Sight sight;
    };

    struct News
    {
        bool  bCame;    // false: the mark went, for good
        Mark  mark;
    };

    void Begin()
    {
        m_pass++;
    }

    // The team sees it now. bStays: its mark is worth keeping after it's gone from the match, as nobody told the team
    void See(int shipID, const Sight& sight, bool bStays)
    {
        Ship& ship = m_ships[shipID];
        ship.pass = m_pass;
        ship.bSeen = true;
        ship.bStays = bStays;
        DropMark(ship);
        ship.mark.shipID = shipID;
        ship.mark.sight = sight;
    }

    // What the team saw of it the last time, or null if it didn't see it then
    const Sight* GetSeen(int shipID) const
    {
        const auto it = m_ships.find(shipID);
        return it != m_ships.end() && it->second.bSeen ? &it->second.mark.sight : nullptr;
    }

    // It's in the match, but the team doesn't see it now. What the team saw of it last becomes its mark.
    void Hide(int shipID)
    {
        const auto it = m_ships.find(shipID);
        if (it == m_ships.end())
            return;
        Ship& ship = it->second;
        ship.pass = m_pass;
        if (!ship.bSeen)
            return;
        ship.bSeen = false;
        ship.mark.id = m_idNext++;
        ship.bMark = true;
        Tell(true, ship.mark);
    }

    // It docked, was destroyed or went aboard another ship. If the team saw that, it needs no mark. If not, the old mark stays.
    void Leave(int shipID, bool bInSight)
    {
        const auto it = m_ships.find(shipID);
        if (it == m_ships.end() || !bInSight)
            return;
        DropMark(it->second);
        m_ships.erase(it);
    }

    // Ships that weren't named since Begin are gone from the match. One that was in sight went in sight.
    void End()
    {
        for (auto it = m_ships.begin(); it != m_ships.end();)
        {
            Ship& ship = it->second;
            if (ship.pass == m_pass)
            {
                ++it;
                continue;
            }
            if (ship.bMark && ship.bStays)
            {
                Tell(false, ship.mark);
                ship.mark.id = m_idNext++;
                ship.mark.shipID = -1; // the next ship may get its number
                m_gone.push_back(ship.mark);
                Tell(true, ship.mark);
                if (m_gone.size() > c_cGoneMost)
                {
                    Tell(false, m_gone.front());
                    m_gone.erase(m_gone.begin());
                }
            }
            else
                DropMark(ship);
            it = m_ships.erase(it);
        }
    }

    // All marks, for a player who joins
    std::vector<Mark> GetMarks() const
    {
        std::vector<Mark> marks(m_gone);
        for (const auto& ship : m_ships)
        {
            if (ship.second.bMark)
                marks.push_back(ship.second.mark);
        }
        return marks;
    }

    // What changed since the last time, in order
    std::vector<News> TakeNews()
    {
        std::vector<News> news;
        news.swap(m_news);
        return news;
    }

    // A new match. The numbers go on, so a late message about an old mark can't mean a new one
    void Clear()
    {
        m_ships.clear();
        m_gone.clear();
        m_news.clear();
    }

private:
    static const size_t c_cGoneMost = 50;

    struct Ship
    {
        Mark         mark = Mark();
        unsigned int pass = 0;
        bool         bSeen = false;
        bool         bMark = false;
        bool         bStays = false;
    };

    void Tell(bool bCame, const Mark& mark)
    {
        News news = { bCame, mark };
        m_news.push_back(news);
    }

    void DropMark(Ship& ship)
    {
        if (!ship.bMark)
            return;
        Tell(false, ship.mark);
        ship.bMark = false;
    }

    std::map<int, Ship> m_ships;    // that the team saw at least once, by number
    std::vector<Mark>   m_gone;     // marks of ships that aren't in the match any more, the oldest first
    std::vector<News>   m_news;
    unsigned int        m_pass = 0;
    int                 m_idNext = 1;
};

#endif
