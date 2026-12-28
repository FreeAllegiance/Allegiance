// Places for the ship and the figures under it (src/Inc/shipplaces.h)
#include "doctest/doctest.h"
#include "shipplaces.h"
#include <initializer_list>

TEST_SUITE("Ship places")
{
    void CheckBands(ShipBands bands, ShipBands expected)
    {
        CHECK(bands.picture == expected.picture);
        CHECK(bands.height == expected.height);
        CHECK(bands.stats == expected.stats);
        CHECK(bands.upgrades == expected.upgrades);
        CHECK(bands.saved == expected.saved);
        CHECK(bands.bottom == expected.bottom);
    }

    TEST_CASE("wide without a list")
    {
        CheckBands(GetShipBands(false, false), { 140, 222, 406, 496, 560, 596 });
    }

    TEST_CASE("narrow without a list")
    {
        CheckBands(GetShipBands(true, false), { 132, 204, 398, 492, 558, 596 });
    }

    TEST_CASE("the wide list has room for 196 including headings")
    {
        const ShipBands bands = GetShipBands(false, true);
        CheckBands(bands, { 140, 120, 456, 0, 0, 596 });
        CHECK(bands.stats - (bands.picture + bands.height) == 196);
    }

    TEST_CASE("the narrow list has room for 212 including headings")
    {
        const ShipBands bands = GetShipBands(true, true);
        CheckBands(bands, { 132, 112, 456, 0, 0, 596 });
        CHECK(bands.stats - (bands.picture + bands.height) == 212);
    }

    TEST_CASE("both widths leave at least 26 for the saved circles without a list")
    {
        for (bool narrow : { false, true }) {
            CAPTURE(narrow);
            const ShipBands bands = GetShipBands(narrow, false);
            CHECK(bands.bottom - bands.saved >= 26);
        }
    }

    TEST_CASE("off gives the old layout at both widths with or without a list")
    {
        for (bool narrow : { false, true }) {
            for (bool list : { false, true }) {
                CAPTURE(narrow);
                CAPTURE(list);
                CheckBands(GetShipBands(narrow, list, false), { 0, 0, 0, 0, 0, 0 });
            }
        }
    }
}
