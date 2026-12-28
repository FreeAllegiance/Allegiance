#include "doctest/doctest.h"
#include "scanzones.h"
#include "hudgroups.h"
#include "resetdisplay.h"

#include <initializer_list>
#include <string>

TEST_SUITE("ScanOption")
{
    TEST_CASE("The line names scan zones unless flat fog is disabled")
    {
        CHECK(std::string(GetZonesName()) == "Scan zones in F3");
        CHECK(std::string(GetZonesName(false)) == "Radar in 3D in F3");
    }

    TEST_CASE("The line follows scan zones or the old 3D setting")
    {
        for (bool old3D : { false, true })
            for (bool zones : { false, true })
            {
                CAPTURE(old3D);
                CAPTURE(zones);
                const ScanSwitch state{ zones };
                CHECK(ZonesLineIsOn(old3D, state) == zones);
                CHECK(ZonesLineIsOn(old3D, state, false) == old3D);
            }
    }

    TEST_CASE("One press changes the line and a second press puts it back")
    {
        ScanSwitch state;
        const bool start = ZonesLineIsOn(false, state);
        PressScanZones(state);
        CHECK(ZonesLineIsOn(false, state) != start);
        PressScanZones(state);
        CHECK(ZonesLineIsOn(false, state) == start);
    }

    TEST_CASE("Scan zones start off even with the old 3D setting on")
    {
        ScanSwitch state;
        CHECK_FALSE(state.zones);
        CHECK_FALSE(ZonesLineIsOn(true, state));
    }

    TEST_CASE("Both names belong with the maps")
    {
        CHECK(GetHudGroup("Scan zones in F3") == HudGroup::Maps);
        CHECK(GetHudGroup("Radar in 3D in F3") == HudGroup::Maps);
    }

    TEST_CASE("Reset turns scan zones off and keeps the old 3D radar on")
    {
        const DisplayStart zones = GetDisplayStart("Scan zones in F3", false, true);
        CHECK(zones.value == 0);
        CHECK(zones.label == "Off");
        const DisplayStart radar = GetDisplayStart("Radar in 3D in F3", false, true);
        CHECK(radar.value == 1);
        CHECK(radar.label == "On");
    }
}
