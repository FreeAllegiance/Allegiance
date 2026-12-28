#ifndef _GAMEOPTION_H_
#define _GAMEOPTION_H_

// One line of the new Escape menu (src/WinTrek/escapemenu.cpp) and of the mouse part of the controls screen. WinTrek.cpp makes them
// from the settings it has. This takes plain values and needs no other header of the game, so tests can call it.

#include "controlmap.h"

#include <cctype>
#include <cmath>
#include <functional>

enum class OptionKind { None, Slider, Switch, Choice, Button, Heading, Gray };  // Gray: a slider that does nothing now, and its text says why

struct GameOption
{
    std::string strSection;
    std::string strName;
    std::string strDescription;
    OptionKind kind = OptionKind::None;
    std::function<std::string()> fnText;    // of a choice or a button. A switch says On or Off by itself, and a slider 0 to 100 without one
    std::function<bool()> fnIsOn;           // of a switch
    std::function<void()> fnPress;          // of a switch, a choice or a button
    std::function<float()> fnGet;           // of a slider, from 0 to 1
    std::function<void(float)> fnSet;
    bool bCloses = false;                   // the menu closes first
    bool bReopens = false;                  // and opens again afterwards, drawn anew
    char chKey = 0;                         // this letter alone presses it, because a message names it
};

inline GameOption MakeSwitch(const char* szSection, const char* szName, const char* szDescription, std::function<bool()> fnIsOn, std::function<void()> fnPress)
{
    GameOption option;
    option.strSection = szSection; option.strName = szName; option.strDescription = szDescription;
    option.kind = OptionKind::Switch; option.fnIsOn = fnIsOn; option.fnPress = fnPress;
    return option;
}

inline GameOption MakeChoice(const char* szSection, const char* szName, const char* szDescription, std::function<std::string()> fnText, std::function<void()> fnPress)
{
    GameOption option;
    option.strSection = szSection; option.strName = szName; option.strDescription = szDescription;
    option.kind = OptionKind::Choice; option.fnText = fnText; option.fnPress = fnPress;
    return option;
}

inline GameOption MakeSlider(const char* szSection, const char* szName, const char* szDescription, std::function<float()> fnGet, std::function<void(float)> fnSet)
{
    GameOption option;
    option.strSection = szSection; option.strName = szName; option.strDescription = szDescription;
    option.kind = OptionKind::Slider; option.fnGet = fnGet; option.fnSet = fnSet;
    return option;
}

inline GameOption MakeButton(const char* szSection, const std::string& strName, const std::string& strDescription, const std::string& strLabel, std::function<void()> fnPress, bool bCloses = true)
{
    GameOption option;
    option.strSection = szSection; option.strName = strName; option.strDescription = strDescription;
    option.kind = OptionKind::Button; option.fnText = [strLabel]() { return strLabel; }; option.fnPress = fnPress; option.bCloses = bCloses;
    return option;
}

// What the right side shows: the section, or while something is typed in the search box, everything that has it: first in
// its name, and then in its description or its section
inline std::vector<int> FindOptions(const std::vector<GameOption>& options, const std::string& strSection, const std::string& strSearch)
{
    std::vector<int> found, later;
    const bool bSearch = strSearch.find_first_not_of(' ') != std::string::npos;
    for (int i = 0; i < (int)options.size(); ++i) {
        const GameOption& option = options[i];
        if (!bSearch) {
            if (option.strSection == strSection)
                found.push_back(i);
        } else if (option.kind != OptionKind::Heading) {
            const SearchHit hit = FindSearch(option.strName, option.strDescription + " " + option.strSection, strSearch);
            if (hit != SearchHit::None)
                (hit == SearchHit::Name ? found : later).push_back(i);
        }
    }
    found.insert(found.end(), later.begin(), later.end());
    return found;
}

// The option that a letter presses by itself, or -1. Only as the first letter: after that, it belongs to the search
inline int FindKeyOption(const std::vector<GameOption>& options, const std::string& strSearch, int ch)
{
    if (!strSearch.empty() || ch <= ' ' || ch > 126)
        return -1;
    for (int i = 0; i < (int)options.size(); ++i) {
        if (options[i].chKey != 0 && toupper(ch) == toupper(options[i].chKey))
            return i;
    }
    return -1;
}

// The old menu's texts have the setting at the end: "Posters On ", "Hangar: New", "Vertical Sync (On)". This is only that part
inline std::string TextAfterLabel(std::string text)
{
    while (!text.empty() && text.back() == ' ')
        text.pop_back();
    if (!text.empty() && text.back() == ')' && text.find('(') != std::string::npos && text.find(": ") == std::string::npos) {
        const size_t start = text.rfind('(') + 1;
        return text.substr(start, text.size() - 1 - start);
    }
    const size_t colon = text.rfind(": ");
    if (colon != std::string::npos)
        return text.substr(colon + 2);
    const size_t dash = text.rfind(" - ");
    if (dash != std::string::npos)
        return text.substr(dash + 3);
    const size_t space = text.rfind(' ');
    return space == std::string::npos ? text : text.substr(space + 1);
}

// A volume is kept in decibels, from minGain (silent) to 0. Half of the slider is a quarter of the way down, near how loud it sounds
inline float SliderFromGain(float gain, float minGain)
{
    const float level = 1 - std::max(minGain, std::min(0.0f, gain)) / minGain;
    return level * level;
}

inline float GainFromSlider(float slider, float minGain)
{
    return minGain * (1 - std::sqrt(std::max(0.0f, std::min(1.0f, slider))));
}

// How far the sound effects are turned down until the player moves the slider: the loudest moment of a fight is then no louder than a
// spoken warning about our own ship, with the voices at their own start of 20
const int c_gainEffectsStart = 31;
const int c_gainEffectsStartBefore = 18;

// The saved level, for a player who has never had that start. The one before it can be saved without anyone having chosen it
inline int GetFirstEffectsGain(int gainSaved)
{
    return gainSaved == c_gainEffectsStartBefore ? c_gainEffectsStart : gainSaved;
}

// How far a list is scrolled: the first row that shows, for a scroll bar from 0 to 1
inline int FirstRowAt(float position, int cRows, int cVisible)
{
    return cRows <= cVisible ? 0 : (int)(std::max(0.0f, std::min(1.0f, position)) * (cRows - cVisible) + 0.5f);
}

#endif
