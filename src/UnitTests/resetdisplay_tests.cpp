#include "doctest/doctest.h"
#include "resetdisplay.h"

TEST_SUITE_BEGIN("Reset Graphics and HUD style");

static void CheckStart(const std::string& name, double value, const char* label, bool places = false, bool wine = false)
{
    CAPTURE(name);
    CAPTURE(wine);
    DisplayStart start = GetDisplayStart(name, wine, true);
    CHECK(start.value == value);
    CHECK(start.label == label);
    CHECK(start.places == places);
}

TEST_CASE("Screen and brightness")
{
    CheckStart("Screen", 0, "Window");
    CheckStart("Smooth edges", 0, "No AA");
    CheckStart("Wait for the screen (VSync)", 0, "Off");
    CheckStart("Texture size", 3, "2048");
    CheckStart("Brighter", 1.13, "1.13");
    CheckStart("Darker", 1.13, "1.13");
}

TEST_CASE("Both resolution arrows need 1366x768")
{
    for (const char* name : { "Higher resolution", "Lower resolution" })
    {
        CAPTURE(name);
        CheckStart(name, 13660768, "1366x768");
        CHECK(GetDisplayStart(name, false, false).label.empty());
    }
}

TEST_CASE("Background starts off on Wine and on elsewhere")
{
    CheckStart("Background", 1, "On");
    CheckStart("Background", 0, "Off", false, true);
}

TEST_CASE("Graphics effects")
{
    CheckStart("Posters", 1, "On");
    CheckStart("Stars", 1, "On");
    CheckStart("Engine trails", 1, "On");
    CheckStart("Blinking lights", 1, "On");
    CheckStart("Lens flare", 1, "On");
    CheckStart("Light from two sides", 1, "On");
    CheckStart("Debris", 1, "Medium");
    CheckStart("Smoke and particles", 3, "Medium Quality");
}

static const char* const looks[] = {
    "HUD style", "Round bars and reticle", "HUD map", "HUD weapons and cargo",
    "HUD target", "HUD messages", "HUD chat"
};

TEST_CASE("All seven looks start Modern")
{
    for (const char* name : looks)
        CheckStart(name, 6, "Modern");
}

TEST_CASE("HUD switches start on")
{
    CheckStart("Round bars", 1, "On");
    CheckStart("Target in cockpit", 1, "On");
    CheckStart("Other sectors in F3", 1, "On");
    CheckStart("Radar in 3D in F3", 1, "On");
}

TEST_CASE("Colors, flight views and escape menu")
{
    CheckStart("Colors", 0, "Cyan");
    CheckStart("Marker colors", 0, "Team");
    CheckStart("Chat and map in flight", 0, "Classic");
    CheckStart("Your ship while you look", 0, "Small live window");
    CheckStart("Escape menu", 0, "New");
}

TEST_CASE("Home screen, hangar, loadout and team screen")
{
    CheckStart("Home screen", 1, "Classic");
    CheckStart("Hangar", 1, "Classic");
    CheckStart("View in the new hangar", 0, "Live sector");
    CheckStart("Map in the new hangar", 0, "Classic");
    CheckStart("Pictures in the new loadout", 0, "Classic");
    CheckStart("Ship list in the new loadout", 0, "Classic");
    CheckStart("Buy button in the new loadout", 0, "Classic");
    CheckStart("Balance buttons of the team screen", 0, "Classic");
}

TEST_CASE("Only a single arrow resets the two HUD sizes")
{
    CheckStart("Size of the round bars", 100, "100%", true);
    CheckStart("Size of the aiming mark", 100, "100%", true);
    CHECK(IncludeDisplayLine("HUD style", "HUD style", true, true));
    CHECK(IncludeDisplayLine("HUD style", "Graphics", true, true));
    CHECK_FALSE(IncludeDisplayLine("HUD style", "HUD style", true, false));
}

TEST_CASE("Places, screen details and Adjust buttons have no reset")
{
    CHECK(GetDisplayStart("Places of the HUD", false, true).label.empty());
    CHECK(GetDisplayStart("Your screen", false, true).label.empty());
    CHECK(GetDisplayStart("Adjust HUD map", false, true).label.empty());
    CHECK(GetDisplayStart("Adjust HUD chat", false, true).label.empty());
}

TEST_CASE("Transparency starts at zero and is not a place")
{
    CheckStart("Transparency", 0, "0%");
}

TEST_CASE("One changed ground is enough")
{
    CHECK_FALSE(AnyGroundChanged({}));
    std::vector<int> percent(11, 0);
    CHECK_FALSE(AnyGroundChanged(percent));
    for (int i = 0; i < 11; ++i)
    {
        CAPTURE(i);
        percent[i] = 1;
        CHECK(AnyGroundChanged(percent));
        percent[i] = 0;
    }
}

TEST_CASE("Page reset follows the final section and a single arrow works across pages")
{
    CHECK(IncludeDisplayLine("HUD style", "HUD style", false, false));
    CHECK_FALSE(IncludeDisplayLine("HUD style", "Graphics", false, false));
    CHECK(IncludeDisplayLine("HUD style", "Graphics", false, true));
    CHECK(IncludeDisplayLine("Graphics", "Graphics", false, false));
    CHECK_FALSE(IncludeDisplayLine("Graphics", "HUD style", false, false));
    CHECK_FALSE(IncludeDisplayLine("", "Graphics", false, true));
    CHECK_FALSE(IncludeDisplayLine("", "Graphics", false, false));
    CHECK_FALSE(IncludeDisplayLine("", "", false, false));
}

TEST_CASE("With reset off the seven looks and Screen have no reset")
{
    for (const char* name : looks)
    {
        CAPTURE(name);
        CHECK(GetDisplayStart(name, false, true, false).label.empty());
    }
    CHECK(GetDisplayStart("Screen", false, true, false).label.empty());
}

TEST_SUITE_END();
