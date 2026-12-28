#ifndef _CONTROLMAP_H_
#define _CONTROLMAP_H_

// The keys of the controls screen (src/WinTrek/controlspanel.cpp): who has which key, what a change does to the others, and the key
// file that the game reads (Artwork/inputmap1.mdl). An older Allegiance wrote the same file, so its keys can be brought over.
// This takes plain values and needs no other header of the game, so tests can call it.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

const int c_controlShift = 1;
const int c_controlCtrl = 2;
const int c_controlAlt = 4;
const int c_controlAny = 8;         // in the file: whatever else is held down
const int c_deviceKeyboard = -2;
const int c_deviceMouse = -1;       // and from 0 on, the joysticks
const int c_cControlAxes = 6;       // yaw, pitch, roll, throttle, hat, hat as buttons

struct ControlKey
{
    int device;
    int code;       // a virtual key, or the number of the button
    int modifiers;  // of a key. Never c_controlAny

    bool operator==(const ControlKey& other) const { return device == other.device && code == other.code && modifiers == other.modifiers; }
    bool operator<(const ControlKey& other) const
    {
        return device != other.device ? device < other.device : code != other.code ? code < other.code : modifiers < other.modifiers;
    }
};

inline ControlKey MakeKey(int vk, int modifiers = 0) { return { c_deviceKeyboard, vk, modifiers & c_controlAny ? 0 : modifiers }; }
inline ControlKey MakeMouseButton(int button) { return { c_deviceMouse, button, 0 }; }

struct ControlAxis
{
    int joystick = -1;  // -1: none
    int value = 0;

    bool operator==(const ControlAxis& other) const { return joystick == other.joystick && (joystick < 0 || value == other.value); }
};

struct ControlMap
{
    std::map<int, std::vector<ControlKey>> commands; // a command without keys isn't in it
    ControlAxis axes[c_cControlAxes];
    int newestKnown = -1;       // see AddNewerKeys. It isn't a key, so two maps with the same keys are the same without it

    const std::vector<ControlKey>& KeysOf(int command) const
    {
        static const std::vector<ControlKey> none;
        auto found = commands.find(command);
        return found == commands.end() ? none : found->second;
    }

    // The command that has this key, or -1
    int CommandOf(const ControlKey& key) const
    {
        for (const auto& entry : commands)
            if (std::find(entry.second.begin(), entry.second.end(), key) != entry.second.end())
                return entry.first;
        return -1;
    }

    void Remove(int command, const ControlKey& key)
    {
        auto found = commands.find(command);
        if (found == commands.end())
            return;
        found->second.erase(std::remove(found->second.begin(), found->second.end(), key), found->second.end());
        if (found->second.empty())
            commands.erase(found);
    }

    // In place of the key at this index, or as one more. Whoever has the key keeps it: see Take and Swap
    void Put(int command, int index, const ControlKey& key)
    {
        std::vector<ControlKey>& keys = commands[command];
        if (index >= 0 && index < (int)keys.size())
            keys[index] = key;
        else
            keys.push_back(key);
        // the command may have had this key already, at another place
        std::vector<ControlKey> unique;
        for (const ControlKey& each : keys)
            if (std::find(unique.begin(), unique.end(), each) == unique.end())
                unique.push_back(each);
        keys = unique;
    }

    // The key goes to this command, and the one that had it is without it
    void Take(int command, int index, const ControlKey& key)
    {
        for (int other = CommandOf(key); other != -1 && other != command; other = CommandOf(key))
            Remove(other, key);
        Put(command, index, key);
    }

    // The two commands trade keys. Needs a key at the index
    void Swap(int command, int index, const ControlKey& key)
    {
        const std::vector<ControlKey>& keys = KeysOf(command);
        const int other = CommandOf(key);
        if (other == -1 || other == command || index < 0 || index >= (int)keys.size()) {
            Take(command, index, key);
            return;
        }
        const ControlKey old = keys[index];
        std::vector<ControlKey>& others = commands[other];
        *std::find(others.begin(), others.end(), key) = old;
        Put(command, index, key);
    }

    bool HasSameKeys(int command, const ControlMap& other) const
    {
        std::vector<ControlKey> ours = KeysOf(command), theirs = other.KeysOf(command);
        std::sort(ours.begin(), ours.end());
        std::sort(theirs.begin(), theirs.end());
        return ours == theirs;
    }

    bool operator==(const ControlMap& other) const
    {
        for (const auto& entry : commands)
            if (!HasSameKeys(entry.first, other))
                return false;
        return commands.size() == other.commands.size() && std::equal(axes, axes + c_cControlAxes, other.axes);
    }
};

// How many of these commands have a key, and how many have other keys than in the other map
inline int CountWithKeys(const ControlMap& map, const std::vector<int>& commands)
{
    return (int)std::count_if(commands.begin(), commands.end(), [&](int command) { return !map.KeysOf(command).empty(); });
}

inline int CountChanged(const ControlMap& map, const ControlMap& other, const std::vector<int>& commands)
{
    return (int)std::count_if(commands.begin(), commands.end(), [&](int command) { return !map.HasSameKeys(command, other); });
}

//////////////////////////////////////////////////////////////////////////////
//
// The file
//
//////////////////////////////////////////////////////////////////////////////

// The rows of a list of numbers: name = [ (1, 2, 3), ... ];  Anything else in it ends the list there.
inline std::vector<std::vector<int>> ReadNumberRows(const std::string& strText, const std::string& strName, int cColumns, bool* pbFound = nullptr)
{
    std::vector<std::vector<int>> rows;
    if (pbFound)
        *pbFound = false;
    size_t at = 0;
    const char* const szSpace = " \t\r\n";
    for (;; ++at) {
        at = strText.find(strName, at);
        if (at == std::string::npos)
            return rows;
        // the whole name, at the start of a line
        const size_t before = at == 0 ? std::string::npos : strText.find_last_not_of(" \t", at - 1);
        const size_t after = strText.find_first_not_of(szSpace, at + strName.size());
        if ((before == std::string::npos || strText[before] == '\n' || strText[before] == ';') && after != std::string::npos && strText[after] == '=') {
            at = strText.find_first_not_of(szSpace, after + 1);
            break;
        }
    }
    if (at == std::string::npos || strText[at] != '[')
        return rows;
    if (pbFound)
        *pbFound = true;
    ++at;
    while ((at = strText.find_first_not_of(" \t\r\n,", at)) != std::string::npos && strText[at] == '(') {
        std::vector<int> row;
        ++at;
        for (int column = 0; column < cColumns; ++column) {
            at = strText.find_first_not_of(szSpace, at);
            if (at == std::string::npos)
                return rows;
            const char* const pcStart = strText.c_str() + at;
            char* pcEnd = nullptr;
            const long value = strtol(pcStart, &pcEnd, 10);
            if (pcEnd == pcStart || value < -1000000 || value > 1000000)
                return rows;
            row.push_back((int)value);
            at = strText.find_first_not_of(szSpace, at + (pcEnd - pcStart));
            if (at == std::string::npos || strText[at] != (column + 1 < cColumns ? ',' : ')'))
                return rows;
            ++at;
        }
        rows.push_back(row);
    }
    return rows;
}

// One line of the file into the map. The game trusts the file, so nothing that it can't use may get through: a key or a command
// outside its tables, or a key that already has a command.
inline void AddFromFile(ControlMap& map, int cCommands, int device, int code, int modifiers, int command)
{
    if (command < 0 || command >= cCommands || modifiers < 0 || modifiers > c_controlAny)
        return;
    if (device == c_deviceKeyboard ? code < 1 || code > 255 : device == c_deviceMouse ? code < 0 || code > 9 : device > 15 || code < -4 || code > 127)
        return;
    const ControlKey key = device == c_deviceKeyboard ? MakeKey(code, modifiers) : ControlKey{ device, code, 0 };
    if (map.CommandOf(key) == -1)
        map.commands[command].push_back(key);
}

// A command that a player's own key file from before it doesn't have, and the keys for it, best first
struct NewerKey
{
    int command;
    std::vector<int> keys;
};

// Gives each of them the first key that is free without Shift, Ctrl and Alt. A file that was written after that says up to which command it
// knew them: one that has no key there is without it because the player took it away, and it stays so.
template<class NewerKeys>
void AddNewerKeys(ControlMap& map, const NewerKeys& newer)
{
    int newest = map.newestKnown;
    for (const NewerKey& each : newer) {
        newest = std::max(newest, each.command);
        if (each.command <= map.newestKnown || !map.KeysOf(each.command).empty())
            continue;
        for (int vk : each.keys) {
            if (map.CommandOf(MakeKey(vk)) == -1) {
                map.commands[each.command].push_back(MakeKey(vk));
                break;
            }
        }
    }
    map.newestKnown = newest;
}

// From the file, where it's a pair: the commands from 0 to this one were known. A program that has fewer of them forgets the others' keys
// when it writes the file, so it can't say that it knew them.
inline void SetKnownFromFile(ControlMap& map, int cCommands, int newest)
{
    map.newestKnown = std::max(-1, std::min(newest, cCommands - 1));
}

// Whether the key does something else with Shift, Ctrl or Alt. Then it only works alone, and otherwise whatever is held down too
inline bool HasOtherWithModifiers(const ControlMap& map, int vk)
{
    for (int modifiers = 1; modifiers < c_controlAny; ++modifiers)
        if (map.CommandOf(MakeKey(vk, modifiers)) != -1)
            return true;
    return false;
}

inline void SetAxisFromFile(ControlMap& map, int axis, int joystick, int value)
{
    if (axis < c_cControlAxes && joystick >= 0 && joystick <= 15 && value >= 0 && value <= 31) {
        map.axes[axis].joystick = joystick;
        map.axes[axis].value = value;
    }
}

// False if this isn't a key file, or has no keys. cCommands: the game knows the commands below this number
inline bool ReadControlFile(const std::string& strText, int cCommands, ControlMap& map)
{
    map = ControlMap();
    bool bFound;
    for (const std::vector<int>& row : ReadNumberRows(strText, "keyCommandMap", 3, &bFound))
        AddFromFile(map, cCommands, c_deviceKeyboard, row[0], row[1], row[2]);
    if (!bFound || map.commands.empty())
        return false;
    for (const std::vector<int>& row : ReadNumberRows(strText, "mouseButtonCommandMap", 2))
        AddFromFile(map, cCommands, c_deviceMouse, row[0], 0, row[1]);
    for (const std::vector<int>& row : ReadNumberRows(strText, "buttonCommandMap", 3))
        if (row[0] >= 0)
            AddFromFile(map, cCommands, row[0], row[1], 0, row[2]);

    std::vector<std::vector<int>> axes = ReadNumberRows(strText, "numericValuesNew", 2, &bFound);
    if (!bFound) {
        // from before 2006, when the third and the fourth axis were the other way around
        axes = ReadNumberRows(strText, "numericValues", 2);
        for (std::vector<int>& row : axes)
            row[1] = row[1] == 2 ? 3 : row[1] == 3 ? 2 : row[1];
    }
    for (int i = 0; i < (int)axes.size(); ++i)
        SetAxisFromFile(map, i, axes[i][0], axes[i][1]);
    for (const std::vector<int>& row : ReadNumberRows(strText, "knownCommands", 2))
        SetKnownFromFile(map, cCommands, row[1]);
    return true;
}

inline std::string WriteControlFile(const ControlMap& map)
{
    // a key that is used without Shift, Ctrl or Alt only works with them held down too
    std::vector<bool> withModifiers(256, false);
    for (const auto& entry : map.commands)
        for (const ControlKey& key : entry.second)
            if (key.device == c_deviceKeyboard && key.modifiers != 0)
                withModifiers[key.code & 255] = true;

    std::string keys, mouse, buttons, axes;
    auto fnAdd = [](std::string& list, std::initializer_list<int> numbers) {
        list += list.empty() ? "        (" : ",\n        (";
        bool bFirst = true;
        for (int number : numbers) {
            list += (bFirst ? "" : ", ") + std::to_string(number);
            bFirst = false;
        }
        list += ")";
    };
    for (const auto& entry : map.commands)
        for (const ControlKey& key : entry.second) {
            if (key.device == c_deviceKeyboard)
                fnAdd(keys, { key.code, key.modifiers == 0 && !withModifiers[key.code & 255] ? c_controlAny : key.modifiers, entry.first });
            else if (key.device == c_deviceMouse)
                fnAdd(mouse, { key.code, entry.first });
            else
                fnAdd(buttons, { key.device, key.code, entry.first });
        }
    for (const ControlAxis& axis : map.axes)
        fnAdd(axes, { axis.joystick, axis.joystick < 0 ? 0 : axis.value });

    auto fnList = [](const char* szName, const std::string& list) {
        return std::string(szName) + " =\n    [\n" + list + (list.empty() ? "" : "\n") + "    ];\n";
    };
    return "use \"commands\";\nuse \"keycode\";\n" + fnList("keyCommandMap", keys) + fnList("mouseButtonCommandMap", mouse)
        + fnList("buttonCommandMap", buttons) + fnList("numericValuesNew", axes)
        + (map.newestKnown < 0 ? "" : fnList("knownCommands", "        (0, " + std::to_string(map.newestKnown) + ")"));
}

//////////////////////////////////////////////////////////////////////////////
//
// Bringing over the keys of an older Allegiance
//
//////////////////////////////////////////////////////////////////////////////

// A command that the older game didn't have, and the keys to offer for it, best first
struct NewCommand
{
    int command;
    std::vector<ControlKey> offers;
};

// One that can't have its usual key, because the old keys use it for something else
struct ControlClash
{
    int command;
    ControlKey usual;               // what Helium Run uses
    int other;                      // the command that has it in the old keys
    std::vector<ControlKey> free;   // at most three to pick from
};

// Gives the new commands their usual keys where the old keys leave them free, and returns the others with free keys to pick from
inline std::vector<ControlClash> AddNewCommands(ControlMap& old, const ControlMap& usual, const std::vector<NewCommand>& newCommands)
{
    std::vector<ControlClash> clashes;
    for (const NewCommand& each : newCommands) {
        if (!old.KeysOf(each.command).empty())
            continue;
        const std::vector<ControlKey> keys = usual.KeysOf(each.command);
        for (const ControlKey& key : keys)
            if (old.CommandOf(key) == -1)
                old.Put(each.command, -1, key);
        if (keys.empty() || !old.KeysOf(each.command).empty())
            continue;
        ControlClash clash = { each.command, keys[0], old.CommandOf(keys[0]), {} };
        for (const ControlKey& offer : each.offers)
            if (clash.free.size() < 3 && old.CommandOf(offer) == -1)
                clash.free.push_back(offer);
        clashes.push_back(clash);
    }
    return clashes;
}

// Which of its free keys each one gets at first: the first that no earlier one took. -1 if it has none
inline std::vector<int> PickFreeKeys(const std::vector<ControlClash>& clashes)
{
    std::vector<int> picks;
    std::vector<ControlKey> taken;
    for (const ControlClash& clash : clashes) {
        int pick = -1;
        for (int i = 0; i < (int)clash.free.size() && pick == -1; ++i)
            if (std::find(taken.begin(), taken.end(), clash.free[i]) == taken.end())
                pick = i;
        if (pick != -1)
            taken.push_back(clash.free[pick]);
        picks.push_back(pick);
    }
    return picks;
}

// A number setting of the older game's config.json, or the default
inline int ReadOldSetting(const std::string& strJson, const std::string& strName, int valueDefault)
{
    const size_t at = strJson.find("\"" + strName + "\"");
    if (at == std::string::npos)
        return valueDefault;
    const size_t number = strJson.find_first_not_of(" \t\r\n:\"", at + strName.size() + 2);
    if (number == std::string::npos || strJson[number] < '0' || strJson[number] > '9')
        return valueDefault;
    return atoi(strJson.c_str() + number);
}

// The folders of Steam's libraryfolders.vdf, each on a line like "path"  "D:\\Program Files\\Steam"
inline std::vector<std::string> ReadSteamFolders(const std::string& strText)
{
    std::vector<std::string> folders;
    for (size_t at = strText.find("\"path\""); at != std::string::npos; at = strText.find("\"path\"", at + 1)) {
        const size_t start = strText.find('"', at + 6);
        const size_t end = start == std::string::npos ? start : strText.find('"', start + 1);
        if (end == std::string::npos)
            break;
        std::string folder;
        for (size_t i = start + 1; i < end; ++i) {
            if (strText[i] == '\\' && i + 1 < end && strText[i + 1] == '\\')
                ++i;
            folder += strText[i];
        }
        if (!folder.empty())
            folders.push_back(folder);
    }
    return folders;
}

//////////////////////////////////////////////////////////////////////////////
//
// Finding a command by name or key
//
//////////////////////////////////////////////////////////////////////////////

inline std::string ToLowerText(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
    return text;
}

// Every word has to be in it, in any order
inline bool MatchesSearch(const std::string& strText, const std::string& strSearch)
{
    const std::string text = ToLowerText(strText), search = ToLowerText(strSearch);
    for (size_t at = search.find_first_not_of(' '); at != std::string::npos;) {
        const size_t end = search.find(' ', at);
        if (text.find(search.substr(at, end == std::string::npos ? end : end - at)) == std::string::npos)
            return false;
        at = end == std::string::npos ? end : search.find_first_not_of(' ', end);
    }
    return true;
}

// The order in a list of what was found: what has all the words in its name comes first, and then what needs its other text for them
enum class SearchHit { None, Other, Name };

inline SearchHit FindSearch(const std::string& strName, const std::string& strOther, const std::string& strSearch)
{
    return MatchesSearch(strName, strSearch) ? SearchHit::Name : MatchesSearch(strName + " " + strOther, strSearch) ? SearchHit::Other : SearchHit::None;
}

#endif
