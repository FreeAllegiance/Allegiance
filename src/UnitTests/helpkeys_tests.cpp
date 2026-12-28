// What the help screen says about the player's keys (src/Inc/helpkeys.h)
#include "doctest/doctest.h"
#include "helpkeys.h"

namespace
{

const std::vector<HelpCommand> c_commands = {
    { 1, "Thrust forward", c_helpFlying }, { 2, "Reload", c_helpGear }, { 3, "Ripcord", c_helpGear }, { 4, "Set speed to zero", c_helpFlying },
    { 5, "Fire guns", c_helpGear },
};

std::string Name(const ControlKey& key)
{
    return std::string(key.modifiers & c_controlCtrl ? "Ctrl+" : "") + (key.modifiers & c_controlShift ? "Shift+" : "") + (char)key.code;
}

std::string Keys(const ControlMap& map, const std::vector<int>& commands) { return GetHelpLineKeys(map, { 0, commands, "" }, Name); }

}

TEST_SUITE_BEGIN("Help screen");

TEST_CASE("The text on a key fits in two lines")
{
    CHECK(FitOnKey("Reload") == "Reload");
    CHECK(FitOnKey("Thrust forward") == "Thrust forward");
    CHECK(FitOnKey("Set speed to zero") == "Set speed to zero");
    CHECK(FitOnKey("Target Previous Friendly Bomber") == "Target Previous");
    CHECK(FitOnKey("Target Constructor") == "Target Construc.");
    CHECK(FitOnKey("") == "");
}

TEST_CASE("A key shows its own command first, and what it needs to be held with otherwise")
{
    ControlMap map;
    map.Put(2, -1, MakeKey('R'));
    map.Put(3, -1, MakeKey('R', c_controlCtrl));
    map.Put(3, -1, MakeKey('7', c_controlCtrl));
    map.Put(99, -1, MakeKey('X')); // a command that the help doesn't know
    map.Put(5, -1, MakeMouseButton(0));
    CHECK(GetHelpKey(map, c_commands, 'R').strText == "Reload");
    CHECK(GetHelpKey(map, c_commands, '7').strText == "With Ctrl");
    CHECK(GetHelpKey(map, c_commands, '7').group == c_helpGear);
    CHECK(GetHelpKey(map, c_commands, 'X').strText.empty());
    CHECK(GetHelpKey(map, c_commands, 'Q').group == c_helpNone);
    CHECK(GetHelpMouseButton(map, c_commands, 0).strText == "Fire guns");
    CHECK(GetHelpMouseButton(map, c_commands, 1).strText.empty());
}

TEST_CASE("The keys of a line in the lists")
{
    ControlMap map;
    map.Put(1, -1, MakeMouseButton(3));
    map.Put(1, -1, MakeKey('W'));
    map.Put(1, -1, MakeKey('T'));
    map.Put(1, -1, MakeKey('Z'));
    map.Put(2, -1, MakeKey('S'));
    map.Put(5, -1, MakeMouseButton(0));
    CHECK(Keys(map, { 1 }) == "W or T"); // not the mouse, and not all of them
    CHECK(Keys(map, { 1, 2 }) == "W, S");
    CHECK(Keys(map, { 1, 9, 2 }) == "W, none, S");
    CHECK(Keys(map, { 5 }) == "");
    CHECK(Keys(map, { 8, 9 }) == "");
}

TEST_CASE("Many commands with the same key held down")
{
    ControlMap map;
    for (int i = 0; i < 5; i++)
        map.Put(10 + i, -1, MakeKey('A' + i, c_controlShift));
    CHECK(Keys(map, { 10, 11, 20, 12, 13, 14 }) == "Shift+A B C D E"); // the one without a key is left out
    map.Put(12, 0, MakeKey('Q', c_controlCtrl));
    CHECK(Keys(map, { 10, 11, 20, 12, 13, 14 }) == "Shift+A, Shift+B, Ctrl+Q, Shift+D, Shift+E");
}

TEST_CASE("The keys that the picture doesn't have")
{
    ControlMap map;
    map.Put(2, -1, MakeKey('R'));
    map.Put(4, -1, MakeKey('9'));
    map.Put(1, -1, MakeKey('8', c_controlCtrl));
    map.Put(5, -1, MakeMouseButton(5));
    CHECK(GetHelpOtherKeys(map, c_commands, { 'R' }, Name) == "Ctrl+8: Thrust forward, 9: Set speed to zero");
    CHECK(GetHelpOtherKeys(map, c_commands, { 'R', '8', '9' }, Name) == "");
}

TEST_SUITE_END();
