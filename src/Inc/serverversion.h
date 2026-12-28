#ifndef _SERVERVERSION_H_
#define _SERVERVERSION_H_

// Which servers let this game in. A server only takes players with its own message version (MSGVER in MessageVersion.h), and the lobby
// doesn't pass that number on. So our servers put it behind two texts that every lobby does pass on: the server's location, and the
// version of the server that each game in the list carries. A server without it is one with the standard version of the game.
//
// The rules take plain values and need no other header of the game, so tests can call them. On a branch that isn't the experimental one,
// change the words of the texts below.

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The text with " v234" behind it, in cbMax bytes with the 0 at the end. The text itself is cut if there isn't room for both.
inline std::string MarkMessageVersion(const char* szText, int version, size_t cbMax)
{
    const std::string strMark = "v" + std::to_string(version);
    std::string strText = szText ? szText : "";
    const size_t cchMost = cbMax > strMark.size() + 2 ? cbMax - strMark.size() - 2 : 0; // the space and the 0
    if (strText.size() > cchMost)
        strText.resize(cchMost);
    while (!strText.empty() && strText.back() == ' ')
        strText.pop_back();
    return strText.empty() ? strMark : strText + " " + strMark;
}

// The number that MarkMessageVersion put there, or 0 for a server that doesn't say any
inline int GetMarkedMessageVersion(const char* szText)
{
    if (!szText)
        return 0;
    const char* const szEnd = szText + strlen(szText);
    const char* szNumber = szEnd;
    while (szNumber > szText && isdigit((unsigned char)szNumber[-1]))
        --szNumber;
    if (szNumber == szEnd || szEnd - szNumber > 6 || szNumber == szText || szNumber[-1] != 'v')
        return 0;
    if (szNumber - 1 > szText && szNumber[-2] != ' ')
        return 0; // the end of a word
    return atoi(szNumber);
}

// Why a game in the lobby's list can't be joined, or null if it can. szServerVersion is the text from the lobby.
inline const char* GetOtherVersionText(const char* szServerVersion, int version)
{
    const int versionServer = GetMarkedMessageVersion(szServerVersion);
    if (versionServer == version)
        return nullptr;
    if (versionServer == 0)
        return "This game has the standard version of Allegiance and you have the experimental one, so its server won't let you in. "
            "To play there, right-click Allegiance in Steam, choose Properties, then Betas, and switch back. Training works in both.";
    return versionServer > version
        ? "Your game is out of date. Restart Steam to update it, then try again."
        : "This server is running an older version. Please choose another game.";
}

// Said when the game has no address of a lobby (lobbyfile.h). Change the words once our lobby is open: then the file is broken.
inline const char* GetNoLobbyText()
{
    return "Online games with the experimental version aren't open yet. Training works without them: lessons, and an arena to practice in.";
}

// Said when the lobby has no server at all, and when it only has servers of another version
inline const char* GetNoServerText()
{
    return "No server with the experimental version is running right now. Training works without one: lessons, and an arena to practice in.";
}

// The servers in the lobby's list that a new game can be created on. On another one, the game would be made and then nobody let in.
template <class Server>
std::vector<Server> GetServersOfVersion(const Server* pservers, int cServers, int version)
{
    std::vector<Server> servers;
    for (int i = 0; i < cServers; ++i) {
        if (GetMarkedMessageVersion(pservers[i].szLocation) == version)
            servers.push_back(pservers[i]);
    }
    return servers;
}

// What a server tells a player with another version. The standard game shows this text as it is. Ours looks for "has a newer version than
// you" and "is out-of-date" and says it in its own words (WinTrekClient::GetServerRefusalMessage), so both parts have to stay.
inline const char* GetVersionRefusal(int versionPlayer, int versionServer)
{
    return versionPlayer < versionServer
        ? "This server has a newer version than you: it runs the experimental version of Allegiance. To play here, open your Library in "
            "Steam, right-click Allegiance, choose Properties, then Betas, and pick \"experimental\"."
        : "This server is out-of-date: your game is newer. Please choose another game, or try again when the server has been updated.";
}

#endif
