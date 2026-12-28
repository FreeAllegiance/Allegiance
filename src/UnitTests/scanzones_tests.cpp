#include "doctest/doctest.h"
#include "scanzones.h"

#include <initializer_list>

TEST_SUITE("ScanZones")
{
    TEST_CASE("F3 starts with flat fog alone for every pair of old settings")
    {
        ScanSwitch state;
        CHECK_FALSE(state.zones);
        for (bool otherSectors : { false, true })
            for (bool old3D : { false, true })
            {
                CAPTURE(otherSectors);
                CAPTURE(old3D);
                const ScanLayers layers = GetScanLayers(true, otherSectors, old3D, state);
                CHECK(layers.flat);
                CHECK_FALSE(layers.skins);
            }
    }

    TEST_CASE("One press adds the skins even with both old settings off")
    {
        ScanSwitch state;
        PressScanZones(state);
        CHECK(state.zones);
        const ScanLayers layers = GetScanLayers(true, false, false, state);
        CHECK(layers.flat);
        CHECK(layers.skins);
    }

    TEST_CASE("Two presses leave flat fog alone on both reads")
    {
        ScanSwitch state;
        PressScanZones(state);
        PressScanZones(state);
        CHECK_FALSE(state.zones);
        for (int i = 0; i < 2; ++i)
        {
            const ScanLayers layers = GetScanLayers(true, true, true, state);
            CHECK(layers.flat);
            CHECK_FALSE(layers.skins);
            CHECK_FALSE(state.zones);
        }
    }

    TEST_CASE("Outside command view both layers stay off")
    {
        for (bool zones : { false, true })
        {
            const ScanSwitch state{ zones };
            const ScanLayers layers = GetScanLayers(false, true, true, state);
            CHECK_FALSE(layers.flat);
            CHECK_FALSE(layers.skins);
        }
    }

    TEST_CASE("With flat fog disabled the old 3D bodies include their own ground")
    {
        for (bool zones : { false, true })
        {
            const ScanSwitch state{ zones };
            const ScanLayers ground = GetScanLayers(true, true, false, state, false);
            CHECK(ground.flat);
            CHECK_FALSE(ground.skins);
            const ScanLayers bodies = GetScanLayers(true, true, true, state, false);
            CHECK_FALSE(bodies.flat);
            CHECK(bodies.skins);
        }
    }

    TEST_CASE("The old layers need command view and other sectors")
    {
        for (bool command : { false, true })
            for (bool otherSectors : { false, true })
            {
                if (command && otherSectors)
                    continue;
                for (bool old3D : { false, true })
                {
                    const ScanLayers layers = GetScanLayers(command, otherSectors, old3D, ScanSwitch(), false);
                    CHECK_FALSE(layers.flat);
                    CHECK_FALSE(layers.skins);
                }
            }
    }

    TEST_CASE("A disabled press leaves the switch as it was")
    {
        for (bool zones : { false, true })
        {
            ScanSwitch state{ zones };
            PressScanZones(state, false);
            CHECK(state.zones == zones);
        }
    }
}
