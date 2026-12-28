// Removing a saved match and selecting the next row (src/Inc/matchdelete.h).
#include "doctest/doctest.h"
#include "matchdelete.h"
#include <climits>

TEST_SUITE_BEGIN("Remove a saved match");

TEST_CASE("The confirmed match can be removed if it is still selected and unchanged")
{
    CHECK(CanRemoveMatch("A", "A", true, false));
}

TEST_CASE("Empty keys or a different selection prevent removal")
{
    CHECK_FALSE(CanRemoveMatch("", "", true, false));
    CHECK_FALSE(CanRemoveMatch("A", "B", true, false));
}

TEST_CASE("A changed file, editing or turning removal off each prevent removal")
{
    CHECK_FALSE(CanRemoveMatch("A", "A", false, false));
    CHECK_FALSE(CanRemoveMatch("A", "A", true, true));
    CHECK_FALSE(CanRemoveMatch("A", "A", true, false, false));
}

TEST_CASE("Removing a middle row keeps the selection at the same index")
{
    CHECK(AfterMatchRemoval(2, 6) == 2);
}

TEST_CASE("Removing the last row selects the previous row or none")
{
    CHECK(AfterMatchRemoval(6, 6) == 5);
    CHECK(AfterMatchRemoval(0, 0) == -1);
}

TEST_CASE("An index outside the remaining rows selects the nearest end")
{
    CHECK(AfterMatchRemoval(-1, 4) == 0);
    CHECK(AfterMatchRemoval(INT_MAX, 2) == 1);
}

TEST_SUITE_END();
