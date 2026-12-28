#include "pch.h"
#include "trekctrls.h"
#include "screen.h"
#include "indicator.h"
#include "console.h"
#include "scriptvalue.h"
#include "basescreen.h"
#include "loadoutscreen.h"
#include <shipeditor.h>
#include <shipcount.h>
#include <startrules.h>
#include "teleportpane.h"
#include <movebasecard.h>
#include <basewindows.h>
#include <teamwindow.h>
#include <investwindow.h>
#include <ringpick.h>
#include <shiproom.h>
#include "hudgrounds.h"
#include "moneytext.h"
#include "doorbuttons.h"
#include "gamefeatures.h"
#include "training.h"

#include <chrono>

//////////////////////////////////////////////////////////////////////////////
//
// HangarLayout
//
//////////////////////////////////////////////////////////////////////////////

float GetNewBaseScale(const Rect& rect)
{
    const float width = rect.XSize();
    const float height = rect.YSize();
    if (width <= 0 || height <= 0)
        return 1.0f;
    const float widthDesign = width / height < 1.5f ? 1024.0f : 1366.0f;
    return std::min(width / widthDesign, height / 768.0f);
}

static Rect GetShipRoomRect(const WinPoint& size, ShipRoomBox ShipRoom::*part)
{
    const Rect screen(0, 0, (float)size.X(), (float)size.Y());
    const float scale = GetNewBaseScale(screen);
    const bool narrow = screen.XSize() < screen.YSize() * 1.5f;
    auto units = [scale](float pixels, int least) {
        const float value = pixels / scale;
        return fabsf(value - (float)least) < 0.001f ? least : (int)floorf(value);
    };
    const ShipRoom room = GetShipRoom(units(screen.XSize(), narrow ? 1024 : 1366), units(screen.YSize(), 768), narrow);
    const ShipRoomBox box = room.*part;
    auto px = [scale](int edge) { return floorf(scale * (float)edge + 0.5f); };
    return Rect(px(box.x), px(box.y), px(box.x + box.w), px(box.y + box.h));
}

Rect GetEditorMenu(const WinPoint& size)
{
    return GetShipRoomRect(size, &ShipRoom::menu);
}

Rect GetEditorShip(const WinPoint& size)
{
    const Rect menu = GetEditorMenu(size);
    const Rect screen(0, 0, (float)size.X(), (float)size.Y());
    const float scale = GetNewBaseScale(screen);
    const bool narrow = screen.XSize() < screen.YSize() * 1.5f;
    auto px = [scale](int edge) { return floorf(scale * (float)edge + 0.5f); };
    const float inset = px(narrow ? 158 : 210);
    return Rect(menu.XMin() + inset, menu.YMin() + px(36), menu.XMax() - inset, menu.YMax() - px(258));
}

ZString FormatMoney(Money money)
{
    return ZString(GetMoneyText(money).c_str());
}

static BaseWindow GetBaseWindow(const HangarInfo& info)
{
    return LargeBaseWindow(info.live.bShow, info.bSetupOpen, info.teleport.bOpen,
        info.teams.bOpen, info.teams.bLarge, info.invest.bOpen, info.invest.bLarge);
}

HangarLayout::HangarLayout(const HangarInfo& info, const TeleportPanel::RowClicked& fnTeleportRow,
    const SectorMapPanel::Handler& fnMap, const InvestPanel::Handler& fnInvest, const TeamsPanel::RowClicked& fnTeamsRow,
    const LiveBasePanel::ShipClicked& fnShip) :
    m_pstrBase(new SimpleModifiableValue<ZString>(info.strBase)),
    m_pstrShip(new SimpleModifiableValue<ZString>(info.strShip)),
    m_pstrKillBonus(new SimpleModifiableValue<ZString>(info.strKillBonus)),
    m_pstrNewOrder(new SimpleModifiableValue<ZString>(info.strNewOrder)),
    m_pstrOrders(new SimpleModifiableValue<ZString>(info.strOrders)),
    m_pstrAboard(new SimpleModifiableValue<ZString>(info.strAboard)),
    m_pstrAboardWhom(new SimpleModifiableValue<ZString>(info.strAboardWhom)),
    m_pstrLaunch(new SimpleModifiableValue<ZString>(info.strLaunch)),
    m_pstrShipCount(new SimpleModifiableValue<ZString>(info.strShipCount)),
    m_pstrMoney(new SimpleModifiableValue<ZString>(info.strMoney)),
    m_pstrWaitingRoom(new SimpleModifiableValue<ZString>(info.strWaitingRoom)),
    m_pstrCountdown(new SimpleModifiableValue<ZString>(info.strCountdown)),
    m_pfShields(new SimpleModifiableValue<float>(info.fShields)),
    m_pfHull(new SimpleModifiableValue<float>(info.fHull)),
    m_pbLargeShip(new SimpleModifiableValue<bool>(info.bLargeShip)),
    m_pbCanInvest(new SimpleModifiableValue<bool>(info.bCanInvest)),
    m_pbCanStartMatch(new SimpleModifiableValue<bool>(info.bCanStartMatch)),
    m_pbLaunchOpen(new SimpleModifiableValue<bool>(info.bLaunchOpen)),
    m_pbHasBriefing(new SimpleModifiableValue<bool>(info.bHasBriefing)),
    m_pstrLootTotal(new SimpleModifiableValue<ZString>("")),
    m_pstrLootOwner(new SimpleModifiableValue<ZString>("")),
    m_pbCanInvestLoot(new SimpleModifiableValue<bool>(false)),
    m_pbLootToCommander(new SimpleModifiableValue<bool>(true)),
    m_pbLootIsCommander(new SimpleModifiableValue<bool>(false)),
    m_pbShowLootSetting(new SimpleModifiableValue<bool>(true)),
    m_pchat(new ChatPanel(info.chat)),
    m_pframeChat(info.live.bShow ? new WindowFrame("chat", "Chat", HudScreen::Hangar, HudPart::Corner::Lines) : nullptr),
    m_pframeMove(info.live.bShow && c_bMoveWindow ? new WindowFrame("teleport", "Move to another base", HudScreen::Hangar, HudPart::Corner::All) : nullptr),
    m_pframeTeams(info.live.bShow && c_bBaseWindows && c_bLargeTeams ? new WindowFrame("teams", "Teams", HudScreen::Hangar, HudPart::Corner::All) : nullptr),
    m_pframeInvest(info.live.bShow && c_bBaseWindows && c_bLargeInvest ? new WindowFrame("investments", "Investments", HudScreen::Hangar, HudPart::Corner::All) : nullptr),
    m_pfChatRows(new SimpleModifiableValue<float>((float)GetWindow()->GetChatLines())),
    m_pteleport(new TeleportPanel(info.teleport, fnTeleportRow)),
    m_pinvest(new InvestPanel(info.invest, fnInvest)),
    m_pteams(new TeamsPanel(info.teams, fnTeamsRow)),
    m_pbSetupOpen(new SimpleModifiableValue<bool>(info.bSetupOpen)),
    m_pmap(new SectorMapPanel(info.map, fnMap)),
    m_plive(new LiveBasePanel(info.live, fnShip))
{
    for (int i = 0; i < c_cLootRows; ++i) {
        m_rgpstrLootFrom[i] = new SimpleModifiableValue<ZString>("");
        m_rgpstrLootAmount[i] = new SimpleModifiableValue<ZString>("");
    }
    const BaseWindow active = GetBaseWindow(info);
    if (m_pframeTeams)
        m_pbBigTeams = new SimpleModifiableValue<bool>(BaseWindowShown(active, true));
    if (m_pframeInvest)
        m_pbBigInvest = new SimpleModifiableValue<bool>(BaseWindowShown(active, false));
    SetLoot(info);
}

void HangarLayout::SetLoot(const HangarInfo& info)
{
    const HangarLoot& loot = info.loot;
    static const struct {
        CashSource  source;
        const char* szOne;
        const char* szMore;
    } c_rows[c_cLootRows] = {
        { c_csMiner, "miner box", "miner boxes" },
        { c_csPilot, "pilot drop", "pilot drops" },
        { c_csMap, "cash box", "cash boxes" },
    };

    int iRow = 0;
    for (const auto& row : c_rows) {
        const int count = loot.rgcFrom[row.source];
        if (count <= 0)
            continue;
        SetIfChanged<ZString>(m_rgpstrLootFrom[iRow], ZString(count) + " " + (count == 1 ? row.szOne : row.szMore));
        SetIfChanged<ZString>(m_rgpstrLootAmount[iRow], FormatMoney(loot.rgAmountFrom[row.source]));
        ++iRow;
    }
    for (; iRow < c_cLootRows; ++iRow) {
        SetIfChanged<ZString>(m_rgpstrLootFrom[iRow], "");
        SetIfChanged<ZString>(m_rgpstrLootAmount[iRow], "");
    }

    SetIfChanged<ZString>(m_pstrLootTotal, FormatMoney(loot.total));
    SetIfChanged<ZString>(m_pstrLootOwner, GetLootOwnerText(loot.total != 0, loot.bMine, loot.bCommander));
    SetIfChanged<bool>(m_pbCanInvestLoot, loot.total > 0 && loot.bMine && info.bCanInvest);
    SetIfChanged<bool>(m_pbLootToCommander, loot.bToCommander);
    SetIfChanged<bool>(m_pbLootIsCommander, loot.bCommander);
    SetIfChanged<bool>(m_pbShowLootSetting, loot.bShowSetting);
}

void HangarLayout::SetMap(const HangarInfo& info)
{
    // the numbers that hangar.lua and livebase.lua give SectorMap.create. In the live base the investments and the teams are small
    const bool bSmall = info.live.bShow && !info.teleport.bOpen && !info.bSetupOpen;
    const bool bPanel = info.invest.bOpen || info.teams.bOpen || info.bShipRoom;
    m_pmap->SetInfo(info.map, bPanel && bSmall ? 2 : bPanel || info.teleport.bOpen || info.bSetupOpen ? 1 : 0);
}

const std::vector<std::string>& HangarLayout::GetActionNames()
{
    static const std::vector<std::string> names = []() {
        std::vector<std::string> names = {
        "launch", "open.loadout", "open.invest", "open.command", "open.teleport", "open.teams", "open.help", "open.exit", "start.match", "open.setup", "open.briefing", "open.classic", "chat.type",
        "loot.invest", "loot.give", "loot.keep",
        "teleport.go", "teleport.close", "teleport.sort.name", "teleport.sort.ship", "teleport.sort.sector", "teleport.sort.turrets",
        "live.show", "live.hangar", "live.menu", "live.back", "live.warning", "live.launch.1", "live.launch.2", "live.whole", "live.probe", "live.follow", "live.free", "live.ships",
        "live.full",
        };
        for (int i = 0; i <= c_maxLaunchSlots; ++i)
            names.push_back("door." + std::to_string(i));
        const std::vector<std::string> orders = LiveBasePanel::GetOrderActionNames();
        names.insert(names.end(), orders.begin(), orders.end());
        for (const std::vector<std::string>* pmore : { &InvestPanel::GetActionNames(), &TeamsPanel::GetActionNames() })
            names.insert(names.end(), pmore->begin(), pmore->end());
        return names;
    }();
    return names;
}

TRef<HangarLayout> HangarLayout::Create(UiEngine& uiEngine, const HangarInfo& info, const Actions& actions,
    const TeleportPanel::RowClicked& fnTeleportRow, const SectorMapPanel::Handler& fnMap, const InvestPanel::Handler& fnInvest,
    const TeamsPanel::RowClicked& fnTeamsRow, const LiveBasePanel::ShipClicked& fnShip)
{
    const char* szScript = info.live.bShow ? "menubase/livebase.lua"
        : info.live.bCanOpen ? "menubase/livebase_hangar.lua" // the hangar with one button more
        : info.pliveWindow ? "menubase/livewindow_hangar.lua"
        : "menubase/hangar.lua";
    TRef<HangarLayout> playout = new HangarLayout(info, fnTeleportRow, fnMap, fnInvest, fnTeamsRow, fnShip);

    std::map<std::string, std::shared_ptr<Exposer>> map;
    if (info.live.bShow)
        AddHudGroundsTo(map);
    map["Base"] = Expose<ZString>(playout->m_pstrBase);
    map["Shields"] = Expose<float>(playout->m_pfShields);
    map["Hull"] = Expose<float>(playout->m_pfHull);
    map["Ship"] = Expose<ZString>(playout->m_pstrShip);
    map["Large ship"] = Expose<bool>(playout->m_pbLargeShip);
    map["Kill bonus"] = Expose<ZString>(playout->m_pstrKillBonus);
    map["New order"] = Expose<ZString>(playout->m_pstrNewOrder);
    map["Orders"] = Expose<ZString>(playout->m_pstrOrders);
    map["Aboard"] = Expose<ZString>(playout->m_pstrAboard);
    map["Aboard whom"] = Expose<ZString>(playout->m_pstrAboardWhom);
    map["Launch"] = Expose<ZString>(playout->m_pstrLaunch);
    map["Money"] = Expose<ZString>(playout->m_pstrMoney);
    map["Can invest"] = Expose<bool>(playout->m_pbCanInvest);
    map["Waiting room"] = Expose<ZString>(playout->m_pstrWaitingRoom);
    map["Countdown"] = Expose<ZString>(playout->m_pstrCountdown);
    map["Can start match"] = Expose<bool>(playout->m_pbCanStartMatch);
    map["Ship count line"] = Expose<ZString>(playout->m_pstrShipCount);
    map["Launch open"] = Expose<bool>(playout->m_pbLaunchOpen);
    map["Has briefing"] = Expose<bool>(playout->m_pbHasBriefing);
    map["Setup open"] = Expose<bool>(playout->m_pbSetupOpen);
    map["Loot total"] = Expose<ZString>(playout->m_pstrLootTotal);
    for (int i = 0; i < c_cLootRows; ++i) {
        const std::string strNumber = std::to_string(i + 1);
        map["Loot from " + strNumber] = Expose<ZString>(playout->m_rgpstrLootFrom[i]);
        map["Loot amount " + strNumber] = Expose<ZString>(playout->m_rgpstrLootAmount[i]);
    }
    map["Loot owner"] = Expose<ZString>(playout->m_pstrLootOwner);
    map["Can invest loot"] = Expose<bool>(playout->m_pbCanInvestLoot);
    map["Loot to commander"] = Expose<bool>(playout->m_pbLootToCommander);
    map["Loot is commander"] = Expose<bool>(playout->m_pbLootIsCommander);
    map["Show loot setting"] = Expose<bool>(playout->m_pbShowLootSetting);
    playout->m_pchat->AddTo(map);
    if (playout->m_pframeChat) {
        map["Chat rows"] = Expose<float>(playout->m_pfChatRows);
        playout->m_pframeChat->AddTo(map);
        playout->m_pframeChat->AddBarTo(map);
    }
    // Each window gets its own Part names. Chat keeps the plain names and Bar of.
    auto addFrame = [&map](WindowFrame* frame, const char* prefix, const char* bar) {
        std::map<std::string, std::shared_ptr<Exposer>> values;
        frame->AddTo(values);
        frame->AddBarTo(values);
        for (const auto& entry : values) {
            if (entry.first.find("Part ") == 0)
                map[prefix + entry.first] = entry.second;
            else if (entry.first.find(bar) == 0)
                map[entry.first] = entry.second;
        }
    };
    if (playout->m_pframeMove)
        addFrame(playout->m_pframeMove, "Move ", "teleport bar ");
    if (playout->m_pframeTeams) {
        map["Base big teams"] = Expose<bool>(playout->m_pbBigTeams);
        addFrame(playout->m_pframeTeams, "Team ", "teams bar ");
    }
    if (playout->m_pframeInvest) {
        map["Base big investments"] = Expose<bool>(playout->m_pbBigInvest);
        addFrame(playout->m_pframeInvest, "Invest ", "investments bar ");
    }
    playout->m_pteleport->AddTo(map);
    playout->m_pinvest->AddTo(map);
    playout->m_pteams->AddTo(map);
    playout->m_pmap->AddTo(map);
    playout->m_plive->AddTo(map);
    if (c_bShipRoom && info.live.bShow && fnShip) {
        playout->m_pbShipRoom = new SimpleModifiableValue<bool>(info.bShipRoom);
        playout->m_pbRoomView = new SimpleModifiableValue<bool>(false);
        map["Ship room"] = Expose<bool>(playout->m_pbShipRoom);
        map["Room view"] = Expose<bool>(playout->m_pbRoomView);
        auto addBox = [&map](const std::string& name, ShipRoomBox ShipRoom::*part) {
            TRef<RectValue> rect = new TransformedValue<Rect, WinPoint>([part](WinPoint size) {
                return GetShipRoomRect(size, part);
            }, GetEngine()->GetResolutionSizeModifiable());
            map[name + " left"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMin(rect));
            map[name + " top"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMin(rect));
            map[name + " right"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMax(rect));
            map[name + " bottom"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMax(rect));
            return rect;
        };
        if (c_bShipEditor) {
            auto ready = std::make_shared<bool>(false);
            playout->m_editorReady = ready;
            playout->m_pbEditing = new SimpleModifiableValue<bool>(false);
            playout->m_pbEditorLaunch = new SimpleModifiableValue<bool>(true);
            map["Editing ship"] = Expose<bool>(playout->m_pbEditing);
            map["Editor launch"] = Expose<bool>(playout->m_pbEditorLaunch);
            typedef std::function<bool()> SupportFunction;
            map["Editor room ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([ready]() {
                *ready = true;
                return true;
            }));
        }
        addBox("Room menu", &ShipRoom::menu);
        playout->m_prectMap = addBox("Room map", &ShipRoom::map);
        addBox("Room launch", &ShipRoom::launch);
    }
    if (info.pliveWindow)
        info.pliveWindow->AddTo(map);
    map["Buttons start look"] = TypeExposer<std::string>::Create(info.strButtonLook);

    const auto start = std::chrono::steady_clock::now();
    playout->m_pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, map));
    // the part of the script that builds the layout for this window only runs now
    playout->m_pimage->Update();
    const bool bEmpty = playout->m_pimage->GetBounds().GetRect().IsEmpty();
    const auto elapsed = std::chrono::steady_clock::now() - start;
    debugf("Hangar: %s took %d ms\n", szScript, (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());

    if (bEmpty) {
        debugf("Hangar: %s failed, see lua.log\n", szScript);
        return nullptr;
    }
    if (playout->m_pbShipRoom) {
        playout->m_pdockedMap = new DockedMap();
        playout->m_pimage = new GroupImage(playout->m_pimage, playout->m_pdockedMap);
    }
    playout->SetMap(info); // the script has said by now how large it is
    for (bool bUp : info.chatPages)
        playout->m_pchat->Page(bUp);
    return playout;
}

void HangarLayout::SetEditor(bool editing, bool canLaunch)
{
    SetIfChanged<bool>(m_pbEditing, editing);
    SetIfChanged<bool>(m_pbEditorLaunch, !editing || canLaunch);
}

void HangarLayout::SetSector(IclusterIGC* pcluster)
{
    if (!m_pdockedMap)
        return;
    SetIfChanged<bool>(m_pbRoomView, pcluster != NULL);
    m_prectMap->Update();
    m_pdockedMap->UpdateMap(pcluster, m_prectMap->GetValue());
}

void HangarLayout::SetInfo(const HangarInfo& info)
{
    if (m_pbShipRoom)
        SetIfChanged<bool>(m_pbShipRoom, info.bShipRoom);
    SetIfChanged<ZString>(m_pstrBase, info.strBase);
    SetIfChanged<float>(m_pfShields, info.fShields);
    SetIfChanged<float>(m_pfHull, info.fHull);
    SetIfChanged<ZString>(m_pstrShip, info.strShip);
    SetIfChanged<bool>(m_pbLargeShip, info.bLargeShip);
    SetIfChanged<ZString>(m_pstrKillBonus, info.strKillBonus);
    SetIfChanged<ZString>(m_pstrNewOrder, info.strNewOrder);
    SetIfChanged<ZString>(m_pstrOrders, info.strOrders);
    SetIfChanged<ZString>(m_pstrAboard, info.strAboard);
    SetIfChanged<ZString>(m_pstrAboardWhom, info.strAboardWhom);
    SetIfChanged<ZString>(m_pstrLaunch, info.strLaunch);
    SetIfChanged<ZString>(m_pstrMoney, info.strMoney);
    SetIfChanged<bool>(m_pbCanInvest, info.bCanInvest);
    SetIfChanged<ZString>(m_pstrWaitingRoom, info.strWaitingRoom);
    SetIfChanged<ZString>(m_pstrCountdown, info.strCountdown);
    SetIfChanged<bool>(m_pbCanStartMatch, info.bCanStartMatch);
    SetIfChanged<ZString>(m_pstrShipCount, info.strShipCount);
    SetIfChanged<bool>(m_pbLaunchOpen, info.bLaunchOpen);
    SetIfChanged<bool>(m_pbHasBriefing, info.bHasBriefing);
    SetIfChanged<bool>(m_pbSetupOpen, info.bSetupOpen);
    SetLoot(info);
    m_pchat->SetInfo(info.chat);
    m_pteleport->SetInfo(info.teleport);
    m_pinvest->SetInfo(info.invest);
    m_pteams->SetInfo(info.teams);
    m_plive->SetInfo(info.live);
    SetMap(info);
    const BaseWindow active = GetBaseWindow(info);
    if (m_pframeTeams) {
        const bool shown = BaseWindowShown(active, true);
        SetIfChanged<bool>(m_pbBigTeams, shown);
        m_pframeTeams->Update(shown, true);
    }
    if (m_pframeInvest) {
        const bool shown = BaseWindowShown(active, false);
        SetIfChanged<bool>(m_pbBigInvest, shown);
        m_pframeInvest->Update(shown, true);
    }
    if (m_pframeMove)
        m_pframeMove->Update(info.teleport.bOpen, true);
    if (m_pframeChat) {
        SetIfChanged<float>(m_pfChatRows, (float)GetWindow()->GetChatLines());
        m_pframeChat->Update(true, true);
    }
}

// in whole percents, so that the layout isn't worked out again for every bit of repair
static float RoundFraction(float fraction)
{
    return floorf(std::min(std::max(fraction, 0.0f), 1.0f) * 100.0f + 0.5f) / 100.0f;
}

void ReadBaseStatus(BaseStatusInfo& info)
{
    IshipIGC* pship = trekClient.GetShip();
    if (!pship)
        return;
    IshipIGC* pshipParent = pship->GetParentShip();
    IshipIGC* pshipSource = pship->GetSourceShip();

    // there is none for a moment while launching, and then the last one stays
    if (IstationIGC* pstation = pshipSource->GetStation()) {
        info.strBase = pstation->GetName();
        if (IclusterIGC* pcluster = pstation->GetCluster())
            info.strBase += ZString(" in ") + pcluster->GetName();
        info.fShields = RoundFraction(pstation->GetShieldFraction());
        info.fHull = RoundFraction(pstation->GetFraction());
    }

    if (const IhullTypeIGC* phull = pshipSource->GetBaseHullType()) {
        info.strShip = phull->GetName();
        if (pshipParent)
            info.strShip = ZString(pshipParent->GetName()) + "'s " + info.strShip;
        info.bLargeShip = !phull->HasCapability(c_habmFighter);
    }
    info.strKillBonus = "Kill bonus " + ZString((int)floorf(100.0f * (pship->GetExperienceMultiplier() - 1.0f) + 0.5f)) + "%";

    info.strNewOrder = GetOrderText(c_cmdQueued);
    info.strOrders = GetOrderText(c_cmdAccepted);
    if (info.strOrders.IsEmpty())
        info.strOrders = "None";

    if (!pshipParent) {
        info.strAboard = "";
        info.strAboardWhom = "";
        info.strLaunch = "Launch";
    }
    else if (pship->GetTurretID() == NA) {
        info.strAboard = "You are an observer";
        info.strAboardWhom = ZString("Observer of ") + pshipParent->GetName();
        info.strLaunch = "Leave ship and launch";
    }
    else {
        info.strAboard = "You are in a turret";
        info.strAboardWhom = ZString("Turret of ") + pshipParent->GetName();
        info.strLaunch = "Leave turret and launch";
    }

    info.strMoney = FormatMoney(trekClient.GetMoney());
}

//////////////////////////////////////////////////////////////////////////////
//
// NewHangarScreen
//
// The same buttons and messages as HangarScreen in hangarscreen.cpp. It is the live base as well, see livebase.h.
//
//////////////////////////////////////////////////////////////////////////////

class NewHangarScreen :
    public Screen,
    public TrekClientEventSink
{
private:
    UiEngine&           m_uiEngine;
    TRef<HangarLayout>  m_playout;
    TRef<WrapImage>     m_editorImage;
    TRef<Image>         m_image;
    TRef<ShipEditor>    m_editor;
    IstationIGC*        m_editorStation = nullptr;
    bool                m_closeEditor = false;
    bool                m_canLaunch = false;
    HangarInfo          m_info;
    ChatPanelReader     m_chatReader;
    TeleportPanelReader m_teleportReader;
    InvestPanelReader   m_investReader;
    TeamsPanelReader    m_teamsReader;
    SectorMapReader     m_mapReader;
    std::unique_ptr<LiveBaseReader> m_plive;    // null in the hangar
    bool                m_bChatScrolled = false;
    Time                m_timeChatScrolled;
    std::string         m_strAction; // the button that was pressed, until the next frame
    SectorMapAction     m_mapAction = SectorMapAction::Choose;
    int                 m_idMapSector = -1; // the one that was clicked, until the next frame
    InvestAction        m_investAction = InvestAction::Select;
    int                 m_idInvest = -1;    // the row that was clicked, until the next frame
    int                 m_idTeamsRow = -1;  // the same
    bool                m_bTeamsMenu = false; // it was the right button
    int                 m_idShip = -1;      // the ship in the list that was clicked, until the next frame

    SectorMapInfo       m_plainMap;
    int                 m_versionRead = 0;
    int                 m_versionShown = 0;
    int                 m_idShownBase = -1;
    std::vector<int>    m_ringBases;
    DoubleClick         m_ringClicks;
    int                 m_idRingSector = -1;
    int                 m_idRingBase = -1;
    bool                m_bRingGo = false;

    void ResetRing()
    {
        m_ringClicks = DoubleClick();
        m_idRingSector = m_idRingBase = -1;
        if (m_bRingGo && m_strAction == "teleport.go")
            m_strAction.clear();
        m_bRingGo = false;
    }

    bool RingsReady() const
    {
        IshipIGC* pship = trekClient.GetShip();
        return m_info.teleport.bOpen && m_info.map.bOpen && (GetWindow()->GetOverlayFlags() & ofTeleportPane)
            && GetWindow()->IsModernMapInHangar() && trekClient.MyMission() && trekClient.m_fm.IsConnected()
            && pship && pship->GetStation() && !pship->GetCluster() && !pship->IsGhost() && !trekClient.IsLockedDown();
    }

    int RingBase(int idSector, const std::vector<ImodelIGC*>& destinations) const
    {
        IclusterIGC* pcluster = idSector == -1 ? NULL : trekClient.m_pCoreIGC->GetCluster(idSector);
        if (!pcluster || !HasOtherBase(pcluster))
            return -1;
        IstationIGC* pstation = FindLaunchBase(pcluster);
        return pstation && std::find(destinations.begin(), destinations.end(), pstation) != destinations.end()
            ? pstation->GetObjectID() : -1;
    }

    void ReadRings(bool bWasOpen, bool bWasPaired)
    {
        SectorMapInfo& map = m_info.map;
        const TeleportPanelInfo& list = m_info.teleport;
        const bool bPaired = list.bOpen && map.bOpen;
        bool bChanged = m_versionRead != map.version || bWasPaired != bPaired || bWasOpen != map.bOpen;
        m_versionRead = map.version;
        int idSelected = -1;
        if (bPaired && list.iSelected != -1 && !list.rows[list.iSelected].bShip)
            idSelected = list.rows[list.iSelected].id;
        bChanged = bChanged || idSelected != m_idShownBase;
        m_idShownBase = idSelected;

        bool bStillThere = false;
        if (bPaired) {
            // Keep the ordinary map for the next read. Only the copy gets the rings.
            m_plainMap = map;
            m_ringBases.resize(map.sectors.size(), -1);
            const bool bReady = RingsReady();
            const auto destinations = bReady ? GetTeleportDestinations() : std::vector<ImodelIGC*>();
            map.bPaired = true;
            map.bHasLarge = false;
            if (!map.bPointed)
                map.iPointed = -1; // otherwise the sector we were looking at stays marked
            IstationIGC* pselected = idSelected == -1 ? NULL : trekClient.m_pCoreIGC->GetStation(idSelected);
            IclusterIGC* pshown = pselected ? pselected->GetCluster() : NULL;
            bool bAny = false;
            for (size_t i = 0; i < map.sectors.size(); ++i) {
                MapSector& sector = map.sectors[i];
                sector.idRingBase = bReady ? RingBase(sector.id, destinations) : -1;
                if (m_ringBases[i] != sector.idRingBase) {
                    m_ringBases[i] = sector.idRingBase;
                    bChanged = true;
                }
                sector.bRing = sector.idRingBase != -1;
                sector.bShown = pshown && pshown->GetObjectID() == sector.id;
                bAny = bAny || sector.bRing;
                if (sector.id == m_idRingSector && sector.idRingBase == m_idRingBase && idSelected == m_idRingBase)
                    bStillThere = true;
            }
            map.strHint = bAny ? "Click a ring to pick a base. Double click to move." : "No other base to move to";
        }
        if (!bStillThere)
            ResetRing();
        if (bChanged)
            ++m_versionShown;
        map.version = m_versionShown;
    }

    void ChooseRing(int idSector)
    {
        const bool bReady = RingsReady();
        const int id = bReady ? RingBase(idSector, GetTeleportDestinations()) : -1;
        int idDrawn = -1;
        for (const MapSector& sector : m_info.map.sectors)
            if (sector.id == idSector)
                idDrawn = sector.idRingBase;

        if (m_strAction == "teleport.go")
            m_strAction.clear();
        if (id != m_idRingBase || m_bRingGo)
            ResetRing();
        const bool bSecond = m_ringClicks.Click(idSector, ::GetTickCount(), ::GetDoubleClickTime());
        const RingUse use = GetRingUse(m_info.map.bPaired, bReady && id == idDrawn, id,
            bReady ? m_teleportReader.SelectedStationId() : -1, bSecond);
        if (use == RingUse::Clear) {
            m_teleportReader.ClearSelection();
            ResetRing();
        }
        else if (use == RingUse::Select || use == RingUse::Go) {
            m_teleportReader.Select(false, id);
            m_idRingSector = idSector;
            m_idRingBase = id;
            if (use == RingUse::Go) {
                m_bRingGo = true;
                m_strAction = "teleport.go";
            }
        }
    }

    void ReadGame()
    {
        IshipIGC* pship = trekClient.GetShip();
        MissionInfo* pmission = trekClient.MyMission();
        if (!pship || !pmission) {
            m_info.strShipCount = "";
            if (c_bTeleportRings) {
                ResetRing();
                if (m_strAction == "teleport.go")
                    m_strAction.clear();
            }
            return;
        }

        ReadBaseStatus(m_info);
        m_info.bCanInvest = pmission->AllowDevelopments();
        m_info.strWaitingRoom = GetWaitingRoomText();
        m_info.strCountdown = GetMatchCountdownText();
        m_info.bCanStartMatch = GetWindow()->CanStartMatch();
        const float secondsLeft = HangarSecondsLeft();
        m_info.bLaunchOpen = HangarLaunchOpen(secondsLeft);
        m_info.strShipCount = pship->GetSourceShip()->GetStation() && UsesHangarStart(pmission)
            ? ShipCountLine(GetHangarNumber(secondsLeft), m_info.bLaunchOpen, GetWindow()->IsStartCovered()).c_str() : "";
        m_info.bHasBriefing = GetWindow()->CanShowBriefing();
        m_info.bSetupOpen = GetWindow()->WantsSetupInHangar();

        ReadLoot();
        m_teleportReader.Read(m_info.teleport);
        m_investReader.Read(m_info.invest); // before the map, which rings sectors for it
        m_teamsReader.Read(m_info.teams);
        if (m_plive)
            m_mapReader.ShowDetails(m_plive->GetLookedAt());
        SectorMapInfo& map = m_info.map;
        const bool bWasOpen = map.bOpen;
        const bool bWasPaired = map.bPaired;
        if (bWasPaired)
            map = m_plainMap;
        if (c_bTeleportRings)
            map.version = m_versionRead;
        m_mapReader.Read(map);
        if (m_info.invest.bOpen && !m_info.invest.strMapHint.IsEmpty())
            map.strHint = m_info.invest.strMapHint;
        if (m_plive)
            m_plive->Read(m_info.live, map);
        if (c_bTeleportRings)
            ReadRings(bWasOpen, bWasPaired);

        // the side panels take the eyes off the left side, so the waiting room's text is in the chat as well
        ZString strNotice;
        if (GetWindow()->GetOverlayFlags() & c_omNewBasePanels) {
            strNotice = m_info.strWaitingRoom;
            if (!m_info.strCountdown.IsEmpty())
                strNotice += ". " + m_info.strCountdown;
            if (!m_info.live.strNotice.IsEmpty())
                strNotice = m_info.live.strNotice; // the same for what just happened
            else if (strNotice.IsEmpty())
                strNotice = m_info.live.strWarning;
        }
        m_chatReader.Read(m_info.chat, strNotice);
    }

    void ReadLoot()
    {
        const auto& home = trekClient.GetBroughtHome();
        HangarLoot& loot = m_info.loot;
        const bool bNew = home.total != loot.total;

        loot.total = home.total;
        std::copy(std::begin(home.rgcFrom), std::end(home.rgcFrom), loot.rgcFrom);
        std::copy(std::begin(home.rgAmountFrom), std::end(home.rgAmountFrom), loot.rgAmountFrom);
        loot.bMine = home.sidBanked == trekClient.GetShipID();
        // these change in the menu as well
        loot.bToCommander = GetWindow()->IsLootToCommander();
        loot.bCommander = trekClient.MyPlayerInfo() && trekClient.MyPlayerInfo()->IsTeamLeader();
        loot.bShowSetting = GetWindow()->IsLootSettingInHangar();

        if (bNew)
            debugf("Hangar: brought home $%d, now %s: from miners %d worth $%d, from pilots %d worth $%d, from the map %d worth $%d\n",
                (int)loot.total, loot.bMine ? "ours" : "our commander's",
                loot.rgcFrom[c_csMiner], (int)loot.rgAmountFrom[c_csMiner], loot.rgcFrom[c_csPilot], (int)loot.rgAmountFrom[c_csPilot],
                loot.rgcFrom[c_csMap], (int)loot.rgAmountFrom[c_csMap]);
    }

    // Opens one of the panes over the hangar, or closes it.
    static void TogglePane(OverlayMask om)
    {
        GetWindow()->TurnOffOverlayFlags(c_omBanishablePanes & ~om);
        GetWindow()->ToggleOverlayFlags(om);
    }

    // This lesson is about giving orders from base, and its keys for these are off too
    static bool IsOffInLesson(const std::string& strAction)
    {
        return Training::IsTraining() && Training::GetTrainingMissionID() == Training::c_TM_5_Command_View
            && (strAction == "launch" || strAction == "open.loadout" || strAction == "live.ships" || strAction == "live.full");
    }

    bool CanEdit(IstationIGC* station) const
    {
        IshipIGC* ship = trekClient.GetShip();
        return UseShipEditor(m_info.bShipRoom, m_plive && GetWindow()->IsShowingLiveBase(),
            ship && station && station->GetCluster() && !ship->GetParentShip() && !ship->GetCluster()
                && ship->GetBaseHullType() && !ship->IsGhost(), Training::IsTraining())
            && trekClient.MyMission() && m_info.live.bShipsOpen && !m_info.live.bShipBusy
            && !m_info.bSetupOpen && !m_info.teleport.bOpen && !trekClient.IsLockedDown()
            && !LiveBaseReader::IsMovingQuietly();
    }

    void ShowEditor()
    {
        // Emptying the rows also retires their click sinks. Keep the room's list open.
        m_info.live.ships.clear();
        m_info.live.previews.clear();
        m_playout->SetEditor(true, m_canLaunch);
    }

    void CloseEditor()
    {
        if (!m_editor)
            return;
        m_editorImage->SetImage(Image::GetEmpty());
        m_editor = nullptr;
        m_editorStation = nullptr;
        m_closeEditor = false;
        m_idShip = -1;
        m_plive->CloseList();
        m_info.live.bShipsOpen = false;
        m_info.bShipRoom = false;
        m_playout->SetEditor(false, true);
        m_playout->SetSector(NULL);
        m_playout->SetInfo(m_info);
    }

    void DoAction(const std::string& strAction, bool deferred)
    {
        if (IsHangarLaunchAction(strAction) && !HangarLaunchOpen(HangarSecondsLeft()))
            return;
        if (IsOffInLesson(strAction)) {
            trekClient.PostText(false, "This lesson is about giving orders, so you stay in base.");
            trekClient.PlaySoundEffect(errorSound);
            return;
        }

        if (m_editor && (strAction == "live.launch.1" || strAction == "live.launch.2"
            || strAction == "teleport.go" || strAction == "open.loadout" || strAction == "live.hangar"))
            CloseEditor();
        if (m_editor && strAction == "launch" && (!m_canLaunch || !m_editor->CanLaunch()))
            return;
        if (m_info.bShipRoom && strAction == "live.ships") {
            if (m_editor) {
                OnEscape();
                return;
            }
            m_plive->CloseList();
            return;
        }
        if ((m_plive && m_plive->DoAction(strAction)) || m_teamsReader.DoAction(strAction))
            return;

        if (strAction == "live.full") {
            IstationIGC* station = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
            if (c_bShipRoom && m_plive && GetWindow()->IsShowingLiveBase() && station && station->GetCluster()
                && m_info.live.bShipsOpen && !m_info.live.bShipBusy && !trekClient.IsLockedDown() && !m_info.bShipRoom) {
                m_info.bShipRoom = true;
                if (m_playout->SupportsEditor() && CanEdit(station) && GetWindow()->GetPopupContainer()->IsEmpty()) {
                    m_idShip = -1;
                    m_editor = CreateShipEditor(m_uiEngine, m_playout->GetPreviewHull(),
                        [this]() { m_closeEditor = true; }, [this](bool canLaunch) { m_canLaunch = canLaunch; });
                    if (m_editor) {
                        m_editorStation = station;
                        ShowEditor();
                        m_playout->SetInfo(m_info);
                        m_editorImage->SetImage(m_editor->GetImage());
                    }
                }
            }
            return;
        }

        if (strAction == "launch") {
            if (GetWindow()->IsHangarJustShown())
                debugf("Hangar: a click on Launch didn't count, as the hangar had only just opened\n");
            else if (m_editor && !deferred)
                m_editor->QueueLaunch();
            else
                LaunchFromHangar();
        }
        else if (strAction == "open.loadout")
            GetWindow()->SetViewMode(TrekWindow::vmLoadout);
        else if (strAction == "open.command") {
            IstationIGC* pstation = trekClient.GetShip()->GetStation();
            if (pstation && pstation->GetCluster()) {
                trekClient.RequestViewCluster(pstation->GetCluster());
                GetWindow()->SetViewMode(TrekWindow::vmCommand);
            }
        }
        else if (strAction == "open.invest")
            TogglePane(ofInvestment);
        else if (strAction == "open.teleport")
            TogglePane(ofTeleportPane);
        else if (strAction == "open.teams")
            TogglePane(ofExpandedTeam);
        else if (strAction == "open.help")
            GetWindow()->OnHelp(true);
        else if (strAction == "open.exit")
            GetWindow()->StartQuitMission();
        else if (strAction == "start.match")
            GetWindow()->StartMatch();
        else if (strAction == "open.setup")
            GetWindow()->OpenGameSetup();
        else if (strAction == "open.briefing")
            GetWindow()->ShowBriefing();
        else if (strAction == "open.classic")
            GetWindow()->ChooseHangar(false);
        else if (strAction == "chat.type")
            GetWindow()->StartTyping();
        else if (strAction == "live.show")
            GetWindow()->ShowHangarInLiveBase(false);
        else if (strAction == "loot.invest") {
            GetWindow()->TurnOffOverlayFlags(c_omBanishablePanes & ~ofInvestment);
            GetWindow()->TurnOnOverlayFlags(ofInvestment);
        }
        else if (strAction == "loot.give")
            GetWindow()->SetLootToCommander(true);
        else if (strAction == "loot.keep")
            GetWindow()->SetLootToCommander(false);
        else if (strAction == "teleport.go") {
            if (!m_bRingGo || (m_info.map.bPaired && RingsReady() && m_idRingBase != -1
                && m_teleportReader.SelectedStationId() == m_idRingBase
                && RingBase(m_idRingSector, GetTeleportDestinations()) == m_idRingBase))
                m_teleportReader.Go();
        }
        else if (strAction == "teleport.close")
            GetWindow()->TurnOffOverlayFlags(ofTeleportPane);
        else if (strAction == "teleport.sort.name")
            m_teleportReader.SortBy(TeleportSort::Name);
        else if (strAction == "teleport.sort.ship")
            m_teleportReader.SortBy(TeleportSort::Ship);
        else if (strAction == "teleport.sort.sector")
            m_teleportReader.SortBy(TeleportSort::Sector);
        else if (strAction == "teleport.sort.turrets")
            m_teleportReader.SortBy(TeleportSort::Turrets);
        else if (strAction == "invest.close")
            GetWindow()->TurnOffOverlayFlags(ofInvestment);
        else
            m_investReader.DoAction(strAction);
    }

public:
    NewHangarScreen(UiEngine& uiEngine, bool bLiveBase, bool bCanOpenLiveBase, LiveWindow* pliveWindow) :
        m_uiEngine(uiEngine)
    {
        m_info.pliveWindow = pliveWindow;
        if (bLiveBase) {
            m_plive = std::make_unique<LiveBaseReader>();
            m_mapReader.SetChooser([this](IclusterIGC* pcluster) { return m_plive->ChooseSector(pcluster); });
        }
        m_info.live.bShow = bLiveBase;
        m_info.live.bCanOpen = bCanOpenLiveBase;
        ReadGame();
        m_info.teleport.bOpen = false; // opening a screen closes the panes (TrekWindow::SetViewMode), so don't build it for nothing
        m_info.invest.bOpen = false;
        m_info.teams.bOpen = false;
        m_info.bSetupOpen = false;
        m_info.map.bOpen = false;

        // Some actions replace this screen, so they wait until the click has been dealt with.
        HangarLayout::Actions actions;
        for (const std::string& strAction : HangarLayout::GetActionNames()) {
            actions[strAction] = [this, strAction]() {
                if (strAction.compare(0, 5, "door.") == 0) {
                    IstationIGC* pstation = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
                    if (!m_plive || Training::IsTraining() || !pstation || !pstation->GetCluster())
                        return true;

                    const int button = std::stoi(strAction.substr(5));
                    const int count = GetDoorCount(pstation->GetStationType()->GetLaunchSlots(), IsFeatureOn(Feature::LaunchDoor));
                    const bool bBusy = trekClient.IsLockedDown() || LiveBaseReader::IsMovingQuietly();
                    if (count == m_info.live.cDoors && CanPickDoor(count, button, m_info.live.idDoorBase, pstation->GetObjectID(), bBusy))
                        trekClient.SetLaunchDoor(pstation, GetDoorSlot(button));
                    return true;
                }
                if (IsHangarLaunchAction(strAction) && !HangarLaunchOpen(HangarSecondsLeft()))
                    return true;
                if (c_bTeleportRings)
                    ResetRing();
                m_strAction = strAction;
                return true;
            };
        }
        m_playout = HangarLayout::Create(uiEngine, m_info, actions, [this](bool bShip, int id, bool bDouble) {
            if (c_bTeleportRings) {
                ResetRing();
                if (m_strAction == "teleport.go")
                    m_strAction.clear();
            }
            m_teleportReader.Select(bShip, id);
            if (bDouble)
                m_strAction = "teleport.go";
        }, [this](SectorMapAction action, int idSector, bool bCanDrag) {
            if (action == SectorMapAction::Cancel)
                ResetRing();
            else if (action == SectorMapAction::Choose && m_info.map.bPaired)
                ChooseRing(idSector);
            else if (RunsAtOnce(action))
                m_mapReader.Do(action, idSector, bCanDrag);
            else {
                m_mapAction = action;
                m_idMapSector = idSector;
            }
        }, [this](InvestAction action, int id, bool bOn) {
            if (action == InvestAction::Point)
                m_investReader.Do(action, id, bOn);
            else {
                m_investAction = action;
                m_idInvest = id;
            }
        }, [this](int id, bool bMenu) {
            m_idTeamsRow = id;
            m_bTeamsMenu = bMenu;
        }, [this](int idHull) {
            if (!m_editor && (!c_bShipEditor || GetWindow()->GetPopupContainer()->IsEmpty()))
                m_idShip = idHull;
        });
        if (m_playout) {
            m_image = m_playout->GetImage();
            if (c_bShipEditor && bLiveBase) {
                m_editorImage = new WrapImage(Image::GetEmpty());
                m_image = new GroupImage(m_editorImage, m_playout->GetImage());
            }
        }
    }

    ~NewHangarScreen()
    {
        if (m_editor) {
            m_editorImage->SetImage(Image::GetEmpty());
            m_editor = nullptr;
        }
    }

    bool IsLoaded() const { return m_playout != nullptr; }

    bool HasOpenList() override { return m_editor || (m_plive && m_plive->HasOpenList()); }

    bool OnEscape() override
    {
        switch (GetShipBack(m_editor != nullptr, m_editor && m_editor->HasOpenList())) {
        case ShipBack::List:
            return m_editor->OnEscape();
        case ShipBack::Editor:
            m_closeEditor = true;
            return true;
        case ShipBack::Pass:
            break;
        }
        if (!HasOpenList())
            return false;
        m_plive->CloseList();
        return true;
    }

    Image* GetImage() override
    {
        return m_image;
    }

    void OnChatPage(bool bUp) override
    {
        m_playout->GetChat()->Page(bUp);
        m_bChatScrolled = true;
        m_timeChatScrolled = Time::Now();
    }

    void OnFrame() override
    {
        TRef<Screen> pthis = this; // the action can let go of this screen

        const bool deferred = m_plive && m_plive->Update(GetWindow()->GetDeltaTime());
        if (deferred)
            m_strAction = "launch";
        ReadGame();
        if (m_editor) {
            IstationIGC* station = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
            if (m_closeEditor || station != m_editorStation || !CanEdit(station) || deferred) {
                if (!deferred && (m_strAction == "launch" || m_strAction == "live.ships" || m_strAction == "live.full"))
                    m_strAction.clear();
                CloseEditor();
            }
            else
                ShowEditor();
        }
        if (m_info.bShipRoom) {
            IstationIGC* station = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
            if (!station || !station->GetCluster() || !m_info.live.bShipsOpen || trekClient.IsLockedDown()
                || m_info.bSetupOpen || m_info.teleport.bOpen || !GetWindow()->IsShowingLiveBase()) {
                m_info.bShipRoom = false;
                m_playout->SetSector(NULL);
            }
            else {
                const int id = m_plive->GetLookedAt();
                IclusterIGC* shown = trekClient.GetViewCluster();
                const bool wanted = id == -1 ? shown == station->GetCluster() : shown && shown->GetObjectID() == id;
                m_playout->SetSector(wanted && shown == trekClient.GetCluster() ? shown : NULL);
            }
        }
        m_playout->SetInfo(m_info);
        if (m_info.pliveWindow) {
            // the map and the panels take its place, as they take the ship's
            m_info.pliveWindow->Update(GetWindow()->GetDeltaTime(), !m_info.map.bOpen && !m_info.map.bClassicOpen
                && !m_info.teleport.bOpen && !m_info.invest.bOpen && !m_info.teams.bOpen && !m_info.bSetupOpen);
        }

        // back to the newest line after a while, like the old chat
        if (m_bChatScrolled && Time::Now() - m_timeChatScrolled > 10.0f) {
            m_bChatScrolled = false;
            m_playout->GetChat()->ShowNewest();
        }

        if (!m_strAction.empty()) {
            std::string strAction;
            strAction.swap(m_strAction);
            DoAction(strAction, deferred);
            if (m_bRingGo)
                ResetRing();
        }
        else if (m_idMapSector != -1) {
            const int idSector = m_idMapSector;
            m_idMapSector = -1;
            if (m_mapAction != SectorMapAction::Choose || !m_info.map.bPaired)
                m_mapReader.Do(m_mapAction, idSector, false);
        }
        else if (m_idInvest != -1) {
            m_investReader.Do(m_investAction, m_idInvest, true);
            m_idInvest = -1;
        }
        else if (m_idTeamsRow != -1) {
            const int id = m_idTeamsRow;
            m_idTeamsRow = -1;
            m_teamsReader.Select(id, m_bTeamsMenu);
        }
        else if (m_idShip != -1) {
            const int idHull = m_idShip;
            m_idShip = -1;
            if (m_plive && !m_editor && (!c_bShipEditor || GetWindow()->GetPopupContainer()->IsEmpty()))
                m_plive->TakeShip(idHull);
        }

        if (m_editor) {
            if (!m_closeEditor && GetWindow()->IsShowingLiveBase() && !trekClient.IsLockedDown())
                m_editor->OnFrame();
            if (m_closeEditor || !GetWindow()->IsShowingLiveBase() || trekClient.IsLockedDown())
                CloseEditor();
            else
                m_playout->SetEditor(true, m_canLaunch);
        }
    }

    void OnPurchaseCompleted(bool bAllPartsBought) override
    {
        if (m_plive)
            m_plive->OnPurchaseCompleted(bAllPartsBought);
    }

    void OnTechTreeChanged(SideID sid) override
    {
        if (m_plive && sid == trekClient.GetSideID())
            m_plive->OnTechTreeChanged();
    }

    void OnBoardShip(IshipIGC* pshipChild, IshipIGC* pshipParent) override
    {
        if (pshipChild != trekClient.GetShip())
            return;

        if (pshipParent) {
            trekClient.PostText(false, "You have boarded %s's ship as %s.",
                pshipParent->GetName(),
                ((pshipChild->GetTurretID() == NA) ? "an observer" : "a turret gunner"));
        }
        else {
            trekClient.PostText(false, "You have disembarked.");
        }
    }
};

TRef<Screen> CreateNewHangarScreen(UiEngine& uiEngine, bool bLiveBase, bool bCanOpenLiveBase, LiveWindow* pliveWindow)
{
    TRef<NewHangarScreen> pscreen = new NewHangarScreen(uiEngine, bLiveBase, bCanOpenLiveBase, pliveWindow);
    if (!pscreen->IsLoaded())
        return nullptr;
    return (Screen*)pscreen;
}
