// Start in Game setup saves first, and the match starts once the server has every change. The rule is in src/Inc/setupsaved.h, and
// src/WinTrek/newgamescreen.cpp calls it with what it asked for and with what the server sent.
#include "../FedSrv/pch.h"
#include <setupsaved.h>
#include "doctest/doctest.h"

namespace
{

typedef std::vector<std::string> Names;

MissionParams Usual()
{
    MissionParams mp;
    mp.Reset();
    return mp;
}

// What isn't saved when the owner changed only this
Names After(void (*fnChange)(MissionParams&))
{
    MissionParams asked = Usual();
    fnChange(asked);
    return GetSettingsNotSaved(asked, Usual());
}

}

TEST_SUITE("Game setup: saved before the start")
{
    TEST_CASE("nothing is missing when the server has what was asked for")
    {
        MissionParams asked = Usual();
        asked.iLives = 7;
        asked.dtGameLength = 1800.0f;
        asked.bAllowFriendlyFire = !asked.bAllowFriendlyFire;
        strcpy_s(asked.szCustomMapFile, "m2brass");
        CHECK(GetSettingsNotSaved(asked, asked).empty());
        CHECK(GetSettingsNotSaved(asked, Usual()) == Names{ "Map", "Lives", "Time limit", "Friendly fire" });
    }

    TEST_CASE("what players can't change doesn't count")
    {
        MissionParams has = Usual();
        has.timeStart = Time(12345);
        has.verIGCcore = 99;
        has.bAllowEmptyTeams = !has.bAllowEmptyTeams; // one team is switched off
        has.rgCivID[0] = 3;                           // its commander chose a faction
        has.bWaitingRoom = !has.bWaitingRoom;
        CHECK(GetSettingsNotSaved(Usual(), has).empty());
    }

    TEST_CASE("every setting has the name that the screen has for it")
    {
        CHECK(After([](MissionParams& mp) { strcpy_s(mp.strGameName, "Friday"); }) == Names{ "Name" });
        CHECK(After([](MissionParams& mp) { strcpy_s(mp.strGamePassword, "secret"); }) == Names{ "Password" });
        CHECK(After([](MissionParams& mp) { mp.nTeams += 1; }) == Names{ "Teams" });
        CHECK(After([](MissionParams& mp) { mp.nMaxPlayersPerTeam += 1; }) == Names{ "Players per team" });
        CHECK(After([](MissionParams& mp) { mp.nMinPlayersPerTeam += 1; }) == Names{ "Players per team" });
        CHECK(After([](MissionParams& mp) { mp.iMaxImbalance += 1; }) == Names{ "Most a team may be ahead" });
        CHECK(After([](MissionParams& mp) { mp.iMinRank += 1; }) == Names{ "Skill level" });
        CHECK(After([](MissionParams& mp) { strcpy_s(mp.szCustomMapFile, "m2brass"); }) == Names{ "Map" });
        CHECK(After([](MissionParams& mp) { mp.iMapSize += 1; }) == Names{ "Map size" });
        CHECK(After([](MissionParams& mp) { mp.iRandomEncounters += 1; }) == Names{ "Links between sectors" });
        CHECK(After([](MissionParams& mp) { mp.iLives += 1; }) == Names{ "Lives" });
        CHECK(After([](MissionParams& mp) { mp.dtGameLength += 60.0f; }) == Names{ "Time limit" });
        CHECK(After([](MissionParams& mp) { mp.iGoalConquestPercentage -= 1; }) == Names{ "Bases to conquer" });
        CHECK(After([](MissionParams& mp) { mp.iGoalTerritoryPercentage -= 1; }) == Names{ "Sectors to hold" });
        CHECK(After([](MissionParams& mp) { mp.nGoalTeamKills += 1; }) == Names{ "Kills" });
        CHECK(After([](MissionParams& mp) { mp.fGoalTeamMoney += 1.0f; }) == Names{ "Money" });
        CHECK(After([](MissionParams& mp) { mp.nGoalFlagsCount += 1; }) == Names{ "Flags" });
        CHECK(After([](MissionParams& mp) { mp.nGoalArtifactsCount += 1; }) == Names{ "Artifacts" });
        CHECK(After([](MissionParams& mp) { mp.fStartingMoney += 1.0f; }) == Names{ "Starting money" });
        CHECK(After([](MissionParams& mp) { mp.fHe3Density += 1.0f; }) == Names{ "Total money" });
        CHECK(After([](MissionParams& mp) { mp.nPlayerSectorMineableAsteroids += 1; }) == Names{ "Resources" });
        CHECK(After([](MissionParams& mp) { mp.nNeutralSectorSpecialAsteroids += 1; }) == Names{ "Resources" });
        CHECK(After([](MissionParams& mp) { mp.nNeutralSectorAsteroids += 1; }) == Names{ "Asteroids" });
        CHECK(After([](MissionParams& mp) { mp.nPlayerSectorTreasures += 1; }) == Names{ "Treasures" });
        CHECK(After([](MissionParams& mp) { mp.nInitialMinersPerTeam += 1; }) == Names{ "Miners at the start" });
        CHECK(After([](MissionParams& mp) { mp.nMaxDronesPerTeam += 1; }) == Names{ "Most drones" });
        CHECK(After([](MissionParams& mp) { mp.bEjectPods = !mp.bEjectPods; }) == Names{ "Escape pods" });
        CHECK(After([](MissionParams& mp) { mp.bAllowFriendlyFire = !mp.bAllowFriendlyFire; }) == Names{ "Friendly fire" });
        CHECK(After([](MissionParams& mp) { mp.bAllowDefections = !mp.bAllowDefections; }) == Names{ "Changing teams" });
        CHECK(After([](MissionParams& mp) { mp.bAllowJoiners = !mp.bAllowJoiners; }) == Names{ "Joining later" });
        CHECK(After([](MissionParams& mp) { mp.bSquadGame = !mp.bSquadGame; }) == Names{ "Squad game" });
        CHECK(After([](MissionParams& mp) { mp.bInvulnerableStations = !mp.bInvulnerableStations; }) == Names{ "Bases can't be hurt" });
        CHECK(After([](MissionParams& mp) { mp.bAllowAlliedRip = !mp.bAllowAlliedRip; }) == Names{ "Ripcord to allies" });
        CHECK(After([](MissionParams& mp) { mp.bShowMap = !mp.bShowMap; }) == Names{ "Show the map" });
        CHECK(After([](MissionParams& mp) { mp.bAllowDevelopments = !mp.bAllowDevelopments; }) == Names{ "Developments" });
        CHECK(After([](MissionParams& mp) { mp.bAllowShipyardPath = !mp.bAllowShipyardPath; }) == Names{ "Shipyards" });
        CHECK(After([](MissionParams& mp) { mp.bAllowTacticalPath = !mp.bAllowTacticalPath; }) == Names{ "Tactical" });
        CHECK(After([](MissionParams& mp) { mp.bAllowExpansionPath = !mp.bAllowExpansionPath; }) == Names{ "Expansion" });
        CHECK(After([](MissionParams& mp) { mp.bAllowSupremacyPath = !mp.bAllowSupremacyPath; }) == Names{ "Supremacy" });
        CHECK(After([](MissionParams& mp) { mp.featuresChanged = 1; }) == Names{ "Features" });
    }

    TEST_CASE("what the owner reads")
    {
        CHECK(GetNotSavedText({ "Squad game" }, true) == "The server didn't take Squad game. It has the rest of your changes. The match didn't start.");
        CHECK(GetNotSavedText({ "Lives", "Kills", "Flags" }, false) == "The server didn't take Lives, Kills and Flags. It has the rest of your changes.");
        // one map that the server doesn't offer keeps all of them back, so only the map is named
        CHECK(IsMapRefused({ "Teams", "Map", "Lives" }));
        CHECK_FALSE(IsMapRefused({ "Teams", "Map size" }));
        CHECK(GetNotSavedText({ "Teams", "Map", "Lives" }, true)
            == "This server doesn't offer that map, so your changes aren't saved. Choose another map. The match didn't start.");
        CHECK(GetNotSavedText({}, true) == "The server didn't answer, so your changes may not be saved. The match didn't start.");
    }
}
