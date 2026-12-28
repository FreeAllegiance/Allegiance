#pragma once

// The file that names our own lobby, in the Artwork folder. Our game server reads the same file.
const char* const c_szLobbyFile = "helium-lobby.txt";

// Where the game reads the lobby's address: Online.ConfigFile from config.json if it is set, and otherwise
// our own file. The older setting CfgFile isn't used: every Steam install has it in the registry, with the address of the public
// lobby, whose servers and players have another network version than ours.
inline std::string GetLobbyConfigPath()
{
    const std::string strChosen = GetConfiguration()->GetStringValue("Online.ConfigFile", "");
    if (!strChosen.empty())
        return strChosen;

    // Windows looks for a file without a whole path in its own folder
    const std::string strFile = std::string(UTL::artworkPath()) + c_szLobbyFile;
    char szPath[MAX_PATH];
    const DWORD cch = ::GetFullPathNameA(strFile.c_str(), sizeof(szPath), szPath, NULL);
    return cch > 0 && cch < sizeof(szPath) ? std::string(szPath, cch) : strFile;
}
