#include "pch.h"
#include "scriptvalue.h"
#include "newpanels.h"
#include "scriptpopup.h"
#include "gamedetails.h"
#include "playerpings.h"

//////////////////////////////////////////////////////////////////////////////
//
// Closing from a script's own button
//
//////////////////////////////////////////////////////////////////////////////

static ITimerEventSource* GetFrameTimer()
{
    return GetWindow();
}

std::function<bool()> NextFrameCall::For(std::function<void()> fnCall)
{
    return [this, fnCall]() {
        if (!m_psink) {
            m_psink = new CallbackSink([fnCall]() {
                fnCall();
                return false;
            });
            GetFrameTimer()->AddSink(m_psink, 0.0f);
        }
        return true;
    };
}

void NextFrameCall::Forget()
{
    if (m_psink) {
        GetFrameTimer()->RemoveSink(m_psink);
        m_psink = NULL;
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Game Details
//
//////////////////////////////////////////////////////////////////////////////

TRef<IPopup> CreateNewDetailsPopup(UiEngine& uiEngine, const ZString& strOldText)
{
    TRef<ContainerList> plist = new ContainerList({});
    int cTopLines = 0;
    for (const GameDetailRow& row : ReadGameDetails(std::string((PCC)strOldText))) {
        ScriptValues values;
        values["Place"] = Plain((int)row.place);
        values["Headings above"] = Plain(row.cHeadingsAbove);
        values["Lines above"] = Plain(row.cLinesAbove);
        values["Is heading"] = Plain(row.bHeading);
        values["Label"] = Plain(row.strLabel);
        values["Value"] = Plain(row.strValue);
        values["Official"] = Plain(row.bOfficial);
        plist->InsertAtEnd(new UiObjectContainer(values));
        if (row.place == DetailPlace::Top && !row.bHeading)
            ++cTopLines;
    }

    ScriptValues map;
    map["Details"] = TypeExposer<TRef<ContainerList>>::Create(plist);
    map["Top lines"] = Plain(cTopLines);
    return NewPanelPopup::Create(uiEngine, "global/gamedetails.lua", map);
}

//////////////////////////////////////////////////////////////////////////////
//
// Player Pings
//
//////////////////////////////////////////////////////////////////////////////

static ScriptValues GetPingValues(const PlayerPing& ping, int index)
{
    ScriptValues values;
    values["Index"] = Plain(index);
    values["Name"] = Plain(ping.strName);
    values["Own"] = Plain(ping.bOwn);
    values["Ping"] = Plain(std::to_string(ping.ping) + " ms");
    values["Ping grade"] = Plain((int)GradePing(ping.ping));
    values["Loss"] = Plain(std::to_string(ping.loss) + "%");
    values["Loss grade"] = Plain((int)GradeLoss(ping.loss));
    return values;
}

TRef<IPopup> CreateNewPingsPopup(UiEngine& uiEngine)
{
    // the same players as in the old window: us and everyone who isn't a drone
    std::vector<PlayerPing> pings;
    for (ShipLinkIGC* plink = trekClient.m_pCoreIGC->GetShips()->first(); plink != NULL; plink = plink->next()) {
        PlayerInfo* pplayer = (PlayerInfo*)plink->data()->GetPrivateData();
        const bool bOwn = pplayer && pplayer == trekClient.GetPlayerInfo();
        if (!pplayer || !(bOwn || pplayer->IsHuman()))
            continue;
        unsigned int ping = 0, loss = 0;
        pplayer->GetConnectionData(&ping, &loss);
        pings.push_back(MakePlayerPing(pplayer->CharacterName(), ping, loss, bOwn));
    }
    SortPlayerPings(pings);

    TRef<ContainerList> plist = new ContainerList({});
    for (size_t i = 0; i < pings.size(); ++i)
        plist->InsertAtEnd(new UiObjectContainer(GetPingValues(pings[i], (int)i)));
    TRef<ContainerList> plistAverage = new ContainerList({}); // one item, or none without players
    if (!pings.empty())
        plistAverage->InsertAtEnd(new UiObjectContainer(GetPingValues(GetAveragePing(pings), 0)));

    ScriptValues map;
    map["Players"] = TypeExposer<TRef<ContainerList>>::Create(plist);
    map["Player count"] = Plain((int)pings.size());
    map["Average"] = TypeExposer<TRef<ContainerList>>::Create(plistAverage);
    return NewPanelPopup::Create(uiEngine, "global/playerpings.lua", map);
}

//////////////////////////////////////////////////////////////////////////////
//
// The password of a locked game
//
//////////////////////////////////////////////////////////////////////////////

class NewPasswordPopup : public NewPanelPopup
{
private:
    PasswordDialogSink*                     m_psink;
    ZString                                 m_strPassword;  // never goes to the script or a log
    TRef<SimpleModifiableValue<ZString>>    m_pstars;

    void SetPassword(const ZString& strPassword)
    {
        m_strPassword = strPassword;
        m_pstars->SetValue(ZString('*', m_strPassword.GetLength()));
    }

    void Join()
    {
        TRef<NewPasswordPopup> pthis = this;
        Close();
        m_psink->OnPassword(m_strPassword);
    }

    void Cancel()
    {
        TRef<NewPasswordPopup> pthis = this;
        Close();
        m_psink->OnCancelPassword();
    }

public:
    NewPasswordPopup(PasswordDialogSink* psink) :
        m_psink(psink),
        m_pstars(new SimpleModifiableValue<ZString>(""))
    {
    }

    bool Draw(UiEngine& uiEngine, bool bWrong)
    {
        const ScriptActions actions = {
            { "join", m_nextFrame.For([this]() { Join(); }) },
            { "cancel", m_nextFrame.For([this]() { Cancel(); }) },
        };
        ScriptValues values;
        values["Stars"] = Expose<ZString>(m_pstars);
        values["Is wrong"] = Plain(bWrong);
        return NewPanelPopup::Draw(uiEngine, "global/gamepassword.lua", actions, values);
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk == VK_ESCAPE)
            Cancel();
        else
            fForceTranslate = true; // so that OnChar gets it
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (ks.vk == VK_RETURN) {
            Join();
        } else if (ks.vk == VK_BACK) {
            if (m_strPassword.GetLength() > 0)
                SetPassword(m_strPassword.LeftOf(1));
        } else if (ks.vk >= ' ' && ks.vk != 127 && m_strPassword.GetLength() < c_cbGamePassword - 1) {
            SetPassword(m_strPassword + ZString((char)ks.vk, 1));
        }
        return true;
    }
};

TRef<IPopup> CreateNewPasswordPopup(UiEngine& uiEngine, PasswordDialogSink* psink, bool bWrong)
{
    TRef<NewPasswordPopup> ppopup = new NewPasswordPopup(psink);
    return ppopup->Draw(uiEngine, bWrong) ? (IPopup*)ppopup : NULL;
}
