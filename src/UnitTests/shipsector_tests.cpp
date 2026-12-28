// The ship and the live sector in the new loadout (src/Inc/shipsector.h)
#include "doctest/doctest.h"
#include "shipsector.h"

TEST_SUITE("Ship sector")
{
    const ShipViewBox c_room = { 326, 150, 714, 132 };

    static void CheckBox(ShipViewBox box, ShipViewBox expected)
    {
        CHECK(box.x == expected.x);
        CHECK(box.y == expected.y);
        CHECK(box.w == expected.w);
        CHECK(box.h == expected.h);
    }

    TEST_CASE("the sector takes the right third with four pixels between the views")
    {
        const ShipViewsAtBase views = GetShipViewsAtBase(c_room, false, false);
        CheckBox(views.ship, { 326, 150, 472, 132 });
        CheckBox(views.sector, { 802, 150, 238, 132 });
    }

    TEST_CASE("Large swaps the ship and the sector")
    {
        const ShipViewsAtBase views = GetShipViewsAtBase(c_room, true, false);
        CheckBox(views.ship, { 802, 150, 238, 132 });
        CheckBox(views.sector, { 326, 150, 472, 132 });
    }

    TEST_CASE("with a list even Large keeps the small map")
    {
        const ShipViewsAtBase views = GetShipViewsAtBase({ 326, 150, 508, 132 }, true, true);
        CheckBox(views.ship, { 326, 150, 335, 132 });
        CheckBox(views.sector, { 665, 150, 169, 132 });
    }

    TEST_CASE("the ship keeps the room when it is too small or the sector is off")
    {
        const ShipViewBox narrow = { 326, 150, 8, 132 };
        const ShipViewBox flat = { 326, 150, 714, 0 };
        const ShipViewsAtBase thin = GetShipViewsAtBase(narrow, false, false);
        CheckBox(thin.ship, narrow);
        CheckBox(thin.sector, {});

        const ShipViewsAtBase shortRoom = GetShipViewsAtBase(flat, true, false);
        CheckBox(shortRoom.ship, flat);
        CheckBox(shortRoom.sector, {});

        const ShipViewsAtBase off = GetShipViewsAtBase(c_room, true, false, false);
        CheckBox(off.ship, c_room);
        CheckBox(off.sector, {});
    }

    TEST_CASE("while docked only the requested sector shows")
    {
        CHECK(ShowShipSector(7, 7, true));
        CHECK_FALSE(ShowShipSector(7, 8, true));
        CHECK_FALSE(ShowShipSector(7, -1, true));
        CHECK_FALSE(ShowShipSector(-1, -1, true));
    }

    TEST_CASE("undocking or switching off hides even the requested sector")
    {
        CHECK_FALSE(ShowShipSector(7, 7, false));
        CHECK_FALSE(ShowShipSector(7, 7, true, false));
    }
}
