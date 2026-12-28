#include "doctest/doctest.h"
#include "hudgroups.h"

TEST_SUITE_BEGIN("HUD style");

TEST_CASE("The five groups have these names in order")
{
    const char* names[] = { "Flying", "Maps", "Hangar", "Labels", "See-through" };
    for (int i = 0; i < 5; ++i)
    {
        CAPTURE(i);
        CHECK(std::string(HudGroupName(static_cast<HudGroup>(i))) == names[i]);
    }
    CHECK(std::string(HudGroupName(HudGroup::None)).empty());
}

TEST_CASE("Settings in Flying")
{
    CHECK(GetHudGroup("HUD style") == HudGroup::Flying);
    CHECK(GetHudGroup("Round bars and reticle") == HudGroup::Flying);
    CHECK(GetHudGroup("HUD weapons and cargo") == HudGroup::Flying);
    CHECK(GetHudGroup("HUD target") == HudGroup::Flying);
    CHECK(GetHudGroup("HUD messages") == HudGroup::Flying);
    CHECK(GetHudGroup("HUD chat") == HudGroup::Flying);
    CHECK(GetHudGroup("Size of the round bars") == HudGroup::Flying);
    CHECK(GetHudGroup("Size of the aiming mark") == HudGroup::Flying);
    CHECK(GetHudGroup("Places of the HUD") == HudGroup::Flying);
    CHECK(GetHudGroup("Escape menu") == HudGroup::Flying);
    CHECK(GetHudGroup("Home screen") == HudGroup::Flying);
}

TEST_CASE("Settings in Maps")
{
    CHECK(GetHudGroup("HUD map") == HudGroup::Maps);
    CHECK(GetHudGroup("Chat and map in flight") == HudGroup::Maps);
    CHECK(GetHudGroup("Your ship while you look") == HudGroup::Maps);
    CHECK(GetHudGroup("Other sectors in F3") == HudGroup::Maps);
    CHECK(GetHudGroup("Radar in 3D in F3") == HudGroup::Maps);
}

TEST_CASE("Settings in Hangar")
{
    CHECK(GetHudGroup("Hangar") == HudGroup::Hangar);
    CHECK(GetHudGroup("View in the new hangar") == HudGroup::Hangar);
    CHECK(GetHudGroup("Map in the new hangar") == HudGroup::Hangar);
    CHECK(GetHudGroup("Pictures in the new loadout") == HudGroup::Hangar);
    CHECK(GetHudGroup("Ship list in the new loadout") == HudGroup::Hangar);
    CHECK(GetHudGroup("Buy button in the new loadout") == HudGroup::Hangar);
    CHECK(GetHudGroup("Balance buttons of the team screen") == HudGroup::Hangar);
}

TEST_CASE("Colors go under Labels and Transparency goes under See-through")
{
    CHECK(GetHudGroup("Colors") == HudGroup::Labels);
    CHECK(GetHudGroup("Marker colors") == HudGroup::Labels);
    CHECK(GetHudGroup("Transparency") == HudGroup::SeeThrough);
}

TEST_CASE("The original Graphics settings and an unknown name have no HUD group")
{
    CHECK(GetHudGroup("Screen") == HudGroup::None);
    CHECK(GetHudGroup("Smooth edges") == HudGroup::None);
    CHECK(GetHudGroup("Wait for the screen (VSync)") == HudGroup::None);
    CHECK(GetHudGroup("Texture size") == HudGroup::None);
    CHECK(GetHudGroup("Brighter") == HudGroup::None);
    CHECK(GetHudGroup("Darker") == HudGroup::None);
    CHECK(GetHudGroup("Higher resolution") == HudGroup::None);
    CHECK(GetHudGroup("Lower resolution") == HudGroup::None);
    CHECK(GetHudGroup("Background") == HudGroup::None);
    CHECK(GetHudGroup("Posters") == HudGroup::None);
    CHECK(GetHudGroup("Stars") == HudGroup::None);
    CHECK(GetHudGroup("Debris") == HudGroup::None);
    CHECK(GetHudGroup("Smoke and particles") == HudGroup::None);
    CHECK(GetHudGroup("Engine trails") == HudGroup::None);
    CHECK(GetHudGroup("Blinking lights") == HudGroup::None);
    CHECK(GetHudGroup("Lens flare") == HudGroup::None);
    CHECK(GetHudGroup("Light from two sides") == HudGroup::None);
    CHECK(GetHudGroup("Unknown option") == HudGroup::None);
}

TEST_CASE("With HUD groups off even known settings have no group")
{
    CHECK(GetHudGroup("HUD style", false) == HudGroup::None);
    CHECK(GetHudGroup("HUD map", false) == HudGroup::None);
    CHECK(GetHudGroup("Hangar", false) == HudGroup::None);
    CHECK(GetHudGroup("Colors", false) == HudGroup::None);
    CHECK(GetHudGroup("Transparency", false) == HudGroup::None);
}

TEST_CASE("Only the selected group shows until you search, then all five show")
{
    const HudGroup groups[] = { HudGroup::Flying, HudGroup::Maps, HudGroup::Hangar, HudGroup::Labels, HudGroup::SeeThrough };
    for (HudGroup selected : groups)
    {
        CAPTURE(selected);
        for (HudGroup group : groups)
        {
            CAPTURE(group);
            CHECK(ShowHudOption(group, selected, false) == (group == selected));
            CHECK(ShowHudOption(group, selected, true));
        }
        CHECK_FALSE(ShowHudOption(HudGroup::None, selected, false));
    }
    CHECK_FALSE(ShowHudOption(HudGroup::None, HudGroup::None, false));
}

TEST_SUITE_END();
