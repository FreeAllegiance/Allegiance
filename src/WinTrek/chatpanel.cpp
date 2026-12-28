#include "pch.h"
#include "trekctrls.h"
#include "teamcolor.h"
#include "trekmdl.h"
#include "badwords.h"
#include "scriptvalue.h"
#include "chatpanel.h"
#include "typingbox.h"
#include "sectorpick.h"
#include "playerclick.h"
#include "playerpopup.h"
#include "teamactions.h"
#include "voicemenu.h"

#include <algorithm>

static std::shared_ptr<MenuLook> PlayerMenuLook()
{
    UiEngine* engine = GetWindow()->GetNewLook();
    if (!engine)
        return nullptr;

    const auto colors = engine->ReadColors();
    auto look = std::make_shared<MenuLook>();
    const std::pair<const char*, Color*> names[] = {
        { "panel", &look->colorBack },
        { "text", &look->colorText },
        { "panel_hover", &look->colorSelected },
        { "accent", &look->colorHeading },
        { "text_soft", &look->colorKey },
        { "warning", &look->colorEdge },
    };
    for (const auto& name : names) {
        auto found = colors.find(name.first);
        if (found == colors.end())
            return nullptr;
        *name.second = found->second;
    }
    look->fnCreateFont = [](int height) { return CreateEngineFont("Bahnschrift", height, 0, false, false, false); };
    look->fnGetMouse = []() { return GetWindow()->GetMousePosition(); };
    look->heightWindow = (int)GetWindow()->GetScreenRectValue()->GetValue().YSize();
    return look;
}

// Compare the identities saved at the click. Only use the player found now.
struct ChatPlayer
{
    ShipID id;
    const PlayerInfo* player;   // only to compare. Never a TRef: players are values in a list, and letting go would delete one
    IshipIGC* ship;
    MissionInfo* mission;
    ImissionIGC* core;
    SideID side;
    SideID ourSide;

    PlayerInfo* Find(PlayerFacts& facts) const
    {
        IshipIGC* ours = trekClient.GetShip();
        auto view = GetWindow()->GetViewMode();
        if (!mission || mission != trekClient.MyMission() || !core || core != trekClient.GetCore()
            || !trekClient.IsInGame() || GetWindow()->screen() != ScreenIDCombat
            || (view != TrekWindow::vmCombat && view != TrekWindow::vmCommand)
            || !ours || !ours->GetSourceShip() || ours->GetSourceShip()->GetStation()
            || ours->GetMission() != core || !trekClient.GetPlayerInfo() || !ours->GetSide()
            || ourSide < 0 || trekClient.GetSideID() != ourSide)
            return nullptr;

        PlayerInfo* pplayer = trekClient.FindPlayer(id);
        if (!pplayer || pplayer != player || pplayer->ShipID() != id || side < 0 || pplayer->SideID() != side)
            return nullptr;
        IshipIGC* pship = pplayer->GetShip();
        ConsoleImage* console = GetWindow()->GetConsoleImage();
        ConsoleData* data = console ? console->GetConsoleData() : nullptr;
        if (!data || !pship || pship != ship || pship->GetMission() != core || core->GetShip(id) != pship
            || !pship->GetSide() || pship->GetSide()->GetObjectID() != side)
            return nullptr;

        IshipIGC* source = pship->GetSourceShip();
        IclusterIGC* scene = GetWindow()->GetSceneCluster();
        facts.live = true;
        facts.human = pplayer->IsHuman();
        facts.self = id == trekClient.GetShipID();
        facts.ownSide = side == trekClient.GetSideID();
        facts.donate = GetTeamActions(pplayer, pplayer->SideID()).bEnableDonate;
        facts.seenHere = source && scene && source->GetCluster() == scene
            && (source == ours->GetSourceShip() || ours->CanSee(source));
        facts.map = GetWindow()->ShowsOtherSectors();
        facts.busy = console->IsComposing();    // a ship that was picked for an order gives way to the next pick
        facts.muted = pplayer->GetMute();
        return pplayer;
    }
};

void OpenPlayerChatMenu(PlayerInfo* pplayer, bool bCloseTeams)
{
    if (!pplayer || !trekClient.MyMission() || !trekClient.GetPlayerInfo() || !trekClient.GetShip()
        || !pplayer->GetShip() || trekClient.FindPlayer(pplayer->ShipID()) != pplayer)
        return;

    ChatPlayer target = { pplayer->ShipID(), pplayer, pplayer->GetShip(), trekClient.MyMission(),
                          trekClient.GetCore(), pplayer->SideID(), trekClient.GetSideID() };
    PlayerFacts facts = {};
    auto look = c_bPlayerClick && target.Find(facts) && facts.human && !facts.self ? PlayerMenuLook() : nullptr;
    const Rect& rect = GetWindow()->GetScreenRectValue()->GetValue();
    const FlightBox box = GetPlayerBox((int)rect.XSize(), (int)rect.YSize());
    if (!look || !box.width || !box.height) {
        GetWindow()->ShowPlayerPaneContextMenu(pplayer);
        return;
    }

    class Sink : public IMenuCommandSink
    {
        ChatPlayer m_target;
        bool m_closeTeams;

    public:
        IMenu* menu = nullptr; // the menu owns us

        Sink(const ChatPlayer& target, bool closeTeams) : m_target(target), m_closeTeams(closeTeams) {}

        void OnMenuClose(IMenu*) override
        {
            menu = nullptr;
        }

        void OnMenuCommand(IMenuItem* item) override
        {
            if (!menu)
                return;
            TRef<Sink> keep = this;
            const int id = item->GetID();
            GetWindow()->GetPopupContainer()->ClosePopup(menu);

            PlayerFacts facts = {};
            PlayerInfo* current = m_target.Find(facts);
            if (!current || !facts.human || facts.self)
                return;
            if (id == 6) {
                GetWindow()->ShowPlayerPaneContextMenu(current);
                return;
            }
            const PlayerChoice choice = PlayerChoice(id);
            if (!CanChoosePlayer(choice, facts))
                return;
            if (choice == PlayerChoice::mute) {
                current->SetMute(!current->GetMute());
                return;
            }
            if (choice == PlayerChoice::money) {
                GetWindow()->ShowChoices({"Give 100", "Give 500"}, -1, [target = m_target](int index) {
                    PlayerFacts now = {};
                    if (target.Find(now) && CanChoosePlayer(PlayerChoice::money, now) && (index == 0 || index == 1))
                        GiveMoney(target.id, index == 0 ? 100 : 500);
                });
                return;
            }
            if (choice == PlayerChoice::message) {
                ConsoleImage* console = GetWindow()->GetConsoleImage();
                if (console->GetConsoleData()->IsComposingCommand())
                    console->QuitComposing();
                console->StartChat();
                console->GetConsoleData()->PickShip(current->GetShip());
                return;
            }

            if (choice == PlayerChoice::order && !trekClient.GetShip()->GetStation()) {
                GetWindow()->StartOrder(current->GetShip(), m_closeTeams);
                return;
            }

            IshipIGC* source = current->GetShip()->GetSourceShip();
            GetWindow()->SetViewMode(TrekWindow::vmCommand);
            current = m_target.Find(facts);
            if (GetWindow()->GetViewMode() != TrekWindow::vmCommand || !current || !CanChoosePlayer(choice, facts))
                return;
            if (choice == PlayerChoice::follow && current->GetShip()->GetSourceShip() != source)
                return;
            ConsoleImage* console = GetWindow()->GetConsoleImage();
            ConsoleData* data = console->GetConsoleData();
            data->PickShip(current->GetShip());
            if (choice == PlayerChoice::order)
                return;

            // FindShipToFollow would use our target or our ship without this pick.
            auto picked = [&]() {
                return console == GetWindow()->GetConsoleImage() && data == console->GetConsoleData()
                    && data->IsComposingCommand() && data->GetPickedObject() == m_target.ship;
            };
            auto canFollow = [&]() {
                PlayerInfo* live = m_target.Find(facts);
                return live && facts.human && !facts.self && facts.seenHere && facts.map
                    && live->GetShip()->GetSourceShip() == source && GetWindow()->GetViewMode() == TrekWindow::vmCommand
                    && picked() && GetWindow()->CanFollow();
            };
            if (GetWindow()->IsFollowing() && canFollow())
                GetWindow()->ToggleFollow();
            if (!GetWindow()->IsFollowing() && canFollow())
                GetWindow()->ToggleFollow();
            if (picked())
                console->QuitComposing();
        }
    };

    Sink* sink = new Sink(target, bCloseTeams);
    TRef<IMenu> menu = CreateMenu(GetWindow()->GetModeler(), TrekResources::SmallFont(), sink, look);
    sink->menu = menu;
    menu->AddMenuItem(6, pplayer->CharacterName());
    for (int id = 1; id <= 5; ++id) {
        const PlayerChoice choice = PlayerChoice(id);
        menu->AddMenuItem(id, PlayerChoiceText(choice, facts.muted).c_str())->SetEnabled(CanChoosePlayer(choice, facts));
    }
    SetPlayerBox(menu, box);
    const Point size = menu->GetRect().Size();
    GetWindow()->GetPopupContainer()->OpenPopup(menu, Point((float)box.x, rect.YSize() - box.y - size.Y()));
}

//////////////////////////////////////////////////////////////////////////////
//
// ChatPanel
//
//////////////////////////////////////////////////////////////////////////////

bool ChatPanelLine::operator==(const ChatPanelLine& other) const
{
    return strName == other.strName && strText == other.strText && bOwnSide == other.bOwnSide && color == other.color
        && strTypingName == other.strTypingName && bTeam == other.bTeam && bAll == other.bAll
        && bLeader == other.bLeader && idSector == other.idSector;
}

// What a click on a line or a notice does. It can be there for longer than the player can pick a sector, so that is asked again
static std::shared_ptr<Exposer> CreateSectorClick(int idSector)
{
    return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([idSector]() {
        if (idSector != -1 && CanPickSector()) {
            trekClient.PlaySoundEffect(mouseclickSound);
            PickSector(idSector);
        }
        return true;
    }));
}

ChatPanel::ChatPanel(const ChatPanelInfo& info) :
    m_info(info),
    m_plistLines(new ContainerList({})),
    m_plistTypingLines(new ContainerList({})),
    m_plistNotices(new ContainerList({})),
    m_pbUrgent(new SimpleModifiableValue<bool>(info.bUrgent)),
    m_pbTyping(new SimpleModifiableValue<bool>(info.bTyping)),
    m_pbClicks(new SimpleModifiableValue<bool>(info.bClicks)),
    m_pstrTypingTo(new SimpleModifiableValue<ZString>(info.strTypingTo)),
    m_pstrTyping(new SimpleModifiableValue<ZString>(info.strTyping)),
    m_pfTextSize(new SimpleModifiableValue<float>((float)info.nTextSize)),
    m_pfTypingX(new SimpleModifiableValue<float>(0.0f)),
    m_pfTypingY(new SimpleModifiableValue<float>(0.0f)),
    m_pfTypingWidth(new SimpleModifiableValue<float>(0.0f)),
    m_pfTypingHeight(new SimpleModifiableValue<float>(0.0f)),
    m_pfTypingButton(new SimpleModifiableValue<float>(0.0f)),
    m_pfTypingWing(new SimpleModifiableValue<float>(0.0f)),
    m_psourcePageUp(new EventSourceImpl()),
    m_psourcePageDown(new EventSourceImpl()),
    m_psourceNewest(new EventSourceImpl())
{
    FillLines();
    FillNotices();
}

void ChatPanel::FillLines()
{
    m_plistLines->RemoveAll();
    for (const ChatPanelLine& line : m_info.lines) {
        // plain values, because a line never changes: the list gets a new one
        m_plistLines->InsertAtEnd(new UiObjectContainer({
            { "Name", StringExposer::CreateStatic(line.strName) },
            { "Text", StringExposer::CreateStatic(line.strText) },
            { "Own side", TypeExposer<bool>::Create(line.bOwnSide) },
            { "Red", TypeExposer<float>::Create(line.color.R()) },
            { "Green", TypeExposer<float>::Create(line.color.G()) },
            { "Blue", TypeExposer<float>::Create(line.color.B()) },
            { "Leader", TypeExposer<bool>::Create(line.bLeader) },
            { "Names sector", TypeExposer<bool>::Create(line.idSector != -1) },
            { "Show sector", CreateSectorClick(line.idSector) },
        }));
    }

    m_plistTypingLines->RemoveAll();
    for (size_t i = FirstTypingLine((int)m_info.lines.size()); i < m_info.lines.size(); ++i) {
        const ChatPanelLine& line = m_info.lines[i];
        m_plistTypingLines->InsertAtEnd(new UiObjectContainer({
            { "Name", StringExposer::CreateStatic(line.strTypingName) },
            { "Text", StringExposer::CreateStatic(line.strText) },
            { "Team", TypeExposer<bool>::Create(line.bTeam) },
            { "All", TypeExposer<bool>::Create(line.bAll) },
        }));
    }
}

void ChatPanel::FillNotices()
{
    m_plistNotices->RemoveAll();
    for (size_t i = 0; i < m_info.notices.size(); ++i) {
        const int idSector = i < m_info.noticeSectors.size() ? m_info.noticeSectors[i] : -1;
        m_plistNotices->InsertAtEnd(new UiObjectContainer({
            { "Text", StringExposer::CreateStatic(m_info.notices[i]) },
            { "Names sector", TypeExposer<bool>::Create(idSector != -1) },
            { "Show sector", CreateSectorClick(idSector) },
        }));
    }
}

void ChatPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Chat lines"] = TypeExposer<TRef<ContainerList>>::Create(m_plistLines);
    map["Chat notices"] = TypeExposer<TRef<ContainerList>>::Create(m_plistNotices);
    map["Chat urgent"] = Expose<bool>(m_pbUrgent);
    map["Chat typing"] = Expose<bool>(m_pbTyping);
    map["Chat clicks"] = Expose<bool>(m_pbClicks);
    map["Chat typing to"] = Expose<ZString>(m_pstrTypingTo);
    map["Chat typed text"] = Expose<ZString>(m_pstrTyping);
    map["Chat text size"] = Expose<float>(m_pfTextSize);
    map["Typing lines"] = TypeExposer<TRef<ContainerList>>::Create(m_plistTypingLines);
    map["Typing x"] = Expose<float>(m_pfTypingX);
    map["Typing y"] = Expose<float>(m_pfTypingY);
    map["Typing width"] = Expose<float>(m_pfTypingWidth);
    map["Typing height"] = Expose<float>(m_pfTypingHeight);
    map["Typing button"] = Expose<float>(m_pfTypingButton);
    map["Typing wing"] = Expose<float>(m_pfTypingWing);
    for (int button = 1; button <= 4; ++button) {
        map["Press typing " + std::to_string(button)] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([button]() {
            PressTypingButton(button);
            return true;
        }));
    }
    map["Chat page up"] = TypeExposer<TRef<IEventSource>>::Create((IEventSource*)m_psourcePageUp);
    map["Chat page down"] = TypeExposer<TRef<IEventSource>>::Create((IEventSource*)m_psourcePageDown);
    map["Chat newest"] = TypeExposer<TRef<IEventSource>>::Create((IEventSource*)m_psourceNewest);
}

void ChatPanel::SetInfo(const ChatPanelInfo& info)
{
    if (!(m_info.lines == info.lines)) {
        m_info.lines = info.lines;
        FillLines();
    }
    if (!(m_info.notices == info.notices) || !(m_info.noticeSectors == info.noticeSectors)) {
        m_info.notices = info.notices;
        m_info.noticeSectors = info.noticeSectors;
        FillNotices();
    }
    SetIfChanged<bool>(m_pbUrgent, info.bUrgent);
    SetIfChanged<bool>(m_pbTyping, info.bTyping);
    SetIfChanged<bool>(m_pbClicks, info.bClicks);
    SetIfChanged<ZString>(m_pstrTypingTo, info.strTypingTo);
    SetIfChanged<ZString>(m_pstrTyping, info.strTyping);
    SetIfChanged<float>(m_pfTextSize, (float)info.nTextSize);

    const int button = ReadTypingButton();
    const Rect& screen = GetWindow()->GetScreenRectValue()->GetValue();
    const FlightBox box = GetTypingBox((int)screen.XSize(), (int)screen.YSize(),
        GetWindow()->GetViewMode() == TrekWindow::vmCombat, info.bTyping && button >= 0);
    IshipIGC* pship = trekClient.GetShip();
    const int wing = pship && pship->GetSide() ? pship->GetWingID() : NA;
    SetIfChanged<float>(m_pfTypingX, (float)box.x);
    SetIfChanged<float>(m_pfTypingY, (float)box.y);
    SetIfChanged<float>(m_pfTypingWidth, (float)box.width);
    SetIfChanged<float>(m_pfTypingHeight, (float)box.height);
    SetIfChanged<float>(m_pfTypingButton, (float)button);
    SetIfChanged<float>(m_pfTypingWing, wing >= 0 && wing < c_widMax ? 1.0f : 0.0f);
}

void ChatPanel::Page(bool bUp)
{
    (bUp ? m_psourcePageUp : m_psourcePageDown)->Trigger();
}

void ChatPanel::ShowNewest()
{
    m_psourceNewest->Trigger();
}

//////////////////////////////////////////////////////////////////////////////
//
// ChatPanelReader
//
//////////////////////////////////////////////////////////////////////////////

ZString RemoveColorCodes(const ZString& str)
{
    std::string strResult;
    const int length = str.GetLength();
    for (int i = 0; i < length; ++i) {
        const BYTE ch = (BYTE)str[i];
        if (ch == START_COLOR_CODE) {
            // a space and eight digits follow, unless a player typed this character
            int cDigits = 0;
            while (cDigits < 8 && i + 2 + cDigits < length && isxdigit((BYTE)str[i + 2 + cDigits]))
                ++cDigits;
            if (cDigits == 8 && str[i + 1] == ' ')
                i += 9;
        }
        else if (ch == END_COLOR_CODE) {
            if (i + 1 < length && str[i + 1] == ' ')
                ++i;
        }
        else {
            strResult += (char)ch;
        }
    }
    return ZString(strResult.c_str());
}

namespace {
    const int    c_cRows = 6;           // of the notices and the chat together, which fit in the panel of the new hangar
    const int    c_cRowsForChat = 2;    // that the notices leave free if there is chat
    const size_t c_cTipsAlways = 2;     // the newest ones, while they are recent

    // About how many rows a text takes. Only the script knows exactly.
    int CountRows(const ZString& str)
    {
        return 1 + str.GetLength() / 82;
    }

    // Messages from our side have its color, sometimes darker (WinTrekClient::ReceiveChat).
    bool IsColorOfSide(const Color& color, const Color& colorSide)
    {
        for (float shade : { 1.0f, 0.85f, 0.75f }) {
            if (fabsf(color.R() - shade * colorSide.R()) < 0.01f
                && fabsf(color.G() - shade * colorSide.G()) < 0.01f
                && fabsf(color.B() - shade * colorSide.B()) < 0.01f)
                return true;
        }
        return false;
    }

    ChatPanelLine ReadLine(const ChatInfo& chat, IsideIGC* pside, const NamedSectors& sectors)
    {
        ChatPanelLine line;
        line.color = chat.GetColor();
        line.bOwnSide = pside && IsColorOfSide(line.color, GetTeamColor(pside));
        line.bLeader = chat.IsFromLeader();
        line.strText = RemoveColorCodes(CensorBadWords(chat.GetMessage()));

        line.bTeam = chat.GetChatTarget() == CHAT_TEAM;
        line.bAll = chat.GetChatTarget() == CHAT_EVERYONE;
        bool bStrippedTeam = false;
        // "Raven (all): Hello"
        const int indexEnd = line.strText.Find(ZString("): "));
        if (indexEnd != -1) {
            line.strName = line.strText.Left(indexEnd + 1);
            line.strText = line.strText.RightOf(indexEnd + 3);
            if (pside) {
                const ZString strToSide = ZString(" (") + pside->GetName() + ")";
                const int length = line.strName.GetLength() - strToSide.GetLength();
                if (length > 0 && line.strName.RightOf(length) == strToSide) {
                    line.strName = line.strName.Left(length);
                    bStrippedTeam = true;
                }
            }
            // the server's own lines to one player name nobody
            const ZString strToNobody = " ()";
            const int length = line.strName.GetLength() - strToNobody.GetLength();
            if (length > 0 && line.strName.RightOf(length) == strToNobody)
                line.strName = line.strName.Left(length);
        }
        if (!line.strName.IsEmpty()) {
            line.strTypingName = line.strName;
            if (line.bTeam && bStrippedTeam)
                line.strTypingName += " (team)";
            const int end = line.strName.GetLength() - 6;
            if (line.bAll && (end < 0 || line.strName.RightOf(end) != " (all)"))
                line.strTypingName += " (all)";
            line.strTypingName += ":";
        }
        line.idSector = sectors.Find(line.strText);
        return line;
    }
}

std::vector<ZString> ChooseNotices(const std::vector<ZString>& first, const ConsoleTips& tips, const std::vector<ChatPanelLine>& lines)
{
    int cChatRows = 0;
    for (size_t i = 0; i < lines.size() && cChatRows < c_cRows; ++i) {
        const ChatPanelLine& line = lines[lines.size() - 1 - i];
        cChatRows += CountRows(line.strName + " " + line.strText);
    }
    const int cMaxRows = c_cRows - std::min(cChatRows, c_cRowsForChat);

    int cRows = 0;
    for (const ZString& str : first)
        cRows += CountRows(str);

    // the newest warning and the newest tips come first, and the others get what is left
    size_t cWarnings = std::min<size_t>(tips.warnings.size(), 1);
    const size_t cFirstTips = std::min(tips.cRecentTips, c_cTipsAlways);
    size_t cTips = cFirstTips;
    for (size_t i = 0; i < cWarnings; ++i)
        cRows += CountRows(tips.warnings[i]);
    for (size_t i = 0; i < cTips; ++i)
        cRows += CountRows(tips.tips[i]);
    for (; cWarnings < tips.warnings.size(); ++cWarnings) {
        cRows += CountRows(tips.warnings[cWarnings]);
        if (cRows > cMaxRows)
            break;
    }
    for (; cTips < tips.tips.size(); ++cTips) {
        cRows += CountRows(tips.tips[cTips]);
        if (cRows > (cTips < tips.cRecentTips ? cMaxRows : c_cRows - cChatRows))
            break;
    }

    // If they take more rows than expected, the script cuts off the end, so what matters least is there.
    std::vector<ZString> notices = first;
    notices.insert(notices.end(), tips.tips.begin(), tips.tips.begin() + cFirstTips);
    notices.insert(notices.end(), tips.warnings.begin(), tips.warnings.begin() + cWarnings);
    notices.insert(notices.end(), tips.tips.begin() + cFirstTips, tips.tips.begin() + cTips);
    return notices;
}

void ChatPanelReader::OnNewChatMessage()
{
    m_bChatChanged = true;
    if (!IsNonCriticalChat(trekClient.m_chatList.last()->data()))
        ++m_cNewLines;
}

void ChatPanelReader::ReadChat(ChatPanelInfo& info, size_t cMaxLines, bool bKeepOldest)
{
    if (!bKeepOldest)
        m_cNewLines = 0;
    cMaxLines += std::min<size_t>(m_cNewLines, c_cMaxLines);

    if (m_bChatChanged || m_cMaxLinesRead != cMaxLines) {
        m_bChatChanged = false;
        m_cMaxLinesRead = cMaxLines;
        info.lines.clear();
        const NamedSectors sectors;
        for (ChatLink* plink = trekClient.m_chatList.last(); plink && info.lines.size() < cMaxLines; plink = plink->txen()) {
            if (!IsNonCriticalChat(plink->data()))
                info.lines.push_back(ReadLine(plink->data(), trekClient.GetSide(), sectors));
        }
        std::reverse(info.lines.begin(), info.lines.end());
    }

    info.bClicks = CanPickSector();
    info.bTyping = false;
    info.strTypingTo = "";
    info.strTyping = "";
    if (ConsoleImage* pconsole = GetWindow()->GetConsoleImage())
        info.bTyping = pconsole->GetConsoleData()->GetComposedChat(info.strTypingTo, info.strTyping);
    info.nTextSize = GetWindow()->GetChatTextSize();
}

void ChatPanelReader::Read(ChatPanelInfo& info, const ZString& strExtraNotice)
{
    ReadChat(info);

    std::vector<ZString> first;
    auto fnAdd = [&first](const ZString& str) {
        if (!str.IsEmpty())
            first.push_back(str);
    };
    if (BallotInfo* pballot = trekClient.GetCurrentBallot())
        fnAdd(pballot->GetBallotText());
    if (trekClient.GetShip() && trekClient.GetShip()->IsGhost())
        fnAdd("You are dead and have no lives left");
    const bool bUrgent = !first.empty();
    fnAdd(strExtraNotice);

    ConsoleTips tips;
    if (ConsoleImage* pconsole = GetWindow()->GetConsoleImage())
        tips = pconsole->GetConsoleData()->GetCurrentTips();
    info.notices = ChooseNotices(first, tips, info.lines);
    info.bUrgent = bUrgent || !tips.warnings.empty(); // the newest warning always shows
    for (ZString& str : info.notices)
        str = RemoveColorCodes(str);
    if (!(info.notices == m_noticesRead)) {
        m_noticesRead = info.notices;
        m_noticeSectors.clear();
        const NamedSectors sectors;
        for (const ZString& str : info.notices)
            m_noticeSectors.push_back(sectors.Find(str));
    }
    info.noticeSectors = m_noticeSectors;
}
