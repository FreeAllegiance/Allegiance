// Which ship F3 shows beside the list and when Take is available (src/Inc/shipquick.h)
#include "doctest/doctest.h"
#include "shipquick.h"

TEST_SUITE("Ship preview on F3")
{
    const std::vector<QuickHull> c_rows = { {4, false, false}, {8, true, false}, {12, false, true} };

    TEST_CASE("pointing at a ship shows it even when its row is gray")
    {
        CHECK(QuickHullIndex(c_rows, 4) == 0);
        CHECK(QuickHullIndex(c_rows, 12) == 2);
    }

    TEST_CASE("a missing id falls back to the current ship then the first row")
    {
        CHECK(QuickHullIndex(c_rows, -1) == 1);
        CHECK(QuickHullIndex(c_rows, 99) == 1);

        const std::vector<QuickHull> rows = { c_rows[0], c_rows[2] };
        CHECK(QuickHullIndex(rows, -1) == 0);
        CHECK(QuickHullIndex(rows, 99) == 0);
    }

    TEST_CASE("an empty list or switching the preview off shows no ship")
    {
        CHECK(QuickHullIndex({}, 4) == -1);
        CHECK(QuickHullIndex(c_rows, 4, false) == -1);
    }

    TEST_CASE("with the menu open and the player idle Take needs a different flyable ship")
    {
        CHECK(QuickHullButton(c_rows[0], true, false));
        CHECK_FALSE(QuickHullButton(c_rows[1], true, false));
        CHECK_FALSE(QuickHullButton(c_rows[2], true, false));
    }

    TEST_CASE("Take is disabled when closed, busy, switched off or given an invalid id")
    {
        CHECK_FALSE(QuickHullButton(c_rows[0], false, false));
        CHECK_FALSE(QuickHullButton(c_rows[0], true, true));
        CHECK_FALSE(QuickHullButton(c_rows[0], true, false, false));
        CHECK_FALSE(QuickHullButton({-1, false, false}, true, false));
    }
}
