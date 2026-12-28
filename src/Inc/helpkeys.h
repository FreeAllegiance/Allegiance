#ifndef _HELPKEYS_H_
#define _HELPKEYS_H_

// What the help screen (src/WinTrek/helppanel.cpp) says about each key and command, from the player's own keys.
// This takes plain values and needs no other header of the game but the one of the keys, so tests can call it.

#include "controlmap.h"

#include <functional>

enum HelpGroup { c_helpNone, c_helpFlying, c_helpGear, c_helpTargets, c_helpScreens }; // each has its own look on the keyboard

struct HelpCommand
{
    int         command;
    std::string strText;    // short: it goes on a key
    HelpGroup   group;
};

// A line of a list: what these commands do, and their keys before it
struct HelpLine
{
    int              section;
    std::vector<int> commands;
    std::string      strText;
};

struct HelpKey
{
    std::string strText;
    HelpGroup   group = c_helpNone;
};

typedef std::function<std::string(const ControlKey&)> KeyNamer; // as the controls screen calls it, such as "Ctrl+A"

const size_t c_helpKeyLine = 9; // letters in one of the two lines on a key

// As many words as fit on a key
inline std::string FitOnKey(const std::string& strText)
{
    std::string result;
    size_t cLine = 0;
    int line = 1;
    for (size_t at = strText.find_first_not_of(' '); at != std::string::npos;) {
        const size_t end = strText.find(' ', at);
        std::string word = strText.substr(at, end == std::string::npos ? end : end - at);
        if (word.size() > c_helpKeyLine)
            word = word.substr(0, c_helpKeyLine - 1) + ".";
        if (cLine != 0 && cLine + 1 + word.size() > c_helpKeyLine) {
            if (++line > 2)
                break;
            cLine = 0;
        }
        result += (result.empty() ? "" : " ") + word;
        cLine += (cLine ? 1 : 0) + word.size();
        at = end == std::string::npos ? end : strText.find_first_not_of(' ', end);
    }
    return result;
}

inline const HelpCommand* FindHelpCommand(const std::vector<HelpCommand>& commands, int command)
{
    for (const HelpCommand& each : commands)
        if (each.command == command)
            return &each;
    return nullptr;
}

// What is on a key of the keyboard. One that only does something together with Shift, Ctrl or Alt says that
inline HelpKey GetHelpKey(const ControlMap& map, const std::vector<HelpCommand>& commands, int vk)
{
    static const struct { int modifiers; const char* szText; } c_with[] = {
        { 0, "" }, { c_controlCtrl, "With Ctrl" }, { c_controlShift, "With Shift" }, { c_controlAlt, "With Alt" }
    };
    HelpKey key;
    for (const auto& with : c_with) {
        const HelpCommand* pcommand = FindHelpCommand(commands, map.CommandOf(MakeKey(vk, with.modifiers)));
        if (pcommand) {
            key.strText = with.modifiers ? with.szText : FitOnKey(pcommand->strText);
            key.group = pcommand->group;
            break;
        }
    }
    return key;
}

inline HelpKey GetHelpMouseButton(const ControlMap& map, const std::vector<HelpCommand>& commands, int button)
{
    HelpKey key;
    if (const HelpCommand* pcommand = FindHelpCommand(commands, map.CommandOf(MakeMouseButton(button)))) {
        key.strText = pcommand->strText;
        key.group = pcommand->group;
    }
    return key;
}

// The keys of the keyboard in front of a line, or empty: then there is nothing to say about it.
// One command shows two of its keys. Up to four show one each, in their order, and more of them only the ones that have a key.
inline std::string GetHelpLineKeys(const ControlMap& map, const HelpLine& line, const KeyNamer& fnName)
{
    auto fnKeysOf = [&](int command) {
        std::vector<ControlKey> keys;
        for (const ControlKey& key : map.KeysOf(command))
            if (key.device == c_deviceKeyboard)
                keys.push_back(key);
        return keys;
    };

    if (line.commands.size() == 1) {
        const std::vector<ControlKey> keys = fnKeysOf(line.commands[0]);
        return keys.empty() ? "" : fnName(keys[0]) + (keys.size() > 1 ? " or " + fnName(keys[1]) : "");
    }

    std::vector<ControlKey> first;
    std::string strList;
    for (int command : line.commands) {
        const std::vector<ControlKey> keys = fnKeysOf(command);
        if (keys.empty() && line.commands.size() > 4)
            continue;
        strList += (strList.empty() ? "" : ", ") + (keys.empty() ? std::string("none") : fnName(keys[0]));
        if (!keys.empty())
            first.push_back(keys[0]);
    }
    if (first.empty())
        return "";

    // "Shift+T F U" instead of "Shift+T, Shift+F, Shift+U"
    const int modifiers = first[0].modifiers;
    if (line.commands.size() > 4 && modifiers != 0
        && std::all_of(first.begin(), first.end(), [&](const ControlKey& key) { return key.modifiers == modifiers; })) {
        strList = fnName(first[0]);
        for (size_t i = 1; i < first.size(); ++i)
            strList += " " + fnName(MakeKey(first[i].code));
    }
    return strList;
}

// The keys that the picture of the keyboard doesn't have, such as "Num 5: Free look, F13: Boost"
inline std::string GetHelpOtherKeys(const ControlMap& map, const std::vector<HelpCommand>& commands, const std::vector<int>& shown, const KeyNamer& fnName)
{
    std::string strList;
    for (const HelpCommand& each : commands)
        for (const ControlKey& key : map.KeysOf(each.command))
            if (key.device == c_deviceKeyboard && std::find(shown.begin(), shown.end(), key.code) == shown.end())
                strList += (strList.empty() ? "" : ", ") + fnName(key) + ": " + each.strText;
    return strList;
}

#endif
