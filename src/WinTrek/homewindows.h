#ifndef _homewindows_h_
#define _homewindows_h_

//////////////////////////////////////////////////////////////////////////////
//
// Windows that open from the newer home screen: the servers on the local
// network, signing in, a CD key, and an update. Their layouts are
// lan_servers.lua, sign_in.lua, cd_key.lua and update.lua in
// Artwork/menuintroscreen, and their rules are in src/Inc/homerules.h.
// Each is null if the script failed. Then the classic window shows, and
// lua.log says why.
//
//////////////////////////////////////////////////////////////////////////////

#include "homerules.h"
#include "scriptpopup.h"

struct LanWindowContent
{
    std::function<std::vector<LanServer>()> fnSearch;   // the game stands still until it has its answers
    std::function<void(const LanServer& server)> fnJoin; // when the window has closed
};

TRef<IPopup> CreateNewLanPopup(UiEngine& uiEngine, const LanWindowContent& content);

// Works as the classic one in logon.cpp. The script only gets a star for each letter of the password, and nothing here may log it.
TRef<IPopup> CreateNewLogonPopup(UiEngine& uiEngine, LogonSite* psite, LogonType lt, const std::string& strPrompt, const std::string& strName,
    const std::string& strPassword, bool bSavePassword);

TRef<IPopup> CreateNewCDKeyPopup(UiEngine& uiEngine);

// Shows the values of the classic update window, which still gets the news of the update. This one keeps it alive.
TRef<IPopup> CreateNewUpdatePopup(UiEngine& uiEngine, IPopup* pclassic, const ScriptValues& values, const std::function<void()>& fnStop);

#endif
