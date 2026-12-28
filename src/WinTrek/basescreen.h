#ifndef _basescreen_h_
#define _basescreen_h_

#include "valuetransform.h"
#include "chatpanel.h"
#include "teleportpanel.h"
#include "investpanel.h"
#include "teamspanel.h"
#include "sectormappanel.h"
#include "livewindow.h"
#include "windowframe.h"

//////////////////////////////////////////////////////////////////////////////
//
// The newer screens at base, shown while Ui.UseOldBaseUi is false. Their
// layouts are the scripts in Artwork/menubase.
//
//////////////////////////////////////////////////////////////////////////////

// "$1,234,567"
ZString FormatMoney(Money money);

// The cash brought home at the last docking, and the loot setting beside it.
struct HangarLoot {
    Money   total = 0;              // 0 for nothing since the last launch
    int     rgcFrom[c_cCashSources] = {};
    Money   rgAmountFrom[c_cCashSources] = {};
    bool    bMine = false;          // we have it, and not our commander
    bool    bToCommander = true;    // what the setting says, which is about the next docking
    bool    bCommander = false;     // we are the commander, so it is ours either way
    bool    bShowSetting = true;
};

// What the new hangar and loadout both show. An empty text hides its line or panel, except for the ones that are always there.
struct BaseStatusInfo {
    ZString strBase;            // "Alpha Station in Sol"
    float   fShields = 1.0f;    // of the base, from 0 to 1
    float   fHull = 1.0f;
    ZString strShip;            // the hull we fly or are aboard
    bool    bLargeShip = false;
    ZString strKillBonus;
    ZString strNewOrder;        // waiting for an answer
    ZString strOrders = "None";
    ZString strAboard;          // "You are in a turret", "You are an observer"
    ZString strAboardWhom;
    ZString strLaunch = "Launch";
    ZString strShipCount;
    ZString strMoney = "$0";
};

// Reads it from the game
void ReadBaseStatus(BaseStatusInfo& info);

// What the new hangar shows
struct HangarInfo : BaseStatusInfo {
    bool    bCanInvest = true;
    ZString strWaitingRoom;
    ZString strCountdown;
    bool    bCanStartMatch = false;
    bool    bLaunchOpen = true;
    bool    bHasBriefing = false; // a button opens it
    HangarLoot loot;
    ChatPanelInfo chat;
    TeleportPanelInfo teleport; // takes the place of the buttons while it is open
    InvestPanelInfo invest;     // the same
    TeamsPanelInfo teams;       // the same
    bool bSetupOpen = false;    // the same, but setupscreen.cpp draws it, over this
    SectorMapInfo map;          // takes the place of the ship while it is open
    LiveBaseInfo live;          // the same hangar with the sector outside behind it
    bool bShipRoom = false;
    TRef<LiveWindow> pliveWindow; // or in the ship's place, or null. Only read when the layout is made
    std::string strButtonLook;  // "hover" or "pressed", only for previews and only read by Create
    std::vector<bool> chatPages; // scrolls the chat, true for a page up, only for previews and only done by Create
};

// The new hangar's layout, or that of the live base. It knows nothing of the game, so the previews in introscreen.cpp use it too.
class HangarLayout : public IObject {
private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    Changeable<ZString> m_pstrBase, m_pstrShip, m_pstrKillBonus, m_pstrNewOrder, m_pstrOrders, m_pstrAboard, m_pstrAboardWhom,
        m_pstrLaunch, m_pstrShipCount, m_pstrMoney, m_pstrWaitingRoom, m_pstrCountdown;
    Changeable<float>   m_pfShields, m_pfHull;
    Changeable<bool>    m_pbLargeShip, m_pbCanInvest, m_pbCanStartMatch, m_pbLaunchOpen, m_pbHasBriefing;
    static const int    c_cLootRows = c_cCashSources;
    Changeable<ZString> m_pstrLootTotal, m_pstrLootOwner;
    Changeable<ZString> m_rgpstrLootFrom[c_cLootRows], m_rgpstrLootAmount[c_cLootRows]; // the empty ones are last
    Changeable<bool>    m_pbCanInvestLoot, m_pbLootToCommander, m_pbLootIsCommander, m_pbShowLootSetting;
    TRef<ChatPanel>     m_pchat;
    TRef<WindowFrame>   m_pframeChat;    // the player can move the chat of the live base. Null in the other hangar, which has a place for everything
    TRef<WindowFrame>   m_pframeMove;
    TRef<WindowFrame>   m_pframeTeams, m_pframeInvest;
    Changeable<bool>    m_pbBigTeams, m_pbBigInvest;
    Changeable<float>   m_pfChatRows;
    TRef<TeleportPanel> m_pteleport;
    TRef<InvestPanel>   m_pinvest;
    TRef<TeamsPanel>    m_pteams;
    Changeable<bool>    m_pbSetupOpen;
    TRef<SectorMapPanel> m_pmap;
    TRef<LiveBasePanel> m_plive;
    Changeable<bool>    m_pbShipRoom, m_pbRoomView;
    Changeable<bool>    m_pbEditing, m_pbEditorLaunch;
    std::shared_ptr<bool> m_editorReady;
    TRef<RectValue>     m_prectMap;
    TRef<DockedMap>     m_pdockedMap;
    TRef<Image>         m_pimage;

    HangarLayout(const HangarInfo& info, const TeleportPanel::RowClicked& fnTeleportRow, const SectorMapPanel::Handler& fnMap,
        const InvestPanel::Handler& fnInvest, const TeamsPanel::RowClicked& fnTeamsRow, const LiveBasePanel::ShipClicked& fnShip);
    void SetLoot(const HangarInfo& info);
    void SetMap(const HangarInfo& info);

public:
    typedef std::map<std::string, std::function<bool()>> Actions;

    // The names of the actions that the script needs.
    static const std::vector<std::string>& GetActionNames();

    // Logs how long the script takes. Null if it failed, and then lua.log says why.
    static TRef<HangarLayout> Create(UiEngine& uiEngine, const HangarInfo& info, const Actions& actions,
        const TeleportPanel::RowClicked& fnTeleportRow = nullptr, const SectorMapPanel::Handler& fnMap = nullptr,
        const InvestPanel::Handler& fnInvest = nullptr, const TeamsPanel::RowClicked& fnTeamsRow = nullptr,
        const LiveBasePanel::ShipClicked& fnShip = nullptr);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const HangarInfo& info);
    void SetSector(IclusterIGC* pcluster);
    bool SupportsEditor() const { return m_editorReady && *m_editorReady; }
    void SetEditor(bool editing, bool canLaunch);
    int GetPreviewHull() const { return m_plive->GetPreviewHull(); }

    ChatPanel* GetChat() { return m_pchat; }
    Image* GetImage() { return m_pimage; }
};

// How much larger than its design a new screen at base is drawn in this window. The scripts work it out the same way.
float GetNewBaseScale(const Rect& rect);
Rect GetEditorMenu(const WinPoint& size);
Rect GetEditorShip(const WinPoint& size);

#endif
