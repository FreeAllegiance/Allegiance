#ifndef _lessonkeys_h_
#define _lessonkeys_h_

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <vector>

#include "controlmap.h"

// The texts of the lessons name the player's own keys. Where a key goes, a text has a name in braces: "Press {cloak} to activate your cloak."
// Only the standard library is needed here, so tests can call it. GetLessonText in gamecontrols.h knows the names and the keys.

struct LessonKey
{
    std::string      strName;   // in small letters
    std::vector<int> commands;  // the first one that has a key counts
    int              vkUsual;   // what a lesson tries first when none of them has a key
};

// The player's keys as a lesson has them. A command that a lesson needs and that has no key gets a free one: the usual key, or else the first free
// letter or number. So no step waits for something that nobody can press. It holds as long as the lesson goes on, and never goes into the player's
// file. A joystick that isn't there has no buttons.
inline ControlMap GetLessonControls(ControlMap map, const std::vector<LessonKey>& keys, int cJoysticks)
{
    for (auto& entry : map.commands)
        entry.second.erase(std::remove_if(entry.second.begin(), entry.second.end(), [=](const ControlKey& key) { return key.device >= cJoysticks; }), entry.second.end());
    for (const LessonKey& key : keys)
    {
        if (CountWithKeys(map, key.commands) > 0)
            continue;
        std::vector<int> tries(1, key.vkUsual);
        for (const char c : std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"))
            tries.push_back(c);     // the virtual key of a letter or a number is its character
        for (int vk : tries)
        {
            if (vk != 0 && map.CommandOf(MakeKey(vk)) == -1)
            {
                map.commands[key.commands[0]].push_back(MakeKey(vk));
                break;
            }
        }
    }
    return map;
}

// A button of the mouse or a joystick goes to the lesson first, as a key does (OnKey in WinTrek.cpp). Some steps wait for the press itself and see
// nothing of what the ship does with it. The lesson can also keep it from the ship.
template<class Key, class LessonHears, class ShipDoes>
void SendButtonPress(Key command, LessonHears fnLessonHears, ShipDoes fnShipDoes)
{
    if (fnLessonHears(command))
        fnShipDoes(command);
}

const char* const c_szNoLessonKey = "a key that you set in Menu, Controls";

// A part behind a "|" is left out when the player has no key for it. In the first part, words say where to set one.
inline std::string FillLessonText(const std::string& strText, const std::vector<LessonKey>& keys, const std::function<std::string(int)>& fnKeyOf)
{
    std::string strFilled;
    for (size_t start = 0; start <= strText.size();)
    {
        const size_t end = std::min(strText.find('|', start), strText.size());
        std::string strPart;
        bool bMissing = false;
        for (size_t i = start; i < end; ++i)
        {
            const size_t close = strText[i] == '{' ? strText.find('}', i) : std::string::npos;
            if (close >= end)
            {
                strPart += strText[i];
                continue;
            }
            std::string strName = strText.substr(i + 1, close - i - 1), strKey;
            std::transform(strName.begin(), strName.end(), strName.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            for (const LessonKey& key : keys)
                if (key.strName == strName)
                    for (size_t each = 0; each < key.commands.size() && strKey.empty(); ++each)
                        strKey = fnKeyOf(key.commands[each]);
            bMissing = bMissing || strKey.empty();
            strPart += strKey.empty() ? c_szNoLessonKey : strKey;
            i = close;
        }
        if (start == 0)
            strFilled = strPart;
        else if (!bMissing)
            strFilled += " " + strPart;
        start = end + 1;
    }
    return strFilled;
}

#endif
