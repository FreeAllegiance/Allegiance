#include "doctest/doctest.h"
#include "resetpage.h"
#include <algorithm>

TEST_SUITE_BEGIN("Reset page");

TEST_CASE("Only single group bits toggle a tick")
{
    ResetQuestion state;
    CHECK(ResetSelection(state.ticks, false) == 0);
    CHECK(ResetTickLabel(state.ticks) == "Reset the 0 ticked");
    state = TickReset(state, resetHud);
    CHECK(state.ticks == 8);
    state = TickReset(state, resetPlaces);
    CHECK(ResetTickLabel(state.ticks) == "Reset the 2 ticked");
    CHECK(ResetSelection(state.ticks, false) == 24);
    state = TickReset(state, resetHud);
    CHECK(state.ticks == 16);
    CHECK(TickReset(state, 0).ticks == 16);
    CHECK(TickReset(state, 3).ticks == 16);
    CHECK(TickReset(state, 64).ticks == 16);
}

TEST_CASE("Everything includes Controls and places only when ticked")
{
    CHECK(ResetSelection(0, true) == 46);
    CHECK(ResetSelection(resetControls, true) == 47);
    CHECK(ResetSelection(resetPlaces, true) == 62);
    CHECK(ResetSelection(resetControls | resetPlaces, true) == 63);
    CHECK(ResetSelection(128, true) == 46);
    CHECK(ResetSelection(128 | 24, false) == 24);
    CHECK(ResetTickLabel(128) == "Reset the 0 ticked");
}

TEST_CASE("Yes applies the pending selection once")
{
    ResetQuestion state{ 24, 0 };
    CHECK(FinishReset(state, true) == 0);
    CHECK(state.ticks == 24);
    state = AskReset(state, false);
    CHECK(state.ticks == 24);
    CHECK(state.pending == 24);
    CHECK(FinishReset(state, true) == 24);
    CHECK(state.pending == 0);
    CHECK(state.ticks == 0);
    CHECK(FinishReset(state, true) == 0);
}

TEST_CASE("Cancel keeps the ticks and changing a tick cancels the question")
{
    ResetQuestion state{ resetControls, 0 };
    state = AskReset(state, true);
    CHECK(state.pending == 47);
    CHECK(FinishReset(state, false) == 0);
    CHECK(state.pending == 0);
    CHECK(state.ticks == 1);

    state = AskReset(state, true);
    CHECK(state.pending == 47);
    state = TickReset(state, resetPlaces);
    CHECK(state.pending == 0);
    CHECK(FinishReset(state, true) == 0);
    CHECK(state.ticks == 17);
}

TEST_CASE("With the Reset page off even an old question does no work")
{
    ResetQuestion state{ 63, 63 };
    CHECK(ResetSelection(state.ticks, false, false) == 0);
    CHECK(ResetSelection(state.ticks, true, false) == 0);
    CHECK(AskReset(state, false, false).pending == 0);
    CHECK(AskReset(state, true, false).pending == 0);
    CHECK(FinishReset(state, true, false) == 0);
    CHECK(state.pending == 0);
    CHECK(state.ticks == 63);
}

TEST_CASE("Places override the reset group of the section")
{
    CHECK(ResetGroup("Controls", false) == 1);
    CHECK(ResetGroup("Sound", false) == 2);
    CHECK(ResetGroup("Graphics", false) == 4);
    CHECK(ResetGroup("HUD style", false) == 8);
    CHECK(ResetGroup("Game and chat", false) == 32);
    CHECK(ResetGroup("HUD style", true) == 16);
    CHECK(ResetGroup("Reset", false) == 0);
    CHECK(ResetGroup("Help", false) == 0);
    CHECK(ResetGroup("Unknown section", false) == 0);
}

TEST_CASE("The eight place names repeat in order for each screen")
{
    const auto keys = ResetPlaceKeys("");
    REQUIRE(keys.size() == 24);
    const char* screens[] = { "Flight", "Command", "Hangar" };
    const char* names[] = { "chat", "map", "weapons", "cargo", "target", "news", "tips", "order" };
    int i = 0;
    for (const char* screen : screens)
    {
        for (const char* name : names)
        {
            CAPTURE(i);
            CHECK(keys[i] == std::string("HudPlace") + screen + "_" + name);
            ++i;
        }
    }
}

TEST_CASE("Extra place names split on whitespace and keep the first occurrence")
{
    const auto keys = ResetPlaceKeys("map  panel_1 panel_1 order");
    CHECK(keys.size() == 27);
    CHECK(ResetPlaceKeys("map\tpanel_1\npanel_1 order") == keys);
    const char* screens[] = { "Flight", "Command", "Hangar" };
    for (const char* screen : screens)
    {
        CAPTURE(screen);
        const std::string prefix = std::string("HudPlace") + screen + "_";
        CHECK(std::count(keys.begin(), keys.end(), prefix + "map") == 1);
        CHECK(std::count(keys.begin(), keys.end(), prefix + "panel_1") == 1);
        CHECK(std::count(keys.begin(), keys.end(), prefix + "order") == 1);
        auto panel = std::find(keys.begin(), keys.end(), prefix + "panel_1");
        auto order = std::find(keys.begin(), keys.end(), prefix + "order");
        CHECK(panel < order);
    }
}

TEST_SUITE_END();
