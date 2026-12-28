// The ship menu, map and Launch in F3 (src/Inc/shiproom.h)
#include "doctest/doctest.h"
#include "shiproom.h"

TEST_SUITE("Ship room")
{
    static void CheckBox(ShipRoomBox box, int x, int y, int w, int h)
    {
        CHECK(box.x == x);
        CHECK(box.y == y);
        CHECK(box.w == w);
        CHECK(box.h == h);
    }

    TEST_CASE("at 1366 by 768 the menu fits between the wide rails")
    {
        const ShipRoom room = GetShipRoom(1366, 768, false);
        CheckBox(room.menu, 244, 116, 870, 464);
    }

    TEST_CASE("at 1366 by 768 the map sits above Launch in the right rail")
    {
        const ShipRoom room = GetShipRoom(1366, 768, false);
        CheckBox(room.map, 1130, 508, 228, 176);
        CheckBox(room.launch, 1130, 692, 228, 64);
    }

    TEST_CASE("at 1024 by 768 the menu and map fit with narrow rails")
    {
        const ShipRoom room = GetShipRoom(1024, 768, true);
        CheckBox(room.menu, 204, 116, 612, 464);
        CheckBox(room.map, 832, 508, 184, 176);
    }

    TEST_CASE("at 1024 by 800 Launch moves down and the menu grows taller")
    {
        const ShipRoom room = GetShipRoom(1024, 800, true);
        CheckBox(room.launch, 832, 724, 184, 64);
        CHECK(room.menu.h == 496);
    }

    TEST_CASE("at 1800 by 768 the menu grows wider and the map and Launch move right")
    {
        const ShipRoom room = GetShipRoom(1366, 768, false);
        const ShipRoom wider = GetShipRoom(1800, 768, false);
        CheckBox(wider.menu, room.menu.x, room.menu.y, room.menu.w + 434, room.menu.h);
        CheckBox(wider.map, room.map.x + 434, room.map.y, room.map.w, room.map.h);
        CheckBox(wider.launch, room.launch.x + 434, room.launch.y, room.launch.w, room.launch.h);
    }

    TEST_CASE("all three boxes are empty below 1024 by 768 or when switched off")
    {
        const ShipRoom rooms[] = {
            GetShipRoom(1023, 768, true),
            GetShipRoom(1024, 767, true),
            GetShipRoom(1366, 768, false, false)
        };
        for (const ShipRoom& room : rooms) {
            CheckBox(room.menu, 0, 0, 0, 0);
            CheckBox(room.map, 0, 0, 0, 0);
            CheckBox(room.launch, 0, 0, 0, 0);
        }
    }
}
