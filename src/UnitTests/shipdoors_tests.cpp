// The choice of a door beside Launch (src/Inc/shipdoors.h)
#include "doctest/doctest.h"
#include "shipdoors.h"

TEST_SUITE("Ship doors")
{
    TEST_CASE("the line names the lit door and gives the count")
    {
        CHECK(ShipDoorLine(3, 2) == "Door 2 of 3");
    }

    TEST_CASE("the last of six doors can be lit")
    {
        CHECK(ShipDoorLine(6, 6) == "Door 6 of 6");
    }

    TEST_CASE("zero or a button outside the range means next in turn")
    {
        CHECK(ShipDoorLine(2, 0) == "Next in turn");
        CHECK(ShipDoorLine(2, -1) == "Next in turn");
        CHECK(ShipDoorLine(2, 3) == "Next in turn");
    }

    TEST_CASE("fewer than two or more than six doors leave no line or space")
    {
        for (int count : { 0, 1, 7 }) {
            CHECK(ShipDoorLine(count, 1).empty());
            CHECK(ShipDoorSpace(count, false) == 0);
            CHECK(ShipDoorSpace(count, true) == 0);
        }
    }

    TEST_CASE("two and six doors need the same space in each layout")
    {
        for (int count : { 2, 6 }) {
            CAPTURE(count);
            CHECK(ShipDoorSpace(count, false) == 41);
            CHECK(ShipDoorSpace(count, true) == 63);
        }
    }

    TEST_CASE("turning the choice off leaves no line or space")
    {
        CHECK(ShipDoorLine(3, 2, false).empty());
        CHECK(ShipDoorSpace(3, false, false) == 0);
        CHECK(ShipDoorSpace(3, true, false) == 0);
    }
}
