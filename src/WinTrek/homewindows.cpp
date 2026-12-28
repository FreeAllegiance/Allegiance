#include "pch.h"
#include "scriptpopup.h"
#include "homewindows.h"

//////////////////////////////////////////////////////////////////////////////
//
// The servers on the local network
//
//////////////////////////////////////////////////////////////////////////////

class NewLanPopup : public NewPanelPopup
{
private:
    typedef TRef<SimpleModifiableValue<bool>> ScriptBool;

    // so that "Searching..." is on the screen before the game stands still
    static const int c_framesBeforeSearch = 5;

    LanWindowContent        m_content;
    std::vector<LanServer>  m_servers;      // in the order of the list
    std::vector<ScriptBool> m_chosen;       // for each server
    int                     m_iChosen = -1;

    TRef<ContainerList>     m_plistServers = new ContainerList({});
    ScriptBool              m_pbSearching = new SimpleModifiableValue<bool>(false);
    ScriptBool              m_pbCanJoin = new SimpleModifiableValue<bool>(false);
    std::function<bool()>   m_fnJoinSoon;   // for a click, because closing takes the script away
    FrameLoop               m_loop;
    int                     m_framesToSearch = 0;

    void Choose(int index)
    {
        m_iChosen = index;
        for (size_t i = 0; i < m_chosen.size(); ++i)
            SetIfChanged<bool>(m_chosen[i], (int)i == index);
        SetIfChanged<bool>(m_pbCanJoin, index >= 0);
    }

    void StartSearch()
    {
        SetIfChanged<bool>(m_pbSearching, true);
        if (m_framesToSearch == 0)
            m_framesToSearch = c_framesBeforeSearch;
    }

    void Search()
    {
        const bool bHadChosen = m_iChosen >= 0;
        const LanServer before = bHadChosen ? m_servers[m_iChosen] : LanServer();

        m_servers = GetShownLanServers(m_content.fnSearch());
        debugf("Home: the search on the local network has ended, servers: %d\n", (int)m_servers.size());

        m_plistServers->RemoveAll();
        m_chosen.clear();
        for (size_t i = 0; i < m_servers.size(); ++i) {
            const LanServer& server = m_servers[i];
            m_chosen.push_back(new SimpleModifiableValue<bool>(false));
            ScriptValues values;
            values["Index"] = Plain((int)i);
            values["Name"] = Plain(server.strName);
            values["Players"] = Plain(std::to_string(server.cPlayers) + "/" + std::to_string(server.cMaxPlayers));
            values["Chosen"] = Expose<bool>(m_chosen.back());
            values["Click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, i]() {
                Choose((int)i);
                return true;
            }));
            values["Double click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, i]() {
                Choose((int)i);
                return m_fnJoinSoon();
            }));
            m_plistServers->InsertAtEnd(new UiObjectContainer(values));
        }
        Choose(GetChosenLanServer(m_servers, bHadChosen ? &before : nullptr));
        SetIfChanged<bool>(m_pbSearching, false);
    }

    void OnFrame()
    {
        if (m_framesToSearch > 0 && --m_framesToSearch == 0)
            Search();
    }

    void Join()
    {
        if (m_iChosen < 0)
            return;
        const LanServer server = m_servers[m_iChosen];
        TRef<NewLanPopup> pthis = this;
        Close();
        m_content.fnJoin(server);
    }

public:
    NewLanPopup(const LanWindowContent& content) :
        m_content(content)
    {
        m_fnJoinSoon = m_nextFrame.For([this]() { Join(); });
    }

    bool Draw(UiEngine& uiEngine)
    {
        const ScriptActions actions = {
            { "join", m_fnJoinSoon },
            { "cancel", m_nextFrame.For([this]() { Close(); }) },
            { "search", [this]() { StartSearch(); return true; } },
        };
        ScriptValues values;
        values["Servers"] = TypeExposer<TRef<ContainerList>>::Create(m_plistServers);
        values["Searching"] = Expose<bool>(m_pbSearching);
        values["Can join"] = Expose<bool>(m_pbCanJoin);
        values["time"] = NumberExposer::Create(GetWindow()->GetTime());
        StartSearch();
        return NewPanelPopup::Draw(uiEngine, "menuintroscreen/lan_servers.lua", actions, values);
    }

    //
    // IPopup methods
    //

    void SetContainer(IPopupContainer* pcontainer) override
    {
        NewPanelPopup::SetContainer(pcontainer);
        m_loop.Start([this]() { OnFrame(); });
    }

    void OnClose() override
    {
        m_loop.Stop();
        NewPanelPopup::OnClose();
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk == VK_ESCAPE)
            Close();
        else
            fForceTranslate = true; // Enter comes to OnChar, or else the sign-in window would get its letter
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (ks.vk == VK_RETURN)
            Join();
        return true;
    }
};

TRef<IPopup> CreateNewLanPopup(UiEngine& uiEngine, const LanWindowContent& content)
{
    TRef<NewLanPopup> ppopup = new NewLanPopup(content);
    return ppopup->Draw(uiEngine) ? (IPopup*)ppopup : NULL;
}

//////////////////////////////////////////////////////////////////////////////
//
// Signing in
//
//////////////////////////////////////////////////////////////////////////////

class NewLogonPopup : public NewPanelPopup
{
private:
    enum Field { fieldName = 1, fieldPassword = 2 }; // sign_in.lua knows the numbers

    TRef<LogonSite>     m_psite;
    bool                m_bHasPassword;     // not on the local network
    std::string         m_strName;
    std::string         m_strPassword;      // never goes to the script or a log
    size_t              m_maxName;

    ScriptValues        m_values;
    ScriptText          m_pstrName = MakeText(m_values, "Name");
    ScriptText          m_pstrStars = MakeText(m_values, "Stars");
    ScriptNumber        m_pfocus = MakeNumber(m_values, "Focus", fieldName);
    TRef<SimpleModifiableValue<bool>> m_pbCanLogOn = new SimpleModifiableValue<bool>(false);
    TRef<SimpleModifiableValue<bool>> m_pbSavePassword;

    void ShowTyped()
    {
        SetText(m_pstrName, m_strName);
        SetText(m_pstrStars, std::string(m_strPassword.size(), '*'));
        SetIfChanged<bool>(m_pbCanLogOn, CanSignInAs(m_strName));
    }

    bool SetFocus(Field field)
    {
        SetNumber(m_pfocus, (float)(m_bHasPassword ? field : fieldName));
        return true;
    }

    bool OpenCDKeyPopup()
    {
        GetWindow()->GetPopupContainer()->OpenPopup(CreateCDKeyPopup(), false);
        return true;
    }

    void LogOn()
    {
        if (g_bAskForCDKey && trekClient.GetCDKey().IsEmpty()) {
            OpenCDKeyPopup();
            m_nextFrame.Forget(); // this window stays, so its buttons have to work again
            return;
        }
        if (!CanSignInAs(m_strName)) {
            m_nextFrame.Forget();
            return;
        }
        TRef<NewLogonPopup> pthis = this;
        Close();
        m_psite->OnLogon(m_strName.c_str(), m_strPassword.c_str(), m_pbSavePassword->GetValue());
    }

    void Cancel()
    {
        TRef<NewLogonPopup> pthis = this;
        m_psite->OnAbort();
        Close();
    }

public:
    NewLogonPopup(LogonSite* psite, bool bHasPassword, const std::string& strName, const std::string& strPassword, bool bSavePassword, size_t maxName) :
        m_psite(psite),
        m_bHasPassword(bHasPassword),
        m_strName(strName),
        m_strPassword(bHasPassword ? strPassword : ""),
        m_maxName(maxName),
        m_pbSavePassword(new SimpleModifiableValue<bool>(bHasPassword && bSavePassword))
    {
        ShowTyped();
        SetFocus(m_strName.empty() ? fieldName : fieldPassword);
    }

    bool Draw(UiEngine& uiEngine, const std::string& strPrompt, const std::string& strNameLabel)
    {
        const ScriptActions actions = {
            { "log on", m_nextFrame.For([this]() { LogOn(); }) },
            { "cancel", m_nextFrame.For([this]() { Cancel(); }) },
            { "type name", [this]() { return SetFocus(fieldName); } },
            { "type password", [this]() { return SetFocus(fieldPassword); } },
            { "save password", [this]() { m_pbSavePassword->SetValue(!m_pbSavePassword->GetValue()); return true; } },
            { "sign up", []() { GetWindow()->ShowWebPage("http://asgs.alleg.net/"); return true; } },
            { "cd key", [this]() { return OpenCDKeyPopup(); } },
        };
        m_values["Prompt"] = Plain(strPrompt);
        m_values["Name label"] = Plain(strNameLabel);
        m_values["Has password"] = Plain(m_bHasPassword);
        m_values["Can log on"] = Expose<bool>(m_pbCanLogOn);
        m_values["Saves password"] = Expose<bool>(m_pbSavePassword);
        return NewPanelPopup::Draw(uiEngine, "menuintroscreen/sign_in.lua", actions, m_values);
    }

    //
    // IPopup methods
    //

    void SetContainer(IPopupContainer* pcontainer) override
    {
        NewPanelPopup::SetContainer(pcontainer);

        // as the classic window: the game was started to go on at once
        if (g_bQuickstart || g_bReloaded) {
            g_bReloaded = false;
            m_nextFrame.For([this]() { LogOn(); })();
        }
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk == VK_ESCAPE) {
            Cancel();
            return true;
        }
        if (ks.bDown && ks.vk == VK_TAB)
            SetFocus(m_pfocus->GetValue() == fieldName ? fieldPassword : fieldName);
        fForceTranslate = true; // so that OnChar gets it
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (ks.vk == VK_RETURN) {
            LogOn();
            return true;
        }
        if (m_pfocus->GetValue() == fieldPassword)
            m_strPassword = GetTypedText(m_strPassword, ks.vk, c_cbName - 1); // what the lobby screen has room for
        else
            m_strName = GetTypedText(m_strName, ks.vk, m_maxName);
        ShowTyped();
        return true;
    }
};

TRef<IPopup> CreateNewLogonPopup(UiEngine& uiEngine, LogonSite* psite, LogonType lt, const std::string& strPrompt, const std::string& strName,
    const std::string& strPassword, bool bSavePassword)
{
    const bool bHasPassword = lt != LogonLAN;
    const bool bPassport = bHasPassword && trekClient.GetCfgInfo().bUsePassport;
    TRef<NewLogonPopup> ppopup = new NewLogonPopup(psite, bHasPassword, strName, strPassword, bSavePassword, bPassport ? c_cbPassportName - 1 : c_cbName - 1);
    return ppopup->Draw(uiEngine, strPrompt, !bHasPassword ? "Callsign" : bPassport ? "Passport ID" : "Zone ID") ? (IPopup*)ppopup : NULL;
}

//////////////////////////////////////////////////////////////////////////////
//
// A CD key
//
//////////////////////////////////////////////////////////////////////////////

class NewCDKeyPopup : public NewPanelPopup
{
private:
    std::string     m_strKey;
    ScriptValues    m_values;
    ScriptText      m_pstrKey = MakeText(m_values, "Key");
    ScriptNumber    m_pfocus = MakeNumber(m_values, "Focus", 1); // the only field
    TRef<SimpleModifiableValue<bool>> m_pbCanSave = new SimpleModifiableValue<bool>(false);

    void Show()
    {
        SetText(m_pstrKey, m_strKey);
        SetIfChanged<bool>(m_pbCanSave, !m_strKey.empty());
    }

    void Save()
    {
        if (m_strKey.empty()) {
            m_nextFrame.Forget(); // this window stays, so its buttons have to work again
            return;
        }
        trekClient.SetCDKey(m_strKey.c_str());
        Close();
    }

public:
    NewCDKeyPopup() :
        m_strKey(GetCDKeyText((PCC)trekClient.GetCDKey()))
    {
        Show();
    }

    bool Draw(UiEngine& uiEngine)
    {
        const ScriptActions actions = {
            { "save", m_nextFrame.For([this]() { Save(); }) },
            { "cancel", m_nextFrame.For([this]() { Close(); }) },
            { "type", []() { return true; } },
        };
        m_values["Can save"] = Expose<bool>(m_pbCanSave);
        return NewPanelPopup::Draw(uiEngine, "menuintroscreen/cd_key.lua", actions, m_values);
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk == VK_ESCAPE)
            Close();
        else
            fForceTranslate = true; // Enter comes to OnChar, or else the sign-in window would get its letter
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (ks.vk == VK_RETURN) {
            Save();
            return true;
        }
        m_strKey = GetCDKeyText(GetTypedText(m_strKey, ks.vk, c_cbCDKey - 1));
        Show();
        return true;
    }
};

TRef<IPopup> CreateNewCDKeyPopup(UiEngine& uiEngine)
{
    TRef<NewCDKeyPopup> ppopup = new NewCDKeyPopup();
    return ppopup->Draw(uiEngine) ? (IPopup*)ppopup : NULL;
}

//////////////////////////////////////////////////////////////////////////////
//
// An update
//
//////////////////////////////////////////////////////////////////////////////

class NewUpdatePopup : public NewPanelPopup
{
private:
    TRef<IPopup>    m_pclassic;

public:
    NewUpdatePopup(IPopup* pclassic) :
        m_pclassic(pclassic)
    {
    }

    bool Draw(UiEngine& uiEngine, const ScriptValues& values, const std::function<void()>& fnStop)
    {
        const ScriptActions actions = {
            { "stop", m_nextFrame.For([this, fnStop]() {
                TRef<NewUpdatePopup> pthis = this;
                fnStop();
                m_nextFrame.Forget(); // this window stays under the message that the update has stopped
            }) },
        };
        return NewPanelPopup::Draw(uiEngine, "menuintroscreen/update.lua", actions, values);
    }

    // only its button stops an update, as in the classic window
    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        return true;
    }
};

TRef<IPopup> CreateNewUpdatePopup(UiEngine& uiEngine, IPopup* pclassic, const ScriptValues& values, const std::function<void()>& fnStop)
{
    TRef<NewUpdatePopup> ppopup = new NewUpdatePopup(pclassic);
    return ppopup->Draw(uiEngine, values, fnStop) ? (IPopup*)ppopup : NULL;
}
