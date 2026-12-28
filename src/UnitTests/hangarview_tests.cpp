// The choices for what the new hangar shows of the world outside (src/Inc/hangarview.h)
#include "doctest/doctest.h"
#include "hangarview.h"

TEST_SUITE("Hangar view")
{
    const HangarView c_views[] = { HangarView::LiveSector, HangarView::LiveWindow, HangarView::SectorMap, HangarView::Ship };

    TEST_CASE("each choice is the same one after a restart")
    {
        for (HangarView view : c_views)
            CHECK(GetHangarView(view == HangarView::LiveSector, GetHangarPlace(view)) == view);
    }

    TEST_CASE("the older setting alone means what it meant")
    {
        CHECK(GetHangarView(true, "ship") == HangarView::LiveSector);
        CHECK(GetHangarView(false, "ship") == HangarView::Ship);
        // it wins, because a game from before the others were there only changes that one
        CHECK(GetHangarView(true, "window") == HangarView::LiveSector);
        CHECK(GetHangarView(true, "map") == HangarView::LiveSector);
    }

    TEST_CASE("a word that nobody knows is the ship")
    {
        CHECK(GetHangarView(false, "") == HangarView::Ship);
        CHECK(GetHangarView(false, "Window") == HangarView::Ship);
    }

    TEST_CASE("clicking goes through all four and back to the first")
    {
        HangarView view = HangarView::LiveSector;
        for (HangarView expected : { HangarView::LiveWindow, HangarView::SectorMap, HangarView::Ship, HangarView::LiveSector }) {
            view = GetNextHangarView(view);
            CHECK(view == expected);
        }
    }

    TEST_CASE("each has a name of its own in the menu")
    {
        for (HangarView view : c_views) {
            CHECK(!std::string(GetHangarViewText(view)).empty());
            for (HangarView other : c_views)
                CHECK((view == other) == (std::string(GetHangarViewText(view)) == GetHangarViewText(other)));
        }
    }

    TEST_CASE("the window is where the script put it, counted from the bottom")
    {
        // as livewindow.lua places it at 2560 x 1440
        const LiveWindowPlace place = GetLiveWindowPlace(101, 433, 1035, 582, 1440);
        CHECK(place.left == 101);
        CHECK(place.right == 1136);
        CHECK(place.top == 1007);
        CHECK(place.bottom == 425);

        const LiveWindowPlace all = GetLiveWindowPlace(0, 0, 1920, 1080, 1080);
        CHECK(all.left == 0);
        CHECK(all.bottom == 0);
        CHECK(all.right == 1920);
        CHECK(all.top == 1080);
    }
}
