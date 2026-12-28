// Fitting a ship in the middle of F3 (src/Inc/shipeditor.h)
#include "doctest/doctest.h"
#include "shipeditor.h"

TEST_SUITE("Ship editor")
{
    TEST_CASE("editing needs the full live menu and a docked ship")
    {
        CHECK(UseShipEditor(true, true, true, false));
        CHECK(!UseShipEditor(false, true, true, false));
        CHECK(!UseShipEditor(true, false, true, false));
        CHECK(!UseShipEditor(true, true, false, false));
    }

    TEST_CASE("lessons and the off setting each disable editing")
    {
        CHECK(!UseShipEditor(true, true, true, true));
        CHECK(!UseShipEditor(true, true, true, false, false));
    }

    TEST_CASE("start with the ship pointed at if sold, otherwise our own")
    {
        CHECK(ShipEditorStart(7, true, 2) == 7);
        CHECK(ShipEditorStart(0, true, 2) == 0);
        CHECK(ShipEditorStart(7, false, 2) == 2);
        CHECK(ShipEditorStart(-1, true, 2) == 2);
        CHECK(ShipEditorStart(7, true, 2, false) == 2);
    }

    TEST_CASE("back closes an open list before the editor")
    {
        CHECK(GetShipBack(true, true) == ShipBack::List);
        CHECK(GetShipBack(true, false) == ShipBack::Editor);
    }

    TEST_CASE("back passes through outside the editor or when switched off")
    {
        CHECK(GetShipBack(false, true) == ShipBack::Pass);
        CHECK(GetShipBack(false, false) == ShipBack::Pass);
        CHECK(GetShipBack(true, true, false) == ShipBack::Pass);
    }
}
