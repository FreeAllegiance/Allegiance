#ifndef _SETUPSAVED_H_
#define _SETUPSAVED_H_

// After "Save changes" or Start in Game setup: which of the settings the owner asked for the server doesn't have, by their names on the
// screen. The server sends the settings it has, and no other answer. Params is MissionParams (igc.h). src/WinTrek/newgamescreen.cpp calls this.
#include <cstring>
#include <string>
#include <vector>

template <class Params>
std::vector<std::string> GetSettingsNotSaved(const Params& asked, const Params& has)
{
    std::vector<std::string> names;
    auto fnCheck = [&names](const char* szName, bool bSame) {
        if (!bSame)
            names.push_back(szName);
    };
    fnCheck("Name", std::strcmp(asked.strGameName, has.strGameName) == 0);
    fnCheck("Password", std::strcmp(asked.strGamePassword, has.strGamePassword) == 0);
    fnCheck("Teams", asked.nTeams == has.nTeams);
    fnCheck("Players per team", asked.nMinPlayersPerTeam == has.nMinPlayersPerTeam && asked.nMaxPlayersPerTeam == has.nMaxPlayersPerTeam);
    fnCheck("Most a team may be ahead", asked.iMaxImbalance == has.iMaxImbalance);
    fnCheck("Skill level", asked.iMinRank == has.iMinRank && asked.iMaxRank == has.iMaxRank);
    fnCheck("Map", std::strcmp(asked.szCustomMapFile, has.szCustomMapFile) == 0 && asked.mmMapType == has.mmMapType);
    fnCheck("Map size", asked.iMapSize == has.iMapSize);
    fnCheck("Links between sectors", asked.iRandomEncounters == has.iRandomEncounters);

    fnCheck("Lives", asked.iLives == has.iLives);
    fnCheck("Time limit", asked.dtGameLength == has.dtGameLength);
    fnCheck("Bases to conquer", asked.iGoalConquestPercentage == has.iGoalConquestPercentage);
    fnCheck("Sectors to hold", asked.iGoalTerritoryPercentage == has.iGoalTerritoryPercentage);
    fnCheck("Kills", asked.nGoalTeamKills == has.nGoalTeamKills);
    fnCheck("Money", asked.fGoalTeamMoney == has.fGoalTeamMoney);
    fnCheck("Flags", asked.nGoalFlagsCount == has.nGoalFlagsCount);
    fnCheck("Artifacts", asked.nGoalArtifactsCount == has.nGoalArtifactsCount);

    fnCheck("Starting money", asked.fStartingMoney == has.fStartingMoney);
    fnCheck("Total money", asked.fHe3Density == has.fHe3Density);
    fnCheck("Resources", asked.nPlayerSectorMineableAsteroids == has.nPlayerSectorMineableAsteroids
        && asked.nNeutralSectorMineableAsteroids == has.nNeutralSectorMineableAsteroids
        && asked.nPlayerSectorSpecialAsteroids == has.nPlayerSectorSpecialAsteroids
        && asked.nNeutralSectorSpecialAsteroids == has.nNeutralSectorSpecialAsteroids);
    fnCheck("Asteroids", asked.nPlayerSectorAsteroids == has.nPlayerSectorAsteroids && asked.nNeutralSectorAsteroids == has.nNeutralSectorAsteroids);
    fnCheck("Treasures", asked.nPlayerSectorTreasures == has.nPlayerSectorTreasures && asked.nNeutralSectorTreasures == has.nNeutralSectorTreasures
        && asked.nPlayerSectorTreasureRate == has.nPlayerSectorTreasureRate && asked.nNeutralSectorTreasureRate == has.nNeutralSectorTreasureRate);
    fnCheck("Miners at the start", asked.nInitialMinersPerTeam == has.nInitialMinersPerTeam);
    fnCheck("Most drones", asked.nMaxDronesPerTeam == has.nMaxDronesPerTeam);

    fnCheck("Escape pods", asked.bEjectPods == has.bEjectPods);
    fnCheck("Friendly fire", asked.bAllowFriendlyFire == has.bAllowFriendlyFire);
    fnCheck("Changing teams", asked.bAllowDefections == has.bAllowDefections);
    fnCheck("Joining later", asked.bAllowJoiners == has.bAllowJoiners);
    fnCheck("Squad game", asked.bSquadGame == has.bSquadGame);
    fnCheck("Bases can't be hurt", asked.bInvulnerableStations == has.bInvulnerableStations);
    fnCheck("Ripcord to allies", asked.bAllowAlliedRip == has.bAllowAlliedRip);
    fnCheck("Show the map", asked.bShowMap == has.bShowMap);

    fnCheck("Developments", asked.bAllowDevelopments == has.bAllowDevelopments);
    fnCheck("Shipyards", asked.bAllowShipyardPath == has.bAllowShipyardPath);
    fnCheck("Tactical", asked.bAllowTacticalPath == has.bAllowTacticalPath);
    fnCheck("Expansion", asked.bAllowExpansionPath == has.bAllowExpansionPath);
    fnCheck("Supremacy", asked.bAllowSupremacyPath == has.bAllowSupremacyPath);
    fnCheck("Features", asked.featuresChanged == has.featuresChanged);
    return names;
}

// A map that this server doesn't offer (HostMayPickMap) keeps it from taking any of the settings that came with it
inline bool IsMapRefused(const std::vector<std::string>& names)
{
    for (const std::string& strName : names)
        if (strName == "Map")
            return true;
    return false;
}

// What the owner reads then. No names: the server didn't answer
inline std::string GetNotSavedText(const std::vector<std::string>& names, bool bStarting)
{
    std::string strText;
    if (names.empty())
        strText = "The server didn't answer, so your changes may not be saved.";
    else if (IsMapRefused(names))
        strText = "This server doesn't offer that map, so your changes aren't saved. Choose another map.";
    else {
        strText = "The server didn't take ";
        for (size_t i = 0; i < names.size(); ++i)
            strText += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
        strText += ". It has the rest of your changes.";
    }
    return bStarting ? strText + " The match didn't start." : strText;
}

#endif
