// The three ways to look at a sector without its map: the keys, a double click on a wormhole, and a click on a line in the chat.
// The rules are in src/Inc/sectorpick.h, and src/WinTrek/sectorpick.cpp calls them.
#include "sectorpick.h"
#include "doctest/doctest.h"

namespace
{
    SectorPickFacts InSpace()
    {
        SectorPickFacts facts;
        facts.bSetting = facts.bInSpace = true;
        return facts;
    }

    SectorPickFacts InBase()
    {
        SectorPickFacts facts;
        facts.bSetting = facts.bInBase = true;
        return facts;
    }

    const std::vector<std::pair<int, std::string>> c_sectors = { { 1, "Altair" }, { 2, "Rigel" }, { 3, "New Rigel" }, { 4, "Alpha 3" }, { 5, "" } };
}

TEST_SUITE("Other sectors: picking one without the map")
{
    TEST_CASE("in flight only the command view shows one")
    {
        SectorPickFacts facts = InSpace();
        CHECK((GetSectorPick(facts) == SectorPick::Nothing));
        facts.bCommand = true;
        CHECK((GetSectorPick(facts) == SectorPick::InFlight));
        facts.bInSpace = false;     // between the loss of our ship and the base
        CHECK((GetSectorPick(facts) == SectorPick::Nothing));
    }

    TEST_CASE("in base the live hangar shows it, and the others open the command view")
    {
        SectorPickFacts facts = InBase();
        CHECK((GetSectorPick(facts) == SectorPick::Nothing));   // Ship and parts
        facts.bHangar = true;
        CHECK((GetSectorPick(facts) == SectorPick::OpenCommand));
        facts.bLiveBase = true;
        CHECK((GetSectorPick(facts) == SectorPick::InLiveBase));
        facts = InBase();
        facts.bCommand = true;
        CHECK((GetSectorPick(facts) == SectorPick::InCommand));
    }

    TEST_CASE("nothing happens with the setting off, or while the game waits for the server")
    {
        for (SectorPickFacts facts : { InSpace(), InBase() })
        {
            facts.bCommand = facts.bHangar = facts.bLiveBase = true;
            facts.bLocked = true;
            CHECK((GetSectorPick(facts) == SectorPick::Nothing));
            facts.bLocked = false;
            facts.bSetting = false;
            CHECK((GetSectorPick(facts) == SectorPick::Nothing));
        }
    }

    TEST_CASE("the keys go through the list and around")
    {
        const std::vector<int> ids = { 7, 3, 9 };
        CHECK(GetNextSector(ids, 7, true) == 3);
        CHECK(GetNextSector(ids, 9, true) == 7);
        CHECK(GetNextSector(ids, 7, false) == 9);
        CHECK(GetNextSector(ids, 3, false) == 7);
        CHECK(GetNextSector(ids, 5, true) == 7);
        CHECK(GetNextSector(ids, -1, false) == 9);
        CHECK(GetNextSector({ 7 }, 7, true) == -1);
        CHECK(GetNextSector({}, 7, true) == -1);
    }

    TEST_CASE("the sector that a line names")
    {
        CHECK(FindNamedSector("Outpost in Altair under attack by Enemy_1", c_sectors) == 1);
        CHECK(FindNamedSector("Under attack by Scout in Rigel", c_sectors) == 2);
        CHECK(FindNamedSector("Garrison in New Rigel critically damaged", c_sectors) == 3);
        CHECK(FindNamedSector("I need a probe in Alpha 3.", c_sectors) == 4);
        CHECK(FindNamedSector("Outpost in Altair under attack by Rigel", c_sectors) == 1);
        CHECK(FindNamedSector("From Altair to Rigel", c_sectors) == 2);
        CHECK(FindNamedSector("Altair", c_sectors) == 1);
    }

    TEST_CASE("players write a sector's name in small letters too")
    {
        CHECK(FindNamedSector("we need a probe in altair", c_sectors) == 1);
        CHECK(FindNamedSector("BOMBER IN NEW RIGEL", c_sectors) == 3);
        CHECK(FindNamedSector("In rigel, not altair", c_sectors) == 2);
        CHECK(FindNamedSector("altairs", c_sectors) == -1);
    }

    TEST_CASE("only whole names count")
    {
        CHECK(FindNamedSector("Altairs", c_sectors) == -1);
        CHECK(FindNamedSector("Alpha 33", c_sectors) == -1);
        CHECK(FindNamedSector("Rigel_2 joined", c_sectors) == -1);
        CHECK(FindNamedSector("Hello there", c_sectors) == -1);
        CHECK(FindNamedSector("", c_sectors) == -1);
        CHECK(FindNamedSector("in Altair", {}) == -1);
    }

    TEST_CASE("a double click is on the same wormhole, and soon")
    {
        DoubleClick click;
        CHECK_FALSE(click.Click(4, 1000, 500));
        CHECK(click.Click(4, 1400, 500));
        CHECK_FALSE(click.Click(4, 1500, 500));     // a third one starts again
        CHECK_FALSE(click.Click(4, 2100, 500));
        CHECK_FALSE(click.Click(6, 2200, 500));
        CHECK_FALSE(click.Click(-1, 2300, 500));
        CHECK_FALSE(click.Click(-1, 2350, 500));
        CHECK_FALSE(click.Click(6, 2400, 500));
    }
}
