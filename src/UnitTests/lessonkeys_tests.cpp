// This file is compiled as the Igc project compiles Igc, as the commands are in igc.h.
#include "shipIGC.h"
#include "doctest/doctest.h"
#include <lessonkeylist.h>

// The texts of the lessons with the player's own keys, and that no step of a lesson waits for something that nobody can press

namespace
{
    const std::vector<LessonKey> c_keys = { { "boost", { 50 }, 32 }, { "enemy", { 80, 81 }, 'F' }, { "friendly", { 77 }, 'T' } };

    // the usual keys, and those of a player who moved the booster and has a key only for the nearest enemy
    std::string Usual(int command) { return command == 50 ? "Space" : command == 80 ? "F" : command == 81 ? "Shift+F" : command == 77 ? "T" : ""; }
    std::string Own(int command) { return command == 50 ? "Z" : command == 81 ? "V" : ""; }

    // defaultinputmap.mdl, and the file of a player with keys of their own: the booster is on Z, and Space brings the pointer
    const std::string c_strUsualFile =
        "keyCommandMap = [ (109, 8, 11), (186, 8, 11), (107, 8, 12), (222, 8, 12), (81, 8, 21), (69, 8, 22), (27, 8, 25), (219, 0, 40), "
        "(45, 8, 40), (221, 0, 42), (46, 8, 42), (80, 8, 43), (65, 8, 44), (68, 0, 45), (87, 8, 46), (88, 8, 47), (9, 8, 48), (83, 8, 49), "
        "(32, 8, 50), (191, 8, 51), (192, 8, 52), (74, 4, 53), (13, 8, 54), (53, 0, 56), (54, 0, 90), (76, 8, 57), (187, 8, 58), (189, 8, 59), "
        "(8, 8, 60), (220, 8, 63), (219, 4, 65), (221, 4, 66), (113, 8, 67), (114, 0, 68), (118, 8, 69), (115, 8, 70), (116, 8, 71), "
        "(117, 0, 72), (84, 0, 77), (84, 1, 78), (84, 2, 79), (70, 0, 80), (70, 1, 81), (70, 2, 82), (85, 0, 83), (85, 1, 84), (85, 2, 85), "
        "(66, 0, 86), (66, 1, 87), (66, 2, 88), (68, 3, 92), (190, 2, 93), (71, 8, 94), (67, 8, 95), (82, 2, 96), (33, 8, 105), (34, 8, 106), "
        "(90, 8, 128), (114, 1, 129), (49, 2, 130), (50, 2, 131), (51, 2, 132), (52, 2, 133), (53, 2, 138), (54, 2, 139), (55, 2, 140), "
        "(56, 2, 141), (57, 2, 142), (48, 2, 143), (188, 0, 144), (49, 0, 145), (50, 0, 146), (51, 0, 147), (52, 0, 148), (188, 2, 154), "
        "(82, 0, 155), (19, 2, 157), (79, 0, 158), (73, 0, 161), (75, 0, 163), (72, 0, 166), (74, 0, 167), (79, 1, 171), (73, 1, 174), "
        "(75, 1, 176), (72, 1, 179), (74, 1, 180), (79, 2, 184), (73, 2, 187), (75, 2, 189), (72, 2, 192), (74, 2, 193), (108, 8, 200), "
        "(122, 2, 201), (121, 2, 202), (123, 2, 203), (112, 8, 204), (190, 0, 205), (117, 1, 206), (35, 8, 207), (119, 8, 210), (86, 8, 211), "
        "(89, 8, 216), (78, 8, 217), (44, 8, 218) ];\n"
        "mouseButtonCommandMap = [ (0, 55), (3, 56), (9, 58), (8, 59), (1, 222), (4, 90), (2, 98) ];\n"
        "buttonCommandMap = [ (0, 0, 55), (0, 1, 56) ];\n";
    const std::string c_strOwnFile =
        "keyCommandMap = [ (83, 1, 11), (87, 1, 12), (81, 8, 21), (69, 8, 22), (27, 8, 25), (120, 8, 30), (103, 8, 31), (101, 8, 33), "
        "(119, 8, 34), (100, 8, 37), (102, 8, 38), (45, 8, 40), (219, 0, 40), (46, 8, 42), (221, 0, 42), (80, 8, 43), (65, 0, 44), "
        "(68, 0, 45), (87, 0, 46), (88, 8, 47), (9, 8, 48), (83, 0, 49), (90, 8, 50), (191, 8, 51), (192, 8, 52), (74, 4, 53), (13, 8, 54), "
        "(65, 2, 57), (187, 8, 58), (189, 8, 59), (8, 8, 60), (220, 8, 63), (219, 4, 65), (221, 4, 66), (113, 8, 67), (114, 0, 68), "
        "(118, 8, 69), (115, 8, 70), (116, 8, 71), (117, 0, 72), (84, 1, 78), (84, 2, 79), (86, 8, 81), (70, 2, 82), (85, 0, 83), (85, 2, 85), "
        "(66, 0, 86), (66, 1, 87), (66, 2, 88), (67, 8, 90), (68, 3, 92), (77, 2, 93), (71, 8, 94), (89, 0, 95), (82, 0, 96), (190, 8, 98), "
        "(33, 8, 105), (34, 8, 106), (104, 8, 107), (105, 8, 108), (84, 0, 128), (114, 1, 129), (49, 2, 130), (50, 2, 131), (51, 2, 132), "
        "(52, 2, 133), (53, 2, 138), (54, 2, 139), (55, 2, 140), (56, 2, 141), (57, 2, 142), (48, 2, 143), (188, 0, 144), (49, 0, 145), "
        "(50, 0, 146), (51, 0, 147), (52, 0, 148), (188, 2, 154), (82, 2, 155), (19, 2, 157), (75, 0, 163), (72, 0, 166), (74, 0, 167), "
        "(79, 1, 171), (73, 1, 174), (75, 1, 176), (72, 1, 179), (74, 1, 180), (79, 2, 184), (73, 2, 187), (75, 2, 189), (72, 2, 192), "
        "(74, 2, 193), (108, 8, 200), (122, 2, 201), (121, 2, 202), (123, 2, 203), (112, 8, 204), (73, 0, 205), (117, 1, 206), (35, 8, 207), "
        "(32, 8, 211), (89, 1, 212), (85, 1, 213), (79, 0, 216), (78, 8, 217), (44, 8, 218), (76, 8, 222) ];\n"
        "mouseButtonCommandMap = [ (0, 55), (1, 56), (9, 58), (8, 59), (2, 90), (4, 128) ];\n"
        "buttonCommandMap = [ ];\n";

    ControlMap Read(const std::string& strText)
    {
        ControlMap map;
        CHECK(ReadControlFile(strText, TK_Max, map));
        return map;
    }

    // Everything that the steps of the seven lessons wait for until the player does it. A name is one of GetLessonKeyList. "Space": the Space bar
    // goes on, whatever command the player has on it. "Click": the mouse in the base or on the slides. "Fly": only flying and what is named before.
    struct Step { int lesson; const char* szWaitsFor; };
    const Step c_steps[] = {
        { 1, "Click" },
        { 2, "Space" }, { 2, "full throttle" }, { 2, "slower" }, { 2, "Space" }, { 2, "boost" }, { 2, "Fly" },
        { 3, "center" }, { 3, "Space" }, { 3, "Space" }, { 3, "fire" }, { 3, "enemy" }, { 3, "fire" }, { 3, "missile" }, { 3, "Space" }, { 3, "Space" },
        { 3, "base" }, { 3, "Fly" },
        { 4, "chat" }, { 4, "Space" }, { 4, "quick chat" }, { 4, "Space" }, { 4, "accept" }, { 4, "accept" }, { 4, "Fly" }, { 4, "cloak" }, { 4, "enemy" },
        { 4, "accept" }, { 4, "accept" }, { 4, "fire" }, { 4, "accept" }, { 4, "Fly" },
        { 5, "Space" }, { 5, "Click" },
        { 6, "fire" }, { 6, "Fly" },
        { 8, "swap" }, { 8, "fire" }, { 8, "Fly" },
    };

    // These wait for the press itself. The others look at the ship, at its target or at its order.
    bool WaitsForPress(const std::string& strWaitsFor) { return strWaitsFor == "cloak" || strWaitsFor == "enemy"; }

    // Whether a lesson that waits for one of these commands hears of a button with it, by the same way that the game sends it
    bool HearsButton(const std::vector<int>& commands, int command)
    {
        bool bHeard = false;
        SendButtonPress(command, [&](int each) { bHeard = std::count(commands.begin(), commands.end(), each) > 0; return true; }, [](int) {});
        return bHeard;
    }

    // The step can be done: by a key or a button that starts one of its commands and nothing else. A button only counts if the step gets to know of it
    bool HasWay(const ControlMap& map, const std::string& strWaitsFor)
    {
        if (strWaitsFor == "Space" || strWaitsFor == "Click" || strWaitsFor == "Fly")
            return true;
        for (const LessonKey& key : GetLessonKeyList())
            if (key.strName == strWaitsFor)
                for (int command : key.commands)
                    for (const ControlKey& each : map.KeysOf(command))
                        if (each.device < 0 && map.CommandOf(each) == command
                            && (each.device == c_deviceKeyboard || !WaitsForPress(strWaitsFor) || HearsButton(key.commands, command)))
                            return true;
        return false;
    }

    void CheckSteps(const ControlMap& player)
    {
        const ControlMap map = GetLessonControls(player, GetLessonKeyList(), 0);
        for (const Step& step : c_steps) {
            INFO("lesson " << step.lesson << " waits for " << std::string(step.szWaitsFor));
            CHECK(HasWay(map, step.szWaitsFor));
        }
    }
}

TEST_CASE("Every step of the seven lessons has a key or a click that goes on")
{
    CheckSteps(Read(c_strUsualFile));
    CheckSteps(Read(c_strOwnFile));
}

TEST_CASE("Both sets of keys have all that the lessons need, so a lesson changes none of them")
{
    for (const std::string& strFile : { c_strUsualFile, c_strOwnFile }) {
        const ControlMap map = Read(strFile), lesson = GetLessonControls(map, GetLessonKeyList(), 1);
        for (const auto& entry : lesson.commands)
            CHECK(map.HasSameKeys(entry.first, lesson));
        CHECK(lesson.commands.size() == map.commands.size());
    }
}

TEST_CASE("A command without a key gets a free one for the lesson")
{
    const std::vector<LessonKey> keys = GetLessonKeyList();
    // nobody can fly like this, but every step still has a key
    ControlMap none;
    CheckSteps(none);
    CHECK(GetLessonControls(none, keys, 0).KeysOf(TK_ToggleCloak) == std::vector<ControlKey>{ MakeKey('G') });

    // the usual key does something else for this player, and keeps doing it
    ControlMap own = Read(c_strOwnFile);
    own.commands.erase(TK_ToggleCloak);
    own.commands.erase(TK_FireMissile);
    own.Put(TK_VoteYes, 1, MakeKey('G'));
    own.Put(TK_VoteNo, 1, MakeKey('5'));
    const ControlMap lesson = GetLessonControls(own, keys, 0);
    CHECK(lesson.CommandOf(MakeKey('G')) == TK_VoteYes);
    CHECK(lesson.KeysOf(TK_FireMissile) == std::vector<ControlKey>{ MakeKey('F') });    // the first letter that is free
    CHECK(lesson.KeysOf(TK_ToggleCloak) == std::vector<ControlKey>{ MakeKey('M') });
    CheckSteps(own);
    for (const auto& entry : own.commands)
        for (const ControlKey& key : entry.second)
            CHECK(lesson.CommandOf(key) == entry.first);
}

TEST_CASE("A step that waits for a press also goes on with a button of the mouse")
{
    ControlMap map = Read(c_strOwnFile);
    map.commands.erase(TK_ToggleCloak);
    map.commands.erase(TK_TargetEnemyNearest);
    map.Take(TK_ToggleCloak, 0, MakeMouseButton(3));
    map.Take(TK_TargetEnemy, 0, MakeMouseButton(4));
    // the player has something for both, so the lesson gives no key
    const ControlMap lesson = GetLessonControls(map, GetLessonKeyList(), 0);
    CHECK(lesson.KeysOf(TK_ToggleCloak) == std::vector<ControlKey>{ MakeMouseButton(3) });
    CHECK(lesson.KeysOf(TK_TargetEnemy) == std::vector<ControlKey>{ MakeMouseButton(4) });
    CheckSteps(map);
}

TEST_CASE("The ship does what a button says, unless the lesson keeps it back")
{
    for (const bool bLets : { true, false }) {
        int cShip = 0;
        SendButtonPress(TK_ToggleCloak, [=](int) { return bLets; }, [&](int command) { cShip += command == TK_ToggleCloak ? 1 : 100; });
        CHECK(cShip == (bLets ? 1 : 0));
    }
}

TEST_CASE("A button of a joystick only counts when the joystick is there")
{
    ControlMap map;
    map.Put(TK_FireMissile, 0, { 0, 1, 0 });
    CHECK(GetLessonControls(map, GetLessonKeyList(), 0).KeysOf(TK_FireMissile) == std::vector<ControlKey>{ MakeKey('5') });
    CHECK(GetLessonControls(map, GetLessonKeyList(), 1).KeysOf(TK_FireMissile) == std::vector<ControlKey>{ { 0, 1, 0 } });
}

TEST_CASE("A lesson names the key that the player has for a command")
{
    CHECK(FillLessonText("Press and hold {boost} to fire the booster.", c_keys, Usual) == "Press and hold Space to fire the booster.");
    CHECK(FillLessonText("Press and hold {boost} to fire the booster.", c_keys, Own) == "Press and hold Z to fire the booster.");
    CHECK(FillLessonText("{BOOST} TO BOOST", c_keys, Own) == "Z TO BOOST");
    CHECK(FillLessonText("{Boost} to boost", c_keys, Own) == "Z to boost");
}

TEST_CASE("The first command that has a key counts")
{
    CHECK(FillLessonText("Target an enemy with {enemy}.", c_keys, Usual) == "Target an enemy with F.");
    CHECK(FillLessonText("Target an enemy with {enemy}.", c_keys, Own) == "Target an enemy with V.");
}

TEST_CASE("Without a key, a lesson says where to set one, and leaves out what it doesn't need")
{
    const std::string strText = "Target an enemy with {enemy}.|Target a friendly with {friendly}.";
    CHECK(FillLessonText(strText, c_keys, Usual) == "Target an enemy with F. Target a friendly with T.");
    CHECK(FillLessonText(strText, c_keys, Own) == "Target an enemy with V.");
    CHECK(FillLessonText("Press {friendly} now.", c_keys, Own) == std::string("Press ") + c_szNoLessonKey + " now.");
}

TEST_CASE("A text without a key stays as it is")
{
    CHECK(FillLessonText("Press the SPACEBAR when you are ready to proceed.", c_keys, Own) == "Press the SPACEBAR when you are ready to proceed.");
    CHECK(FillLessonText("", c_keys, Own) == "");
    CHECK(FillLessonText("An open { stays", c_keys, Own) == "An open { stays");
}
