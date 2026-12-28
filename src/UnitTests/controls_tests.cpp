// The keys of the controls screen (src/Inc/controlmap.h): the key file, giving a key to another command, and bringing over the
// keys of an older Allegiance. And the settings of the Escape menu (src/Inc/gameoption.h).
#include "doctest/doctest.h"
#include "gameoption.h"

namespace
{

const int c_cCommands = 223;

// Command numbers as in trekinput.cpp, for the tests only
const int c_fire = 55, c_missile = 56, c_forward = 46, c_look = 222, c_view = 98, c_center = 70;

// As an older Allegiance writes it, with its spaces
const std::string c_strFile =
    "use \"commands\";\nuse \"keycode\";\n"
    "keyCommandMap =\n    [\n        (87, 1, 12),\n        (87, 0, 46),\n        (32, 8, 55),\n        (219, 0, 40),\n        (45, 8, 40)\n    ];\n"
    "mouseButtonCommandMap =\n    [\n        (0, 55),\n        (1, 56),\n        (2, 70)\n    ];\n"
    "buttonCommandMap =\n    [\n        (0, 3, 55),\n        (-1, 0, 56)\n    ];\n"
    "numericValuesNew =\n    [\n        (0, 0),\n        (0, 1),\n        (-1, 0),\n        (0, 2),\n        (-1, 0),\n        (-1, 0)\n    ];\n";

// The two commands that came with the views of your ship, and the keys that trekinput.cpp has for them: ; is 186, ' is 222, Home is 36, F9 is 120
const int c_handOver = 223, c_nextView = 224, c_cCommandsNow = 225;
const std::vector<NewerKey> c_newer = { { c_handOver, { 'M', 36, 222, 186 } }, { c_nextView, { 120, 36, 222, 186 } } };

// The keyboard of a player with keys of their own, from before those two. F9 is taken, and M only with Ctrl
const std::string c_strOwnKeys = "keyCommandMap = [ "
    "(83, 1, 11), (87, 1, 12), (81, 8, 21), (69, 8, 22), (27, 8, 25), (120, 8, 30), (103, 8, 31), (101, 8, 33), (119, 8, 34), "
    "(100, 8, 37), (102, 8, 38), (45, 8, 40), (219, 0, 40), (46, 8, 42), (221, 0, 42), (80, 8, 43), (65, 0, 44), (68, 0, 45), "
    "(87, 0, 46), (88, 8, 47), (9, 8, 48), (83, 0, 49), (90, 8, 50), (191, 8, 51), (192, 8, 52), (74, 4, 53), (13, 8, 54), "
    "(65, 2, 57), (187, 8, 58), (189, 8, 59), (8, 8, 60), (220, 8, 63), (219, 4, 65), (221, 4, 66), (113, 8, 67), "
    "(114, 0, 68), (118, 8, 69), (115, 8, 70), (116, 8, 71), (117, 0, 72), (84, 1, 78), (84, 2, 79), (86, 8, 81), (70, 2, 82), "
    "(85, 0, 83), (85, 2, 85), (66, 0, 86), (66, 1, 87), (66, 2, 88), (67, 8, 90), (68, 3, 92), (77, 2, 93), (71, 8, 94), "
    "(89, 0, 95), (82, 0, 96), (190, 8, 98), (33, 8, 105), (34, 8, 106), (104, 8, 107), (105, 8, 108), (84, 0, 128), "
    "(114, 1, 129), (49, 2, 130), (50, 2, 131), (51, 2, 132), (52, 2, 133), (53, 2, 138), (54, 2, 139), (55, 2, 140), "
    "(56, 2, 141), (57, 2, 142), (48, 2, 143), (188, 0, 144), (49, 0, 145), (50, 0, 146), (51, 0, 147), (52, 0, 148), "
    "(188, 2, 154), (82, 2, 155), (19, 2, 157), (75, 0, 163), (72, 0, 166), (74, 0, 167), (79, 1, 171), (73, 1, 174), "
    "(75, 1, 176), (72, 1, 179), (74, 1, 180), (79, 2, 184), (73, 2, 187), (75, 2, 189), (72, 2, 192), (74, 2, 193), "
    "(108, 8, 200), (122, 2, 201), (121, 2, 202), (123, 2, 203), (112, 8, 204), (73, 0, 205), (117, 1, 206), (35, 8, 207), "
    "(32, 8, 211), (89, 1, 212), (85, 1, 213), (79, 0, 216), (78, 8, 217), (44, 8, 218), (76, 8, 222)"
    " ];\n";

ControlMap ReadControlFileUpTo(const std::string& strText, int cCommands)
{
    ControlMap map;
    CHECK(ReadControlFile(strText, cCommands, map));
    return map;
}

ControlMap ReadNow(const std::string& strText)
{
    return ReadControlFileUpTo(strText, c_cCommandsNow);
}

ControlMap Read(const std::string& strText)
{
    ControlMap map;
    CHECK(ReadControlFile(strText, c_cCommands, map));
    return map;
}

}

TEST_SUITE_BEGIN("Controls screen");

TEST_CASE("The key file of an older Allegiance is read")
{
    const ControlMap map = Read(c_strFile);
    CHECK(map.CommandOf(MakeKey('W')) == c_forward);
    CHECK(map.CommandOf(MakeKey('W', c_controlShift)) == 12);
    CHECK(map.CommandOf(MakeKey('W', c_controlCtrl)) == -1);
    CHECK(map.KeysOf(c_fire).size() == 3); // Space, the left mouse button and a joystick button
    CHECK(map.CommandOf(MakeMouseButton(1)) == c_missile);
    CHECK(map.CommandOf({ 0, 3, 0 }) == c_fire);
    CHECK(map.KeysOf(40).size() == 2);
    CHECK(map.KeysOf(41).empty());
    CHECK(map.axes[0].joystick == 0);
    CHECK(map.axes[2].joystick == -1);
    CHECK(map.axes[3].value == 2);
}

TEST_CASE("What is written reads back the same")
{
    const ControlMap map = Read(c_strFile);
    const std::string strWritten = WriteControlFile(map);
    CHECK(Read(strWritten) == map);
    CHECK(WriteControlFile(Read(strWritten)) == strWritten);

    // Space works with anything held down. W has a command with Shift, so W alone is only W alone
    CHECK(strWritten.find("(32, 8, 55)") != std::string::npos);
    CHECK(strWritten.find("(87, 0, 46)") != std::string::npos);
    CHECK(strWritten.find("(87, 1, 12)") != std::string::npos);
}

TEST_CASE("A file from before 2006 has two of its axes the other way around")
{
    const std::string strOld = "keyCommandMap = [ (32, 8, 55) ];\nnumericValues = [ (0, 0), (0, 1), (0, 2), (0, 3) ];\n";
    const ControlMap map = Read(strOld);
    CHECK(map.axes[1].value == 1);
    CHECK(map.axes[2].value == 3);
    CHECK(map.axes[3].value == 2);
}

TEST_CASE("A command that is newer than the player's file gets its usual key, if that is free")
{
    ControlMap map = Read(c_strFile);
    AddNewerKeys(map, c_newer);
    CHECK(map.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey('M') });
    CHECK(map.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeKey(120) });
    const ControlMap once = map;
    AddNewerKeys(map, c_newer);
    CHECK(map == once);
}

TEST_CASE("A newer command gets the next free key of its list, and none that is taken")
{
    ControlMap map = ReadNow(c_strOwnKeys);
    const ControlMap before = map;
    REQUIRE(map.CommandOf(MakeKey(120)) == 30);
    REQUIRE(map.CommandOf(MakeKey('M', c_controlCtrl)) == 93);
    for (int vk : { 186, 222, 36 })
        REQUIRE(map.CommandOf(MakeKey(vk)) == -1);

    AddNewerKeys(map, c_newer);
    CHECK(map.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey('M') });   // alone it's free
    CHECK(map.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeKey(36) });
    for (const auto& entry : before.commands)
        CHECK(map.HasSameKeys(entry.first, before));

    // Ctrl+M does what it did, so the file has to say that M is for M alone. Home works whatever is held down
    CHECK(HasOtherWithModifiers(map, 'M'));
    CHECK_FALSE(HasOtherWithModifiers(map, 36));
    const std::string strWritten = WriteControlFile(map);
    CHECK(strWritten.find("(77, 0, 223)") != std::string::npos);
    CHECK(strWritten.find("(36, 8, 224)") != std::string::npos);
    CHECK(ReadNow(strWritten) == map);
}

TEST_CASE("Two newer commands never get the same key, and with all of them taken there is none")
{
    ControlMap map = ReadNow("keyCommandMap = [ (77, 8, 1), (186, 8, 2), (222, 8, 3), (120, 8, 4) ];\n");
    AddNewerKeys(map, c_newer);
    CHECK(map.CommandOf(MakeKey(36)) == c_handOver);
    CHECK(map.KeysOf(c_nextView).empty());
}

TEST_CASE("A command that has a key or a button already gets no other one")
{
    ControlMap map = ReadNow("keyCommandMap = [ (75, 8, 223) ];\nmouseButtonCommandMap = [ (3, 224) ];\n");
    AddNewerKeys(map, c_newer);
    CHECK(map.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey('K') });
    CHECK(map.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeMouseButton(3) });
}

TEST_CASE("A key that the player took off a newer command stays off")
{
    ControlMap map = ReadNow(c_strOwnKeys);
    AddNewerKeys(map, c_newer);
    map.Remove(c_handOver, MakeKey('M'));

    ControlMap next = ReadNow(WriteControlFile(map));
    CHECK(next.newestKnown == c_nextView);
    AddNewerKeys(next, c_newer);
    CHECK(next == map);
    CHECK(next.KeysOf(c_handOver).empty());

    // one that is newer still gets its key all the same
    std::vector<NewerKey> later = c_newer;
    later.push_back({ 225, { 'M' } });
    AddNewerKeys(next, later);
    CHECK(next.KeysOf(c_handOver).empty());
    CHECK(next.CommandOf(MakeKey('M')) == 225);
}

// The keys of job 11, as c_newerKeys in src/WinTrek/trekinput.cpp has them
TEST_CASE("The three new keys are free ones, in the usual keys and in a player's own")
{
    const int c_lookHere = 227;
    std::vector<NewerKey> newer = c_newer;
    newer.push_back({ c_lookHere, { 186, 222, 36, 'M' } });

    ControlMap usual = ReadNow("keyCommandMap = [ (186, 8, 11), (222, 8, 12) ];\n");    // ; and ' as in defaultinputmap.mdl
    AddNewerKeys(usual, newer);
    CHECK(usual.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeKey(120) });
    CHECK(usual.KeysOf(c_lookHere) == std::vector<ControlKey>{ MakeKey(36) });

    ControlMap own = ReadNow(c_strOwnKeys);
    AddNewerKeys(own, newer);
    CHECK(own.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey('M') });
    CHECK(own.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeKey(36) });
    CHECK(own.KeysOf(c_lookHere) == std::vector<ControlKey>{ MakeKey(186) });
}

// The lists of trekinput.cpp, in its order. 39 and 37 are the arrows to the right and the left, 190 and 188 the period and the comma
static std::vector<NewerKey> GetAllNewer()
{
    std::vector<NewerKey> newer = c_newer;
    newer.push_back({ 227, { 186, 222, 36, 'M' } });
    newer.push_back({ 225, { 39, 190 } });
    newer.push_back({ 226, { 37, 188 } });
    return newer;
}

// Adds them to these keys, and checks that none has the key of another. Returns how many got one
static int CountNewKeys(ControlMap& map)
{
    const ControlMap before = map;
    AddNewerKeys(map, GetAllNewer());
    std::vector<ControlKey> given;
    for (int command = c_handOver; command <= 227; ++command) {
        for (const ControlKey& key : map.KeysOf(command)) {
            CHECK(before.CommandOf(key) == -1);
            CHECK(std::find(given.begin(), given.end(), key) == given.end());
            CHECK(map.CommandOf(key) == command);
            given.push_back(key);
        }
    }
    CHECK(ReadControlFileUpTo(WriteControlFile(map), 228) == map);
    return (int)given.size();
}

TEST_CASE("The five new commands never share a key, with the usual keys and with a player's own")
{
    ControlMap usual = ReadControlFileUpTo("keyCommandMap = [ (186, 8, 11), (222, 8, 12), (190, 2, 93), (190, 0, 205), (188, 0, 144), (188, 2, 154) ];\n", 228);
    CHECK(CountNewKeys(usual) == 5);
    CHECK(usual.KeysOf(227) == std::vector<ControlKey>{ MakeKey(36) });
    CHECK(usual.KeysOf(225) == std::vector<ControlKey>{ MakeKey(39) });
    CHECK(usual.KeysOf(226) == std::vector<ControlKey>{ MakeKey(37) });

    ControlMap own = ReadControlFileUpTo(c_strOwnKeys, 228);
    CHECK(CountNewKeys(own) == 5);
    CHECK(own.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey('M') });
    CHECK(own.KeysOf(c_nextView) == std::vector<ControlKey>{ MakeKey(36) });
    CHECK(own.KeysOf(227) == std::vector<ControlKey>{ MakeKey(186) });
    CHECK(own.KeysOf(225) == std::vector<ControlKey>{ MakeKey(39) });
    CHECK(own.KeysOf(226) == std::vector<ControlKey>{ MakeKey(37) });
}

TEST_CASE("A new command that finds no free key has none")
{
    ControlMap map = ReadControlFileUpTo("keyCommandMap = [ (77, 8, 11), (36, 8, 12), (39, 8, 21), (190, 8, 22) ];\n", 228);
    CHECK(CountNewKeys(map) == 4);
    CHECK(map.KeysOf(225).empty());
    CHECK(map.KeysOf(c_handOver) == std::vector<ControlKey>{ MakeKey(222) });
    CHECK(map.KeysOf(227) == std::vector<ControlKey>{ MakeKey(186) });
}

TEST_CASE("While nothing gives the newer keys, the file says nothing about them")
{
    ControlMap map = ReadNow(c_strOwnKeys);
    CHECK(map.newestKnown == -1);
    const std::string strWritten = WriteControlFile(map);
    CHECK(strWritten.find("knownCommands") == std::string::npos);
    CHECK(strWritten.find(", 223)") == std::string::npos);

    ControlMap next = ReadNow(strWritten);
    AddNewerKeys(next, c_newer);
    CHECK(next.CommandOf(MakeKey('M')) == c_handOver);
}

TEST_CASE("A program with fewer commands doesn't claim that it knew the others")
{
    ControlMap map = ReadNow(c_strFile);
    AddNewerKeys(map, c_newer);
    const ControlMap older = Read(WriteControlFile(map));
    CHECK(older.newestKnown == c_cCommands - 1);
    CHECK(older.CommandOf(MakeKey('M')) == -1);

    ControlMap next = ReadNow(WriteControlFile(older));
    AddNewerKeys(next, c_newer);
    CHECK(next.CommandOf(MakeKey('M')) == c_handOver);
    CHECK(ReadNow("keyCommandMap = [ (32, 8, 55) ];\nknownCommands = [ (0, -7) ];\n").newestKnown == -1);
}

TEST_CASE("Numbers that the game can't use are left out")
{
    const ControlMap map = Read(
        "keyCommandMap = [ (32, 8, 55), (0, 8, 1), (256, 8, 2), (65, 9, 3), (66, -1, 4), (67, 8, 223), (68, 8, -1), (32, 0, 56) ];\n"
        "mouseButtonCommandMap = [ (10, 5), (-1, 6), (0, 223), (3, 56) ];\n"
        "buttonCommandMap = [ (16, 0, 7), (0, 128, 8), (0, -5, 9) ];\n"
        "numericValuesNew = [ (0, 32), (16, 0), (0, -1), (0, 3), (0, 4), (0, 5), (0, 6), (0, 7) ];\n");
    CHECK(map.commands.size() == 2);
    CHECK(map.KeysOf(c_fire).size() == 1);
    CHECK(map.KeysOf(c_missile).size() == 1); // Space already had a command
    for (int i = 0; i < 3; ++i)
        CHECK(map.axes[i].joystick == -1);
    CHECK(map.axes[5].value == 5);
}

TEST_CASE("A file that isn't a key file, or is cut off, is refused or read up to there")
{
    ControlMap map;
    for (const char* szText : { "", "hello", "keyCommandMap", "keyCommandMap =", "keyCommandMap = [", "keyCommandMap = [ (", "keyCommandMap = [ (32", "keyCommandMap = [ (32, 8,",
        "keyCommandMap = [ (32, 8) ];", "keyCommandMap = [ ];", "mouseButtonCommandMap = [ (0, 55) ];", "keyCommandMap = [ (99999999999999999999, 8, 1) ];", "keyCommandMap = [ (a, b, c) ];" }) {
        CAPTURE(szText);
        CHECK_FALSE(ReadControlFile(szText, c_cCommands, map));
        CHECK(map.commands.empty());
    }
    CHECK(Read("keyCommandMap = [ (32, 8, 55), (65, 8, 5").commands.size() == 1);
}

TEST_CASE("Only the list with exactly that name counts")
{
    const ControlMap map = Read("mykeyCommandMap = [ (1, 8, 1) ];\nbuttonCommandMap = [ (0, 1, 2) ];\nkeyCommandMap = [ (32, 8, 55) ];\nmouseButtonCommandMap = [ (0, 56) ];");
    CHECK(map.commands.size() == 3);
    CHECK(map.CommandOf({ 0, 1, 0 }) == 2);
    CHECK(map.CommandOf(MakeMouseButton(0)) == c_missile);
}

TEST_CASE("A key goes to another command")
{
    ControlMap map = Read(c_strFile);
    map.Take(c_missile, 0, MakeKey(' '));
    CHECK(map.CommandOf(MakeKey(' ')) == c_missile);
    CHECK(map.KeysOf(c_missile).size() == 1);
    CHECK(map.KeysOf(c_fire).size() == 2);
    CHECK(map.CommandOf(MakeMouseButton(1)) == -1);

    // one more key, and the same one again
    map.Take(c_missile, -1, MakeKey('M'));
    CHECK(map.KeysOf(c_missile).size() == 2);
    map.Take(c_missile, 0, MakeKey('M'));
    CHECK(map.KeysOf(c_missile).size() == 1);

    // the last key of a command
    map.Take(c_missile, -1, MakeKey('W'));
    CHECK(map.KeysOf(c_forward).empty());
    CHECK(map.commands.count(c_forward) == 0);
}

TEST_CASE("Two commands trade keys")
{
    ControlMap map = Read(c_strFile);
    map.Swap(c_forward, 0, MakeMouseButton(2));
    CHECK(map.CommandOf(MakeMouseButton(2)) == c_forward);
    CHECK(map.CommandOf(MakeKey('W')) == c_center);
    CHECK(map.KeysOf(c_forward).size() == 1);
    CHECK(map.KeysOf(c_center).size() == 1);

    // back again
    map.Swap(c_forward, 0, MakeKey('W'));
    CHECK(map == Read(c_strFile));

    // nothing to give in return
    map.Swap(c_look, 0, MakeMouseButton(2));
    CHECK(map.CommandOf(MakeMouseButton(2)) == c_look);
    CHECK(map.KeysOf(c_center).empty());
}

TEST_CASE("How many commands have a key and how many differ")
{
    const ControlMap map = Read(c_strFile);
    ControlMap other = map;
    const std::vector<int> commands = { c_fire, c_missile, c_forward, c_look };
    CHECK(CountWithKeys(map, commands) == 3);
    CHECK(CountChanged(map, other, commands) == 0);
    other.Take(c_look, -1, MakeMouseButton(1));
    CHECK(CountChanged(map, other, commands) == 2);
    CHECK_FALSE(map == other);
}

TEST_CASE("The order of a command's keys is no difference")
{
    ControlMap a, b;
    a.Put(1, -1, MakeKey('A'));
    a.Put(1, -1, MakeKey('B'));
    b.Put(1, -1, MakeKey('B'));
    b.Put(1, -1, MakeKey('A'));
    CHECK(a == b);
}

TEST_CASE("Commands that the older game didn't have")
{
    ControlMap usual;
    usual.Put(c_look, -1, MakeMouseButton(1));
    usual.Put(c_view, -1, MakeMouseButton(2));
    const std::vector<NewCommand> newCommands = {
        { c_look, { MakeMouseButton(3), MakeKey('W'), MakeKey('L'), MakeKey('F'), MakeKey('G') } },
        { c_view, { MakeMouseButton(3), MakeKey('F') } },
    };

    // both buttons are taken in the old keys
    ControlMap old = Read(c_strFile);
    std::vector<ControlClash> clashes = AddNewCommands(old, usual, newCommands);
    REQUIRE(clashes.size() == 2);
    CHECK(old == Read(c_strFile));
    CHECK(clashes[0].command == c_look);
    CHECK(clashes[0].other == c_missile);
    CHECK(clashes[0].free == std::vector<ControlKey>{ MakeMouseButton(3), MakeKey('L'), MakeKey('F') }); // W has a command
    CHECK(clashes[1].other == c_center);
    CHECK(PickFreeKeys(clashes) == std::vector<int>{ 0, 1 }); // never the same key for both

    // one of them is free
    old.Remove(c_center, MakeMouseButton(2));
    clashes = AddNewCommands(old, usual, newCommands);
    CHECK(clashes.size() == 1);
    CHECK(old.CommandOf(MakeMouseButton(2)) == c_view);

    // and brought over again, nothing changes
    old.Take(c_look, -1, MakeMouseButton(3));
    CHECK(AddNewCommands(old, usual, newCommands).empty());
}

TEST_CASE("No free key left to offer")
{
    ControlClash clash = { c_look, MakeMouseButton(1), c_missile, {} };
    CHECK(PickFreeKeys({ clash }) == std::vector<int>{ -1 });
    clash.free = { MakeKey('L') };
    CHECK(PickFreeKeys({ clash, clash }) == std::vector<int>{ 0, -1 });
}

TEST_CASE("Sound levels of the older game")
{
    const std::string strJson = "{\n  \"SFXGain\": 32,\n  \"VoiceOverGain\" : \"19\",\n  \"Name\": \"x\",\n  \"Below\": -3\n}";
    CHECK(ReadOldSetting(strJson, "SFXGain", 5) == 32);
    CHECK(ReadOldSetting(strJson, "VoiceOverGain", 5) == 19);
    CHECK(ReadOldSetting(strJson, "Gain", 5) == 5);
    CHECK(ReadOldSetting(strJson, "Name", 5) == 5);
    CHECK(ReadOldSetting(strJson, "Below", 5) == 5);
    CHECK(ReadOldSetting("\"SFXGain\"", "SFXGain", 5) == 5);
}

TEST_CASE("The folders of Steam")
{
    const std::vector<std::string> folders = ReadSteamFolders("\"libraryfolders\"\n{\n \"0\"\n {\n  \"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n }\n \"1\"\n {\n  \"path\"\t\"D:\\\\Games\"\n }\n}\n");
    REQUIRE(folders.size() == 2);
    CHECK(folders[0] == "C:\\Program Files (x86)\\Steam");
    CHECK(folders[1] == "D:\\Games");
    CHECK(ReadSteamFolders("\"path\"").empty());
    CHECK(ReadSteamFolders("\"path\" \"D:").empty());
}

TEST_CASE("Finding a command")
{
    CHECK(MatchesSearch("Fire Booster", "boo"));
    CHECK(MatchesSearch("Fire Booster", "  BOOSTER fire "));
    CHECK(MatchesSearch("Fire Booster", ""));
    CHECK_FALSE(MatchesSearch("Fire Booster", "fire missile"));

    CHECK(FindSearch("Fire Booster", "Space", "fire") == SearchHit::Name);
    CHECK(FindSearch("Fire Booster", "Space", "space") == SearchHit::Other);
    CHECK(FindSearch("Fire Booster", "Space", "fire space") == SearchHit::Other);
    CHECK(FindSearch("Fire Booster", "Space", "missile") == SearchHit::None);
    CHECK(FindSearch("Fire Booster", "Space", "") == SearchHit::Name);
}

TEST_SUITE_END();

TEST_SUITE_BEGIN("Escape menu");

TEST_CASE("A section, or everything with what was typed")
{
    std::vector<GameOption> options = {
        MakeSlider("Sound", "Sound effects", "Volume of guns", nullptr, nullptr),
        MakeSlider("Sound", "Voices", "Volume of the commander", nullptr, nullptr),
        MakeSwitch("Graphics", "Stars", "", nullptr, nullptr),
        MakeButton("Help", "Manual", "", "Open", nullptr),
    };
    options.push_back(GameOption());
    options.back().strSection = "Help";
    options.back().strName = "Volume 12";
    options.back().kind = OptionKind::Heading;

    CHECK(FindOptions(options, "Sound", "") == std::vector<int>{ 0, 1 });
    CHECK(FindOptions(options, "Help", " ") == std::vector<int>{ 3, 4 });
    CHECK(FindOptions(options, "Help", "volume") == std::vector<int>{ 0, 1 }); // a heading is no setting
    CHECK(FindOptions(options, "Help", "graphics stars") == std::vector<int>{ 2 });
    CHECK(FindOptions(options, "Help", "nothing").empty());
}

TEST_CASE("What has the typed words in its name comes before what has them in its description")
{
    const std::vector<GameOption> options = {
        MakeChoice("Graphics", "HUD map", "An older one goes bottom left, and then the chat is at the top", nullptr, nullptr),
        MakeChoice("Graphics", "HUD chat", "Older: 10 lines at most, and the map goes to the bottom left", nullptr, nullptr),
        MakeChoice("Graphics", "Chat and map in flight", "Puts both in their Modern or their Classic places", nullptr, nullptr),
        MakeSlider("Game", "Chat text size", "How large the letters of the chat are", nullptr, nullptr),
    };
    CHECK(FindOptions(options, "Help", "chat and map in") == std::vector<int>{ 2, 1 });
    CHECK(FindOptions(options, "Help", "Chat") == std::vector<int>{ 1, 2, 3, 0 });
    CHECK(FindOptions(options, "Help", "map graphics") == std::vector<int>{ 0, 1, 2 });
    CHECK(FindOptions(options, "Graphics", "") == std::vector<int>{ 0, 1, 2 });   // a section keeps its order
}

TEST_CASE("A letter that presses an option by itself, as a message says")
{
    std::vector<GameOption> options = {
        MakeButton("Waiting room", "I'm ready", "", "Ready", nullptr),
        MakeSwitch("Graphics", "Stars", "", nullptr, nullptr),
    };
    CHECK(FindKeyOption(options, "", 'y') == -1); // nobody asks, so it goes to the search
    options[0].chKey = 'Y';
    CHECK(FindKeyOption(options, "", 'y') == 0);
    CHECK(FindKeyOption(options, "", 'Y') == 0);
    CHECK(FindKeyOption(options, "", 's') == -1);
    CHECK(FindKeyOption(options, "ke", 'y') == -1); // in the middle of a word
    CHECK(FindKeyOption(options, "", ' ') == -1);
    CHECK(FindKeyOption(options, "", 8) == -1);
    CHECK(FindKeyOption({}, "", 'y') == -1);
}

TEST_CASE("The end of the old menu's texts")
{
    CHECK(TextAfterLabel("Posters On ") == "On");
    CHECK(TextAfterLabel("Hangar: New (live view)") == "New (live view)");
    CHECK(TextAfterLabel("Vertical Sync (On)") == "On");
    CHECK(TextAfterLabel("Sound Quality - High") == "High");
    CHECK(TextAfterLabel("Off") == "Off");
    CHECK(TextAfterLabel("") == "");
    CHECK(TextAfterLabel("  ") == "");
}

TEST_CASE("A volume from silent to full and back")
{
    const float minGain = -60;
    CHECK(SliderFromGain(0, minGain) == doctest::Approx(1));
    CHECK(SliderFromGain(-60, minGain) == doctest::Approx(0));
    CHECK(SliderFromGain(-10000, minGain) == doctest::Approx(0));
    CHECK(SliderFromGain(20, minGain) == doctest::Approx(1));
    CHECK(GainFromSlider(2, minGain) == doctest::Approx(0));
    CHECK(GainFromSlider(-1, minGain) == doctest::Approx(-60));
    float last = -61;
    for (int i = 0; i <= 20; ++i) {
        const float gain = GainFromSlider(i / 20.0f, minGain);
        CHECK(gain > last);
        CHECK(SliderFromGain(gain, minGain) == doctest::Approx(i / 20.0f));
        last = gain;
    }
}

TEST_CASE("The sound effects start lower, also for a player who has the start before it saved")
{
    CHECK(GetFirstEffectsGain(18) == c_gainEffectsStart);
    CHECK(GetFirstEffectsGain(c_gainEffectsStart) == c_gainEffectsStart);
    for (int gain : { 0, 8, 17, 19, 27, 40, 60 })
        CHECK(GetFirstEffectsGain(gain) == gain); // chosen
    CHECK(SliderFromGain(-(float)c_gainEffectsStart, -60) == doctest::Approx(0.234).epsilon(0.01));
}

TEST_CASE("The first row of a scrolled list")
{
    CHECK(FirstRowAt(0.7f, 5, 9) == 0);
    CHECK(FirstRowAt(0, 20, 9) == 0);
    CHECK(FirstRowAt(1, 20, 9) == 11);
    CHECK(FirstRowAt(5, 20, 9) == 11);
    CHECK(FirstRowAt(-1, 20, 9) == 0);
    CHECK(FirstRowAt(0.5f, 20, 9) == 6);
}

TEST_SUITE_END();
