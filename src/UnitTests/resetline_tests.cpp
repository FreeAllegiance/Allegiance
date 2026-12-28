#include "doctest/doctest.h"
#include "resetline.h"

TEST_SUITE_BEGIN("Reset lines");

static ResetStart CheckStart(const std::string& name, double value, const std::string& label)
{
    CAPTURE(name);
    const ResetStart start = GetLineStart(name);
    CHECK(start.value == value);
    CHECK(start.label == label);
    return start;
}

TEST_CASE("Sound arrows use the gain and labels show rounded percentages")
{
    const ResetStart effects = CheckStart("Sound effects", -31, "23%");
    CheckStart("Voices", -20, "44%");
    CHECK_FALSE(HasResetArrow(effects, -31));
    CHECK(HasResetArrow(effects, -30.9));
}

TEST_CASE("Sound choices have starting values and Test sound has no arrow")
{
    CheckStart("Sound quality", 1, "Default");
    CheckStart("Use the sound card's own mixing", 0, "Off");
    CheckStart("Sound system", 1, "New");
    const ResetStart test = GetLineStart("Test sound");
    CHECK(test.label.empty());
    CHECK_FALSE(HasResetArrow(test, 1));
}

TEST_CASE("Control sliders show an arrow only for differences greater than 0.00001")
{
    const ResetStart speed = CheckStart("Mouse speed", 0.6, "26%");
    CheckStart("Force feedback strength", 10000, "100%");
    CheckStart("Dead zone of a joystick", 10, "10%");
    CHECK_FALSE(HasResetArrow(speed, 0.6000001));
    CHECK(HasResetArrow(speed, 0.599989));
    const ResetStart off{ 0, "Off" };
    CHECK_FALSE(HasResetArrow(off, 0.00001));
    CHECK_FALSE(HasResetArrow(off, -0.00001));
    CHECK(HasResetArrow(off, 0.000011));
}

TEST_CASE("Starting choices and switches in Controls")
{
    CheckStart("Mouse acceleration", 0, "Off");
    CheckStart("Mouse and keys on the map", 1, "Keys fly");
    CheckStart("Throttle delay", 2, "Med");
    CheckStart("Fly with the mouse", 1, "On");
    CheckStart("Show where the stick is", 1, "On");
    CheckStart("Force feedback", 1, "On");
    CheckStart("Upside down", 0, "Off");
    CheckStart("Even stick response", 0, "Off");
    CheckStart("Stick returns to the middle", 0, "Off");
}

TEST_CASE("Starting switches in Game and chat")
{
    CheckStart("Give found cash to the commander", 1, "On");
    CheckStart("Cash setting in the hangar", 1, "On");
    CheckStart("Hide swearing", 1, "On");
    CheckStart("Hide unknown voice commands", 1, "On");
    CheckStart("Start in the chase view", 0, "Off");
    CheckStart("Hide chat sent to everyone", 0, "Off");
    CheckStart("Mute voice commands", 0, "Off");
}

TEST_CASE("Chat choices have labels and Keys and buttons and unknown names have none")
{
    CheckStart("Chat text size", 2, "Large");
    CheckStart("Lines of chat", 3, "3");
    CheckStart("Chat from the waiting room", 3, "Show");
    CHECK(GetLineStart("Keys and buttons").label.empty());
    CHECK(GetLineStart("Unknown option").label.empty());
}

TEST_CASE("Reset this page keeps changed rows in order and stops when the flags run out")
{
    const std::vector<std::string> sections = { "Sound", "Controls", "Sound", "Sound" };
    const std::vector<bool> changed = { true, true, false, true };
    const std::vector<int> sound = { 0, 3 };
    CHECK(ResetPageRows(sections, changed, "Sound", false) == sound);
    CHECK(ResetPageRows(sections, { true, true }, "Sound", false) == std::vector<int>{ 0 });
}

TEST_CASE("Search, an empty page or disabled resets leave no rows to reset")
{
    const std::vector<std::string> sections = { "Sound", "" };
    const std::vector<bool> changed = { true, true };
    CHECK(ResetPageRows(sections, changed, "Sound", true).empty());
    CHECK(ResetPageRows(sections, changed, "", false).empty());
    CHECK(ResetPageRows(sections, changed, "Sound", false, false).empty());
    const ResetStart effects{ -31, "23%" };
    CHECK_FALSE(HasResetArrow(effects, -5, false));
}

TEST_SUITE_END();
