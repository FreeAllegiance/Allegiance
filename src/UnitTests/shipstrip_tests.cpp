// The pages and pictures in the ship strip (src/Inc/shipstrip.h)
#include "doctest/doctest.h"
#include "shipstrip.h"

TEST_SUITE("Ship strip")
{
    TEST_CASE("eleven ships fill one page")
    {
        const ShipPage page = GetShipPage(11, 0, 11);
        CHECK(page.first == 0);
        CHECK(page.count == 11);
        CHECK(page.pages == 1);
    }

    TEST_CASE("the twelfth ship starts a new page even with room for twenty")
    {
        const ShipPage page = GetShipPage(12, 1, 20);
        CHECK(page.first == 11);
        CHECK(page.count == 1);
        CHECK(page.pages == 2);
    }

    TEST_CASE("a page outside the range gives the nearest page with ships")
    {
        const ShipPage last = GetShipPage(15, 9, 7);
        CHECK(last.first == 14);
        CHECK(last.count == 1);
        CHECK(last.pages == 3);

        const ShipPage first = GetShipPage(15, -1, 7);
        CHECK(first.first == 0);
        CHECK(first.count == 7);
        CHECK(first.pages == 3);
    }

    TEST_CASE("there are no pages without ships or room or when the strip is off")
    {
        for (ShipPage page : { GetShipPage(0, 0, 11), GetShipPage(-1, 0, 11),
                               GetShipPage(11, 0, 0), GetShipPage(11, 0, -1),
                               GetShipPage(11, 0, 11, false) }) {
            CHECK(page.first == 0);
            CHECK(page.count == 0);
            CHECK(page.pages == 0);
        }
    }

    TEST_CASE("class pictures use the model name in lowercase")
    {
        CHECK(ShipClassPath("Fig21") == "menubase/pictures/class/fig21.png");
        CHECK(ShipClassPath("A-1_B") == "menubase/pictures/class/a-1_b.png");
    }

    TEST_CASE("an empty name or a path gives no picture")
    {
        CHECK(ShipClassPath("").empty());
        CHECK(ShipClassPath("../fig21").empty());
        CHECK(ShipClassPath("a/b2").empty());
    }
}
