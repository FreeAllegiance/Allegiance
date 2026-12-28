// Which part stays in view and what it needs (src/Inc/shipdetails.h)
#include "doctest/doctest.h"
#include "shipdetails.h"

TEST_SUITE("Ship details")
{
    TEST_CASE("the slot under the pointer comes first")
    {
        CHECK(GetDetailSlot(6, 2, 3, 4) == 2);
    }

    TEST_CASE("the open slot comes next, then the pinned slot")
    {
        CHECK(GetDetailSlot(6, 6, 0, 4) == 0);
        CHECK(GetDetailSlot(6, -1, -1, 4) == 4);
    }

    TEST_CASE("a slot that no longer fits is dropped")
    {
        CHECK(GetDetailSlot(4, -1, -1, 4) == -1);
        CHECK(GetDetailSlot(0, 0, 0, 0) == -1);
        CHECK(GetDetailSlot(0, -1, -1, -1) == -1);
    }

    TEST_CASE("with details off the open slot still counts but the pin does not")
    {
        CHECK(GetDetailSlot(6, -1, -1, 4, false) == -1);
        CHECK(GetDetailSlot(6, -1, 3, 4, false) == 3);
        CHECK(GetDetailSlot(6, 2, 3, 4, false) == 2);
    }

    TEST_CASE("a supplied note stays as written")
    {
        CHECK(ShipNeedText(true, false, "Needs Expansion") == "Needs Expansion");
        CHECK(ShipNeedText(false, true, "$250 short") == "$250 short");
        CHECK(ShipNeedText(true, false, "Needs Expansion", false) == "Needs Expansion");
    }

    TEST_CASE("with no note a lock comes before a shortage of money")
    {
        CHECK(ShipNeedText(true, true, "") == "Unavailable here");
        CHECK(ShipNeedText(true, false, "") == "Unavailable here");
        CHECK(ShipNeedText(false, true, "") == "Not enough money");
        CHECK(ShipNeedText(false, false, "").empty());
        CHECK(ShipNeedText(true, true, "", false).empty());
        CHECK(ShipNeedText(false, true, "", false).empty());
    }
}
