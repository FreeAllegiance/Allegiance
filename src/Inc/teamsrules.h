#ifndef _TEAMSRULES_H_
#define _TEAMSRULES_H_

// The rules of the teams panel in the new hangar (teamspanel.cpp). They take plain values and need nothing else of the game, so tests
// can call them.
#include <algorithm>
#include <string>
#include <vector>
#include <cctype>

// Somebody in the list of a team
struct TeamsRow {
    int         id = 0;             // the ShipID
    bool        bHuman = true;
    bool        bCommander = false;
    bool        bMe = false;
    bool        bAsking = false;    // isn't in the team, and waits for our commander to say yes or no
    bool        bOld = false;       // what we know of an enemy isn't up to date
    std::string strName;
    std::string strShip;
    std::string strPlace;
    std::string strWing;            // empty for other teams, as the old pane does
    std::string strState;           // the small second line, see GetTeamsState
    int         rank = -1;          // -1 for drones
    int         cKills = 0;
    int         cDeaths = 0;
    int         money = -1;         // -1 if we may not see it
    int         pilotActivity = 0, pilotRole = 0;

    bool IsSamePerson(const TeamsRow& other) const
    {
        return id == other.id && bHuman == other.bHuman && bCommander == other.bCommander && bMe == other.bMe && bAsking == other.bAsking
            && bOld == other.bOld;
    }
    bool operator==(const TeamsRow& other) const
    {
        return IsSamePerson(other) && strName == other.strName && strShip == other.strShip && strPlace == other.strPlace
            && strWing == other.strWing && strState == other.strState && rank == other.rank && cKills == other.cKills
            && cDeaths == other.cDeaths && money == other.money
            && pilotActivity == other.pilotActivity && pilotRole == other.pilotRole;
    }
};

enum class TeamsSort { Name, Ship, Place, Wing, Rank, Kills, Money }; // the columns, in the order of the script

inline int CompareNoCase(const std::string& a, const std::string& b)
{
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        const int difference = tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]);
        if (difference)
            return difference;
    }
    return (int)a.size() - (int)b.size();
}

// Whoever asks to join always comes first, because they wait for an answer, and drones come last. By name puts the commander before the
// other players. The best rank, the most kills and the most money come first. Reversed turns that around within the players and the drones.
inline void SortTeamsRows(std::vector<TeamsRow>& rows, TeamsSort sort, bool bReversed)
{
    const int direction = bReversed ? -1 : 1;
    auto fnGroup = [sort](const TeamsRow& row) {
        return row.bAsking ? 0 : !row.bHuman ? 3 : sort == TeamsSort::Name && row.bCommander ? 1 : 2;
    };
    auto fnCompare = [sort](const TeamsRow& a, const TeamsRow& b) {
        switch (sort) {
        case TeamsSort::Ship:   return CompareNoCase(a.strShip, b.strShip);
        case TeamsSort::Place:  return CompareNoCase(a.strPlace, b.strPlace);
        case TeamsSort::Wing:   return CompareNoCase(a.strWing, b.strWing);
        case TeamsSort::Rank:   return b.rank - a.rank;
        case TeamsSort::Kills:  return b.cKills != a.cKills ? b.cKills - a.cKills : a.cDeaths - b.cDeaths;
        case TeamsSort::Money:  return a.money == b.money ? 0 : a.money > b.money ? -1 : 1;
        default:                return CompareNoCase(a.strName, b.strName);
        }
    };
    std::stable_sort(rows.begin(), rows.end(), [&](const TeamsRow& a, const TeamsRow& b) {
        const int group = fnGroup(a) - fnGroup(b);
        if (group)
            return group < 0;
        const int compared = direction * fnCompare(a, b);
        return compared ? compared < 0 : CompareNoCase(a.strName, b.strName) < 0;
    });
}

// Whose pay goes where, seen from us
enum class PayGoes { Nowhere, FromUsToThem, FromThemToUs, ToSomebodyElse };

// The second line of somebody in the list, empty if there is nothing to say
inline std::string GetTeamsState(bool bCommander, bool bAsking, const std::string& strOrders, PayGoes pay, const std::string& strPaid)
{
    std::string str;
    auto fnAdd = [&str](const std::string& strMore) {
        if (!strMore.empty())
            str += (str.empty() ? "" : " \xB7 ") + strMore;
    };
    if (bAsking)
        return "Asks to join your team";
    fnAdd(bCommander ? "Commander" : "");
    fnAdd(pay == PayGoes::FromUsToThem ? "Gets your pay"
        : pay == PayGoes::FromThemToUs ? "Gives you their pay"
        : pay == PayGoes::ToSomebodyElse ? "Gives their pay to " + strPaid : "");
    fnAdd(strOrders);
    return str;
}

// Under the name of a team: how many players it has. Requests are the people who ask to join it, which only its commander sees.
inline std::string GetTeamsCount(int cPlayers, int cRequests, bool bAllied)
{
    std::string str = std::to_string(cPlayers) + (cPlayers == 1 ? " player" : " players");
    if (cRequests > 0)
        str += " \xB7 " + std::to_string(cRequests) + (cRequests == 1 ? " wants in" : " want in");
    else if (bAllied)
        str += " \xB7 ally";
    return str;
}

// The team whose list shows: the chosen one, or ours if that one is gone
inline int GetShownTeam(int idChosen, int idOurs, const std::vector<int>& idsShown)
{
    return std::find(idsShown.begin(), idsShown.end(), idChosen) != idsShown.end() ? idChosen : idOurs;
}

#endif
