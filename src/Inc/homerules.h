#ifndef _HOMERULES_H_
#define _HOMERULES_H_

// Rules of the windows that open from the newer home screen (src/WinTrek/homewindows.cpp): the servers on the local network,
// signing in, a CD key, and an update. They take plain values and need no other header of the game, so tests can call them.

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <vector>

struct LanServer
{
    std::array<unsigned char, 16>   id;     // the GUID of its session
    std::string                     strName;
    int                             cPlayers;
    int                             cMaxPlayers;
};

// Those that the player can choose from, by name. A server can answer a search more than once. As in the classic list, a game for one
// player and a server of the lobby (1000 players or more) don't show.
inline std::vector<LanServer> GetShownLanServers(const std::vector<LanServer>& found)
{
    std::vector<LanServer> shown;
    for (const LanServer& server : found) {
        const bool bThere = std::any_of(shown.begin(), shown.end(), [&server](const LanServer& other) { return other.id == server.id; });
        if (!bThere && server.cMaxPlayers > 1 && server.cMaxPlayers < 1000)
            shown.push_back(server);
    }
    std::stable_sort(shown.begin(), shown.end(), [](const LanServer& one, const LanServer& other) {
        return std::lexicographical_compare(one.strName.begin(), one.strName.end(), other.strName.begin(), other.strName.end(),
            [](unsigned char a, unsigned char b) { return std::tolower(a) < std::tolower(b); });
    });
    return shown;
}

// The one that is chosen after a search: the same as before if it is still there, or else the first. -1 without servers
inline int GetChosenLanServer(const std::vector<LanServer>& shown, const LanServer* pserverBefore)
{
    for (size_t i = 0; pserverBefore && i < shown.size(); ++i) {
        if (shown[i].id == pserverBefore->id)
            return (int)i;
    }
    return shown.empty() ? -1 : 0;
}

// A text after a key, as in the classic boxes: letters go to its end, and Backspace takes the last one away
inline std::string GetTypedText(const std::string& strText, int key, size_t maxLength)
{
    if (key == 8)
        return strText.substr(0, strText.empty() ? 0 : strText.size() - 1);
    if (key < ' ' || key == 127 || key > 255 || strText.size() >= maxLength)
        return strText;
    return strText + (char)key;
}

// The classic window has the same rule
inline bool CanSignInAs(const std::string& strName)
{
    return !strName.empty() && strName[0] != ' ';
}

// A CD key as the game keeps it: capitals, without spaces. The classic window does the same
inline std::string GetCDKeyText(const std::string& strTyped)
{
    std::string strKey;
    for (unsigned char c : strTyped) {
        if (c != ' ')
            strKey += (char)std::toupper(c);
    }
    return strKey;
}

// Under the bars of an update. The first file is number 1
inline std::string GetUpdateFileText(const std::string& strFile, int number, int cFiles)
{
    return "File " + std::to_string(number) + " of " + std::to_string((std::max)(number, cFiles)) + ": " + strFile;
}

inline std::string GetUpdateTimeText(int seconds)
{
    const int minutes = (std::max)(seconds - 1, 0) / 60 + 1;
    return minutes == 1 ? "About a minute left" : "About " + std::to_string(minutes) + " minutes left";
}

#endif
