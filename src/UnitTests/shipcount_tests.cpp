// The launch countdown in the ship menu (src/Inc/shipcount.h)
#include "doctest/doctest.h"
#include "shipcount.h"

TEST_SUITE("Ship menu countdown")
{
    TEST_CASE("the countdown starts at three")
    {
        CHECK(ShipCountLine(3, false, false) == "Launch in 3");
    }

    TEST_CASE("the countdown shows two and one")
    {
        CHECK(ShipCountLine(2, false, false) == "Launch in 2");
        CHECK(ShipCountLine(1, false, false) == "Launch in 1");
    }

    TEST_CASE("numbers outside one through three show nothing even while launch is closed")
    {
        CHECK(ShipCountLine(0, false, false).empty());
        CHECK(ShipCountLine(-1, false, false).empty());
        CHECK(ShipCountLine(4, false, false).empty());
    }

    TEST_CASE("the countdown is hidden when launch opens or the menu is covered")
    {
        CHECK(ShipCountLine(1, true, false).empty());
        CHECK(ShipCountLine(2, false, true).empty());
    }

    TEST_CASE("switching off the countdown hides it even at three")
    {
        CHECK(ShipCountLine(3, false, false, false).empty());
    }
}
