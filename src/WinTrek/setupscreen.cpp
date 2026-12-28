#include "pch.h"
#include "badwords.h"
#include "teamcolor.h"
#include "gametypes.h"
#include "mappvmaker.h"
#include "chatpanel.h"
#include "indicator.h"
#include "scriptpopup.h"
#include "setupscreen.h"
#include "setupfeatures.h"
#include "setupfeaturepicks.h"
#include "setupmapcounts.h"
#include "setupmapsort.h"
#include "setupmapsource.h"

#include <map>
#include <set>

//////////////////////////////////////////////////////////////////////////////
//
// SetupList: a list for the script whose texts and numbers can change while
// its items stay, so that a click isn't lost when something else changes.
//
//////////////////////////////////////////////////////////////////////////////

struct SetupItem {
    int                                 id = 0;     // what a click on it gets
    std::map<std::string, float>        fixed;      // such as its place. If one of these changes, the list is made again
    std::map<std::string, std::string>  texts;
    std::map<std::string, float>        numbers;
    std::vector<std::string>            clicks;     // the names of its event sinks
};

class SetupList {
public:
    typedef std::function<void(const std::string& strClick, int id)> Clicked;

private:
    struct Row {
        SetupItem                           item;
        std::map<std::string, ScriptText>   texts;
        std::map<std::string, ScriptNumber> numbers;
    };

    TRef<ContainerList> m_plist = new ContainerList({});
    std::vector<Row>    m_rows;
    Clicked             m_fnClicked;

    static bool IsSame(const SetupItem& a, const SetupItem& b)
    {
        auto fnSameNames = [](const auto& x, const auto& y) {
            return x.size() == y.size() && std::equal(x.begin(), x.end(), y.begin(), [](const auto& p, const auto& q) { return p.first == q.first; });
        };
        return a.id == b.id && a.fixed == b.fixed && a.clicks == b.clicks && fnSameNames(a.texts, b.texts) && fnSameNames(a.numbers, b.numbers);
    }

public:
    void AddTo(ScriptValues& values, const std::string& strName, const Clicked& fnClicked)
    {
        m_fnClicked = fnClicked;
        values[strName] = TypeExposer<TRef<ContainerList>>::Create(m_plist);
    }

    void Set(const std::vector<SetupItem>& items)
    {
        const bool bSame = m_rows.size() == items.size()
            && std::equal(items.begin(), items.end(), m_rows.begin(), [](const SetupItem& item, const Row& row) { return IsSame(item, row.item); });
        if (!bSame) {
            m_plist->RemoveAll();
            m_rows.clear();
            for (const SetupItem& item : items) {
                Row row;
                row.item = item;
                ScriptValues values;
                for (const auto& fixed : item.fixed)
                    values[fixed.first] = TypeExposer<float>::Create(fixed.second);
                for (const auto& text : item.texts)
                    SetText(row.texts[text.first] = MakeText(values, text.first), text.second);
                for (const auto& number : item.numbers)
                    row.numbers[number.first] = MakeNumber(values, number.first, number.second);
                for (const std::string& strClick : item.clicks) {
                    ZAssert(values.count(strClick) == 0); // one name for two things, and the script gets the wrong one
                    values[strClick] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fnClicked = m_fnClicked, strClick, id = item.id]() {
                        fnClicked(strClick, id);
                        return true;
                    }));
                }
                m_plist->InsertAtEnd(new UiObjectContainer(values));
                m_rows.push_back(row);
            }
            return;
        }
        for (size_t i = 0; i < items.size(); ++i) {
            for (const auto& text : items[i].texts)
                SetText(m_rows[i].texts[text.first], text.second);
            for (const auto& number : items[i].numbers)
                SetNumber(m_rows[i].numbers[number.first], number.second);
        }
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Reading the game
//
//////////////////////////////////////////////////////////////////////////////

static std::string GetText(const ZString& str)
{
    return std::string((PCC)str);
}

static std::vector<PlayerInfo*> GetPlayers(TRef<List> plist)
{
    std::vector<PlayerInfo*> players;
    for (int i = 0; i < plist->GetCount(); ++i) {
        PlayerInfo* pplayer = trekClient.FindPlayer(IntItemIDWrapper<ShipID>(plist->GetItem(i)));
        if (pplayer && pplayer->IsHuman())
            players.push_back(pplayer);
    }
    return players;
}

// as the classic team screen counts them
static int GetRankFor(PlayerInfo* pplayer)
{
    return std::max(1, (int)pplayer->GetPersistScore(NA).GetRank());
}

// The colors that the server gives the teams (CmissionIGC::UpdateSides). A waiting room has only one of them.
static Color GetTeamColor(SideID side)
{
    static const Color colors[c_cSidesMax] = {
        Color(188.0f / 255, 160.0f / 255, 0), Color(0, 138.0f / 255, 217.0f / 255), Color(156.0f / 255, 16.0f / 255, 102.0f / 255),
        Color(50.0f / 255, 140.0f / 255, 20.0f / 255), Color(1, 145.0f / 255, 145.0f / 255), Color(50.0f / 255, 200.0f / 255, 125.0f / 255),
    };
    IsideIGC* pside = trekClient.GetCore()->GetSide(side);
    return pside ? GetTeamColor(pside) : colors[side];
}

static std::string GetTeamName(MissionInfo* pmission, SideID side)
{
    return GetText(CensorBadWords(ZString(pmission->SideName(side))));
}

// Who is on a team, or will be after a waiting room, and who asks to be
struct SetupRoster {
    std::vector<PlayerInfo*> players;
    std::vector<PlayerInfo*> asking;
};

class SetupReader {
private:
    MissionInfo* const  m_pmission;     // a copy in game setup, see CreateTeamScreen
    MissionInfo* const  m_pwaiting;     // the waiting room, or null without one

public:
    SetupReader(MissionInfo* pmissionSetup) :
        m_pmission(pmissionSetup ? pmissionSetup : trekClient.MyMission()),
        m_pwaiting(pmissionSetup ? trekClient.MyMission() : nullptr)
    {
    }

    MissionInfo* GetMission() const { return m_pmission; }
    MissionInfo* GetWaitingRoom() const { return m_pwaiting; }

    // For SIDE_TEAMLOBBY those who are on no team, or who take any
    SetupRoster GetRoster(SideID side) const
    {
        SetupRoster roster;
        if (!m_pwaiting) {
            roster.players = GetPlayers(m_pmission->GetSideInfo(side)->GetMemberList());
            if (side != SIDE_TEAMLOBBY)
                roster.asking = GetPlayers(m_pmission->GetSideInfo(side)->GetRequestList());
            return roster;
        }
        for (PlayerInfo* pplayer : GetEverybody()) {
            const SideID command = m_pwaiting->GetCommandSide(pplayer->ShipID());
            const MissionInfo::TeamPick pick = m_pwaiting->GetTeamPick(pplayer->ShipID());
            const SideID picked = command != NA ? command : pick.sideID;
            if (picked == NA ? side == SIDE_TEAMLOBBY : picked == side)
                (command == NA && !pick.bAccepted ? roster.asking : roster.players).push_back(pplayer);
        }
        return roster;
    }

    std::vector<PlayerInfo*> GetEverybody() const
    {
        MissionInfo* pmission = m_pwaiting ? m_pwaiting : m_pmission;
        std::vector<PlayerInfo*> all;
        for (SideID side = -1; side < pmission->NumSides(); ++side) {
            const std::vector<PlayerInfo*> players = GetPlayers(pmission->GetSideInfo(side == -1 ? SIDE_TEAMLOBBY : side)->GetMemberList());
            all.insert(all.end(), players.begin(), players.end());
        }
        return all;
    }

    PlayerInfo* GetCommander(SideID side) const
    {
        const ShipID ship = m_pwaiting ? m_pwaiting->GetPickCommander(side) : m_pmission->SideLeaderShipID(side);
        return ship == NA ? nullptr : trekClient.FindPlayer(ship);
    }

    bool IsActive(SideID side) const
    {
        return !!m_pmission->SideActive(side);
    }

    SetupFacts GetFacts() const
    {
        SetupFacts facts;
        facts.minPerTeam = m_pmission->MinPlayersPerTeam();
        facts.maxPerTeam = m_pmission->MaxPlayersPerTeam();
        facts.maxImbalance = m_pmission->MaxImbalance();
        facts.bByRank = facts.maxImbalance == 0x7ffe;
        facts.bWaitingRoom = m_pwaiting != nullptr;
        int highest = 1, sum = 0;
        for (SideID side = 0; side < m_pmission->NumSides(); ++side) {
            if (!IsActive(side))
                continue;
            SetupTeam team;
            for (PlayerInfo* pplayer : GetRoster(side).players) {
                const int rank = GetRankFor(pplayer);
                team.rank += rank;
                highest = std::max(highest, rank);
            }
            sum += team.rank;
            team.cPlayers = m_pwaiting ? (int)GetRoster(side).players.size() : m_pmission->SideNumPlayers(side);
            team.bReady = m_pmission->SideReady(side) && team.cPlayers >= facts.minPerTeam;
            team.bCommander = GetCommander(side) != nullptr;
            facts.cPlayers += team.cPlayers;
            facts.teams.push_back(team);
        }
        facts.rankThreshold = GetSetupRankThreshold(highest, sum, m_pmission->NumPlayers());
        if (m_pwaiting) {
            facts.cPlayers = 0;
            facts.bReadyCheck = m_pwaiting->IsReadyCheckRunning();
            for (PlayerInfo* pplayer : GetEverybody()) {
                ++facts.cPlayers;
                facts.cReady += m_pwaiting->IsReadyForMatch(pplayer->ShipID()) ? 1 : 0;
            }
        }
        return facts;
    }

    // Under the checks
    std::string GetStatus(const std::vector<SetupCheck>& checks) const
    {
        if (m_pwaiting) {
            if (const int seconds = m_pwaiting->GetMatchCount())
                return "The match starts in " + GetSetupTime(seconds);
            if (const int seconds = m_pwaiting->GetReadyCheckSeconds())
                return "Ready check: " + GetSetupTime(seconds) + " left";
            if (const int seconds = m_pwaiting->GetAutoStartSeconds())
                return "The match starts in " + GetSetupTime(seconds);
            return m_pwaiting->HasMissedReadyCheck() ? "The match didn't start: you weren't ready" : "Waiting for players";
        }
        if (m_pmission->InProgress())
            return "The game is running";
        if (m_pmission->GetStage() == STAGE_STARTING || (m_pmission->GetMissionParams().bAutoRestart && m_pmission->GetStage() == STAGE_NOTSTARTED))
            return "The game starts in " + GetSetupTime(std::max(0, int(m_pmission->GetMissionParams().timeStart - Time::Now()) + 1));
        if (m_pmission->GetStage() == STAGE_OVER)
            return "The game was canceled";
        const bool bDone = std::all_of(checks.begin(), checks.end(), [](const SetupCheck& check) { return check.bDone; });
        return bDone ? "Everything is ready" : "Waiting for what is still open";
    }
};

// What a game type sets (GameType::Apply), to see how far other settings are from it
static std::vector<float> GetTypeValues(const MissionParams& params)
{
    return { (float)params.bAllowDevelopments, (float)params.bInvulnerableStations, (float)params.bEjectPods, (float)params.iLives,
        params.fGoalTeamMoney, (float)params.iGoalConquestPercentage, (float)params.nGoalFlagsCount, (float)params.nGoalArtifactsCount,
        (float)params.nGoalTeamKills, (float)params.iGoalTerritoryPercentage, params.dtGameLength, (float)params.bExperimental, (float)params.mmMapType };
}

static std::vector<TRef<GameType>> GetTypes()
{
    std::vector<TRef<GameType>> types;
    for (TList<TRef<GameType>>::Iterator iter(GameType::GetGameTypes()); !iter.End(); iter.Next())
        types.push_back(iter.Value());
    return types;
}

//////////////////////////////////////////////////////////////////////////////
//
// NewSetupScreen
//
//////////////////////////////////////////////////////////////////////////////

class NewSetupScreen : public Screen {
private:
    enum { c_cCardLines = 4 };  // of players that each card has room for at least
    enum { c_cChoices = 18 };   // that a menu has room for
    enum { c_tabMatch, c_tabAdvanced, c_tabTeams, c_tabMap = 3, c_tabFeatures = 4 };

    static int              s_tabSettings;  // which settings tab opens
    TRef<ClassicTeams>      m_pteams;       // one of these two, for the tab that is open
    TRef<ClassicSettings>   m_psettings;
    int                     m_tab;
    SetupList               m_featureCards, m_features;
    SetupList               m_mapLists[2], m_mapTools;
    MapSource               m_mapSource = MapSource::Classic;
    TRef<SimpleModifiableValue<bool>> m_pbMapSources = new SimpleModifiableValue<bool>(false);
    TRef<SimpleModifiableValue<bool>> m_pbMapVersions = new SimpleModifiableValue<bool>(false);
    int                     m_mapFilter = 0;
    bool                    m_bByAlephs = false;
    std::vector<SetupMapRow> m_maps;
    int                     m_mapTeams = -1, m_mapOption = -1, m_mapVersion = -1;
    bool                    m_bMapChange = false;
    SetupList               m_presets, m_settingRows, m_sectors, m_links;
    MissionParams           m_paramsMap;    // of the map that shows
    bool                    m_bHasMap = false;
    SetupReader             m_reader;
    const bool              m_bPanel;       // in the hangar, which has the chat and its keys then
    TRef<Image>             m_pimage;
    NextFrameCall           m_nextFrame;    // a click may take this screen away, so that never happens while the script is still busy
    SetupList               m_checks, m_cards, m_people, m_buttons, m_channels;
    std::map<std::string, ScriptText> m_texts;
    std::map<std::string, ScriptNumber> m_numbers;
    TRef<ChatPanel>         m_pchat;
    ChatPanelInfo           m_chatInfo;
    ChatPanelReader         m_chatReader;
    std::vector<std::function<void()>> m_buttonActions;
    ShipID                  m_shipSelected = NA;
    int                     m_typeNearest = 0;
    std::shared_ptr<bool>   m_palive = std::make_shared<bool>(true);
    Time                    m_timeRead;

    // For a menu, which can stay open longer than this screen
    std::function<void(int)> WhileAlive(const std::function<void(int)>& fn)
    {
        return [palive = std::weak_ptr<bool>(m_palive), fn](int index) {
            if (palive.lock())
                fn(index);
        };
    }

    void Defer(const std::function<void()>& fn)
    {
        m_nextFrame.For([this, fn]() {
            m_nextFrame.Forget(); // first, as this screen may be gone after it
            GetWindow()->StopTypingInSetup(); // a click on something else, or on the other line
            m_timeRead = Time::Now() - 1.0f; // what it does shows at once
            fn();
        })();
    }

    SetupList::Clicked MakeClicked(const std::function<void(const std::string&, int)>& fn)
    {
        return [this, fn](const std::string& strClick, int id) { Defer([fn, strClick, id]() { fn(strClick, id); }); };
    }

    bool IsWaitingRoom() const { return m_reader.GetWaitingRoom() != nullptr; }

    PlayerInfo* GetSelected() const
    {
        return m_shipSelected == NA ? nullptr : trekClient.FindPlayer(m_shipSelected);
    }

    void Select(ShipID ship)
    {
        m_shipSelected = ship == m_shipSelected ? NA : ship; // a second click lets go again
        m_pteams->SelectPlayer(m_shipSelected);
    }

    // The team that we play on: after a waiting room the one we command or picked. SIDE_TEAMLOBBY for none
    SideID GetOurTeam() const
    {
        MissionInfo* pwaiting = m_reader.GetWaitingRoom();
        if (!pwaiting)
            return trekClient.GetSideID();
        const SideID command = pwaiting->GetCommandSide(trekClient.GetShipID());
        const SideID picked = command != NA ? command : pwaiting->GetTeamPick(trekClient.GetShipID()).sideID;
        return picked == NA ? SIDE_TEAMLOBBY : picked;
    }

    bool AreWeCommander() const
    {
        const SideID side = GetOurTeam();
        return side != SIDE_TEAMLOBBY && m_reader.GetCommander(side) == trekClient.MyPlayerInfo();
    }

    // A menu, in pages if there are too many
    void Choose(const std::vector<std::string>& labels, int now, const std::function<void(int)>& fn, int page)
    {
        const SetupPage shown = GetSetupPage((int)labels.size(), page, c_cChoices);
        std::vector<std::string> some(labels.begin() + shown.first, labels.begin() + shown.first + shown.count);
        if (shown.bMore)
            some.push_back("More...");
        GetWindow()->ShowChoices(some, now - shown.first, WhileAlive([this, labels, now, fn, page, shown](int index) {
            if (index == shown.count)
                Defer([this, labels, now, fn, page]() { Choose(labels, now, fn, page + 1); });
            else {
                fn(shown.first + index);
                m_timeRead = Time::Now() - 1.0f;
            }
        }));
    }

    void Choose(const std::vector<std::string>& labels, int now, const std::function<void(int)>& fn)
    {
        Choose(labels, now, fn, GetSetupPageOf(now, c_cChoices));
    }

    //
    // What the clicks do
    //

    void OpenTab(int tab)
    {
        if (m_pteams) {
            if (tab != c_tabTeams) {
                s_tabSettings = tab;
                m_pteams->Press(TeamsAct::Settings);
            }
        } else if (tab != c_tabTeams)
            m_tab = s_tabSettings = tab;
        else if (m_psettings->HasChanges())
            m_psettings->Save(true); // which goes there when the server has them
        else
            m_psettings->ShowTeams();
    }

    void OnSetting(int index)
    {
        const std::vector<SetupSetting> settings = m_psettings->GetSettings();
        if (settings[index].bSwitch)
            m_psettings->ChooseSetting(index, 0);
        else
            Choose(settings[index].options, settings[index].now, [this, index](int option) { m_psettings->ChooseSetting(index, option); });
    }

    void OnCard(const std::string& strClick, SideID side)
    {
        if (strClick == "Switch")
            m_pteams->SwitchTeam(side);
        else if (strClick == "Settings")
            m_pteams->Press(TeamsAct::TeamSettings);
        else if (strClick == "Join") {
            if (IsWaitingRoom())
                GetWindow()->PickTeam(side == GetOurTeam() ? NA : side);
            else
                m_pteams->Join(side == GetOurTeam() ? SIDE_TEAMLOBBY : side);
        } else if (strClick == "Command" && IsWaitingRoom())
            GetWindow()->SetCommandWish(!m_reader.GetWaitingRoom()->HasVolunteered(trekClient.GetShipID()));
        else if (strClick == "Allies")
            ChooseAllies(side);
    }

    void ChooseAllies(SideID side)
    {
        MissionInfo* pmission = m_reader.GetMission();
        std::vector<std::string> labels = { "No allies" };
        std::vector<SideID> sides = { NA };
        int now = 0;
        for (SideID other = 0; other < pmission->NumSides(); ++other) {
            if (other == side || !m_reader.IsActive(other))
                continue;
            if (now == 0 && pmission->SideAllies(side) != NA && pmission->SideAllies(side) == pmission->SideAllies(other))
                now = (int)labels.size();
            labels.push_back("With " + GetTeamName(pmission, other));
            sides.push_back(other);
        }
        Choose(labels, now, [this, side, sides](int index) { m_pteams->ChooseAlly(side, sides[index]); });
    }

    void ChooseWing()
    {
        std::vector<std::string> labels;
        for (WingID wing = 0; wing < c_widMax; ++wing)
            labels.push_back(c_pszWingName[wing]);
        Choose(labels, trekClient.GetShip()->GetWingID(), [this](int wing) { m_pteams->SetWing(wing); });
    }

    // Accept or reject, for the chosen player if they ask, else for the first who does
    void Answer(bool bAccept)
    {
        const std::vector<PlayerInfo*> asking = m_reader.GetRoster(GetOurTeam()).asking;
        if (asking.empty())
            return;
        const auto found = std::find(asking.begin(), asking.end(), GetSelected());
        PlayerInfo* pplayer = found == asking.end() ? asking.front() : *found;
        m_shipSelected = NA;
        if (IsWaitingRoom()) {
            GetWindow()->AnswerPick(pplayer, bAccept);
            return;
        }
        m_pteams->SelectPlayer(pplayer->ShipID());
        if (bAccept)
            m_pteams->AcceptPlayer();
        else
            m_pteams->RejectPlayer();
        m_pteams->SelectPlayer(NA);
    }

    void OnNews(bool bYes)
    {
        if (m_texts["Setup yes"]->GetValue() == ZString("Accept"))
            Answer(bYes);
        else if (IsWaitingRoom())
            GetWindow()->PickTeam(NA);
        else
            m_pteams->CancelJoin();
    }

    void OnReady()
    {
        if (IsWaitingRoom()) {
            if (GetWindow()->CanConfirmReady())
                GetWindow()->ConfirmReady();
        } else if (m_pteams)
            m_pteams->Press(TeamsAct::TeamReady);
    }

    // The settings only have one after a waiting room. Without one, the Teams tab has it, as the classic screens do
    void OnStart()
    {
        if (m_pteams)
            m_pteams->Press(TeamsAct::Start);
        else
            GetWindow()->StartMatch(); // which saves what was changed first
    }

    void OnLeave()
    {
        if (m_pteams)
            m_pteams->Press(TeamsAct::Leave);
        else if (IsWaitingRoom())
            GetWindow()->CloseGameSetup();
        else
            m_psettings->ShowTeams();
    }

    //
    // What shows
    //

    void SetValue(const std::string& strName, const std::string& strText) { SetText(m_texts[strName], strText); }
    void SetValue(const std::string& strName, float value) { SetNumber(m_numbers[strName], value); }
    void SetValue(const std::string& strName, SetupButton button) { SetNumber(m_numbers[strName], (float)button); }

    void ReadCards()
    {
        MissionInfo* pmission = m_reader.GetMission();
        MissionInfo* pwaiting = m_reader.GetWaitingRoom();
        PlayerInfo* pme = trekClient.MyPlayerInfo();
        const SideID ours = GetOurTeam();
        const bool bAllies = m_pteams->CanChooseAllies();

        std::vector<SideID> sides;
        std::vector<SetupRoster> rosters;
        std::vector<int> counts;
        for (SideID side = 0; side < pmission->NumSides(); ++side) {
            sides.push_back(side);
            rosters.push_back(m_reader.GetRoster(side));
            counts.push_back((int)(rosters.back().players.size() + rosters.back().asking.size()));
        }
        const std::vector<SetupPlace> places = PlaceSetupCards(counts, c_cCardLines);

        std::vector<SetupItem> cards, people;
        auto fnAddPlayer = [&](PlayerInfo* pplayer, bool bAsking, SideID side, int column, int line, const SetupPlace* pplace) {
            const bool bLobby = side == SIDE_TEAMLOBBY;
            const bool bCommander = !bLobby && m_reader.GetCommander(side) == pplayer;
            const bool bReady = pwaiting ? pwaiting->IsReadyForMatch(pplayer->ShipID()) : pplayer->IsReady();
            const WingID wing = pplayer->GetShip() ? pplayer->GetShip()->GetWingID() : NA;
            SetupItem item;
            item.id = pplayer->ShipID();
            item.fixed["Column"] = (float)column;
            item.fixed["Line"] = (float)line;
            item.fixed["Row"] = pplace ? (float)pplace->row : -1.0f; // -1: under the teams
            item.fixed["Lines above"] = pplace ? (float)pplace->cLinesAbove : 0.0f;
            item.fixed["Me"] = pplayer == pme ? 1.0f : 0.0f;
            item.texts["Name"] = GetText(pplayer->CharacterName());
            item.texts["Rank"] = std::to_string((int)pplayer->GetPersistScore(NA).GetRank());
            item.texts["Note"] = bAsking ? "asks to join" : bCommander ? "commander" : !pwaiting && !bReady ? "away"
                : wing >= 0 && wing < c_widMax && !pwaiting && !bLobby ? c_pszWingName[wing] : "";
            item.numbers["Mark"] = bAsking ? 2.0f : pwaiting && pwaiting->IsReadyCheckRunning() && !bReady ? 0.0f : bReady ? 1.0f : 0.0f;
            item.numbers["Selected"] = pplayer->ShipID() == m_shipSelected ? 1.0f : 0.0f;
            item.clicks = { "Click" };
            people.push_back(item);
        };

        for (size_t i = 0; i < sides.size(); ++i) {
            const SideID side = sides[i];
            const bool bOurs = side == ours;
            const bool bActive = m_reader.IsActive(side);
            PlayerInfo* pcommander = m_reader.GetCommander(side);
            IcivilizationIGC* pfaction = trekClient.GetCore()->GetCivilization(m_pteams->GetFaction(side));
            const Color color = GetTeamColor(side);
            int rank = 0;
            for (PlayerInfo* pplayer : rosters[i].players)
                rank += GetRankFor(pplayer);

            SetupItem card;
            card.id = side;
            card.fixed = { { "Column", (float)places[i].column }, { "Row", (float)places[i].row }, { "Lines", (float)places[i].cLines },
                { "Lines above", (float)places[i].cLinesAbove }, { "Columns", (float)GetSetupColumns((int)sides.size()) },
                { "Red", color.R() }, { "Green", color.G() }, { "Blue", color.B() } };
            card.texts["Name"] = GetTeamName(pmission, side);
            card.texts["Count"] = !bActive ? "Not in this game" : std::to_string(rosters[i].players.size()) + (pwaiting ? " picked" : " of "
                + std::to_string((int)pmission->MaxPlayersPerTeam())) + ", rank " + std::to_string(rank)
                + (pmission->SideAllies(side) != NA ? ", allied" : "");
            card.texts["Faction"] = pfaction ? pfaction->GetName() : "";
            card.texts["Commander"] = pcommander ? GetText(pcommander->CharacterName()) : "No commander yet";
            card.numbers["Active"] = bActive ? 1.0f : 0.0f;
            card.numbers["Ours"] = bOurs ? 1.0f : 0.0f;
            card.numbers["Switch state"] = (float)m_pteams->GetTeamSwitch(side);
            card.numbers["Settings state"] = (float)(bOurs ? m_pteams->GetAct(TeamsAct::TeamSettings) : SetupButton::Hidden);
            card.numbers["Allies state"] = (float)GetSetupButton(bAllies && bActive, true);

            const bool bVolunteered = pwaiting && pwaiting->HasVolunteered(pme->ShipID());
            card.texts["Command label"] = bVolunteered ? "Step down" : "I'll command";
            card.numbers["Command state"] = (float)GetSetupButton(pwaiting && bActive && (bVolunteered ? bOurs : !pcommander && GetWindow()->CanVolunteer()), true);

            const bool bRefused = pwaiting && pwaiting->GetTeamPick(pme->ShipID()).IsRefused(side);
            card.texts["Join label"] = bOurs ? (pwaiting ? "Any team" : "Leave team") : pwaiting ? (bRefused ? "Refused" : "Pick this team") : "Join";
            card.numbers["Join state"] = (float)(pwaiting ? GetSetupButton(bActive && !(bOurs && AreWeCommander()), !bRefused && !AreWeCommander())
                : GetSetupButton(bActive, CanPress(m_pteams->GetJoin(bOurs ? SIDE_TEAMLOBBY : side))));
            card.clicks = { "Switch", "Settings", "Join", "Command", "Allies" };
            cards.push_back(card);

            int line = 0;
            for (PlayerInfo* pplayer : rosters[i].players)
                fnAddPlayer(pplayer, false, side, places[i].column, line++, &places[i]);
            for (PlayerInfo* pplayer : rosters[i].asking)
                fnAddPlayer(pplayer, true, side, places[i].column, line++, &places[i]);
        }

        const std::vector<PlayerInfo*> others = m_reader.GetRoster(SIDE_TEAMLOBBY).players;
        const int cColumns = GetSetupColumns((int)sides.size());
        for (size_t i = 0; i < others.size(); ++i)
            fnAddPlayer(others[i], false, SIDE_TEAMLOBBY, (int)i % cColumns, (int)i / cColumns, nullptr);

        m_cards.Set(cards);
        m_people.Set(people);
        const SetupPlace last = places.empty() ? SetupPlace() : places.back();
        SetValue("Setup rows", places.empty() ? 0.0f : last.row + 1.0f);
        SetValue("Setup lines", (float)(last.cLinesAbove + last.cLines));
        SetValue("Setup columns", (float)cColumns);
        SetValue("Setup others", (float)others.size());
        SetValue("Setup others title", std::string(others.empty() ? "" : pwaiting ? "Any team" : "Not on a team"));
    }

    void ReadNews()
    {
        MissionInfo* pmission = m_reader.GetMission();
        const SideID ours = GetOurTeam();
        SetupNewsFacts facts;
        facts.bWaitingRoom = IsWaitingRoom();
        facts.bOnTeam = ours != SIDE_TEAMLOBBY;
        facts.bCommander = AreWeCommander();
        if (facts.bOnTeam)
            facts.strOurTeam = GetTeamName(pmission, ours);
        if (facts.bCommander) {
            const std::vector<PlayerInfo*> asking = m_reader.GetRoster(ours).asking;
            facts.cAsking = (int)asking.size();
            if (!asking.empty()) {
                const auto found = std::find(asking.begin(), asking.end(), GetSelected());
                facts.strAsker = GetText((found == asking.end() ? asking.front() : *found)->CharacterName());
            }
        }
        if (MissionInfo* pwaiting = m_reader.GetWaitingRoom()) {
            const MissionInfo::TeamPick pick = pwaiting->GetTeamPick(trekClient.GetShipID());
            PlayerInfo* pfriend = pick.shipidFriend == NA ? nullptr : trekClient.FindPlayer(pick.shipidFriend);
            if (pick.sideID != NA)
                (pick.bAccepted ? facts.strPicked : facts.strWaitsFor) = GetTeamName(pmission, pick.sideID);
            if (pfriend)
                facts.strFriend = GetText(pfriend->CharacterName());
        } else if (m_pteams->GetSideToJoin() != NA && m_pteams->GetSideToJoin() != SIDE_TEAMLOBBY)
            facts.strWaitsFor = GetTeamName(pmission, m_pteams->GetSideToJoin());

        const SetupNews news = GetSetupNews(facts);
        SetValue("Setup news", news.strText);
        SetValue("Setup yes", news.strYes);
        SetValue("Setup no", news.strNo);
    }

    void ReadButtons()
    {
        const int cColumns = 4;
        std::vector<SetupItem> items;
        m_buttonActions.clear();
        auto fnAdd = [&](const std::string& strLabel, SetupButton state, const std::function<void()>& fn) {
            if (state == SetupButton::Hidden)
                return;
            SetupItem item;
            item.id = (int)items.size();
            item.fixed = { { "Column", (float)(items.size() % cColumns) }, { "Row", (float)(items.size() / cColumns) } };
            item.texts["Label"] = strLabel;
            item.numbers["State"] = (float)state;
            item.clicks = { "Click" };
            items.push_back(item);
            m_buttonActions.push_back(fn);
        };
        auto fnAddAct = [&](const std::string& strLabel, TeamsAct act) {
            fnAdd(strLabel, m_pteams->GetAct(act), [this, act]() { m_pteams->Press(act); });
        };

        PlayerInfo* pme = trekClient.MyPlayerInfo();
        PlayerInfo* pselected = GetSelected();
        MissionInfo* pwaiting = m_reader.GetWaitingRoom();
        const bool bOwner = pme->IsMissionOwner();
        if (pselected && pselected != pme) {
            const ShipID ship = m_shipSelected;
            auto fnFor = [ship](const std::function<void(PlayerInfo*)>& fn) {
                return [ship, fn]() { if (PlayerInfo* pplayer = trekClient.FindPlayer(ship)) fn(pplayer); };
            };
            if (pwaiting) {
                fnAdd("Accept", GetSetupButton(GetWindow()->CanAcceptPick(pselected), true), fnFor([](PlayerInfo* p) { GetWindow()->AnswerPick(p, true); }));
                fnAdd("Reject", GetSetupButton(GetWindow()->CanRejectPick(pselected), true), fnFor([](PlayerInfo* p) { GetWindow()->AnswerPick(p, false); }));
                fnAdd("Join as friend", GetSetupButton(!AreWeCommander(), true), fnFor([](PlayerInfo* p) { GetWindow()->JoinFriend(p); }));
                fnAdd("Give command", GetSetupButton(GetWindow()->CanHandOverCommand(pselected), true), fnFor([](PlayerInfo* p) { GetWindow()->MakeLeader(p); }));
                fnAdd("Make owner", GetSetupButton(GetWindow()->CanMakeOwner(pselected), true), fnFor([](PlayerInfo* p) { GetWindow()->MakeOwner(p); }));
            } else if (AreWeCommander()) {
                const bool bAsks = m_reader.GetMission()->FindRequest(trekClient.GetSideID(), ship);
                const bool bOurs = pselected->SideID() == trekClient.GetSideID();
                fnAdd("Accept", GetSetupButton(bAsks, true), [this]() { Answer(true); });
                fnAdd("Reject", GetSetupButton(bAsks, true), [this]() { Answer(false); });
                fnAdd("Remove", GetSetupButton(bOurs, true), [this]() { m_pteams->RejectPlayer(); });
                fnAdd("Give command", GetSetupButton(bOurs, true), [this]() { m_shipSelected = NA; m_pteams->MakeLeader(); });
            }
            fnAdd("Mute", GetSetupButton(true, true, pselected->GetMute()), fnFor([](PlayerInfo* p) { p->SetMute(!p->GetMute()); }));
        }

        fnAddAct("Lock lobby", TeamsAct::LockLobby);
        fnAddAct("Lock teams", TeamsAct::LockTeams);
        if (pwaiting) {
            const SideID command = pwaiting->GetCommandSide(pme->ShipID());
            const bool bAuto = pwaiting->IsPickAutoAccept(command);
            fnAdd("Auto accept", GetSetupButton(command != NA, true, bAuto), [bAuto]() { GetWindow()->SetPickAutoAccept(!bAuto); });
        } else
            fnAddAct("Auto accept", TeamsAct::AutoAccept);
        fnAddAct("Away", TeamsAct::Away);
        fnAddAct("Balance by rank", TeamsAct::Balance);
        fnAddAct("Clear teams", TeamsAct::ToLobby);
        const WingID wing = trekClient.GetShip()->GetWingID();
        fnAdd(std::string("Wing: ") + (wing >= 0 && wing < c_widMax ? c_pszWingName[wing] : "none"),
            GetSetupButton(trekClient.GetSideID() != SIDE_TEAMLOBBY, true), [this]() { ChooseWing(); });
        fnAddAct("Discord voice", TeamsAct::Discord);
        m_buttons.Set(items);
        SetValue("Setup button rows", (float)((items.size() + cColumns - 1) / cColumns));

        SetValue("Setup note", !pselected || pselected == pme ? std::string(bOwner ? "You own this game" : "")
            : GetText(pselected->CharacterName()) + (m_bPanel ? " is chosen" : " is chosen: what you type goes to them"));
    }

    void ReadChecks()
    {
        const std::vector<SetupCheck> checks = GetSetupChecks(m_reader.GetFacts());
        std::vector<SetupItem> items;
        for (const SetupCheck& check : checks) {
            SetupItem item;
            item.id = (int)items.size();
            item.fixed["Column"] = (float)items.size();
            item.texts = { { "Label", check.strLabel }, { "Value", check.strValue } };
            item.numbers["Done"] = check.bDone ? 1.0f : 0.0f;
            items.push_back(item);
        }
        m_checks.Set(items);
        SetValue("Setup checks title", GetSetupChecksTitle(checks));
        const bool bUnsaved = m_psettings && m_psettings->HasChanges() && GetWindow()->CanStartMatch();
        SetValue("Setup status", bUnsaved ? std::string("Start saves your changes first") : m_reader.GetStatus(checks));

        SetValue("Setup start", m_pteams ? m_pteams->GetAct(TeamsAct::Start)
            : GetSetupButton(IsWaitingRoom() && trekClient.MyPlayerInfo()->IsMissionOwner(), GetWindow()->CanStartMatch()));
        SetValue("Setup start label", std::string(IsWaitingRoom() ? "Start the match now" : "Start the game"));
        if (MissionInfo* pwaiting = m_reader.GetWaitingRoom()) {
            const bool bReady = pwaiting->IsReadyForMatch(trekClient.GetShipID());
            SetValue("Setup ready", GetSetupButton(pwaiting->IsReadyCheckRunning() || pwaiting->HasMissedReadyCheck(), GetWindow()->CanConfirmReady(), bReady));
            SetValue("Setup ready label", std::string(bReady ? "You're ready" : "I'm ready"));
        } else {
            const SetupButton ready = m_pteams ? m_pteams->GetAct(TeamsAct::TeamReady) : SetupButton::Hidden;
            SetValue("Setup ready", ready);
            SetValue("Setup ready label",
                std::string(ready == SetupButton::EnabledOn || ready == SetupButton::DisabledOn ? "Your team is ready" : "Team ready"));
        }
    }

    void ReadChat()
    {
        static const char* const names[] = { "All", "Team", "Leaders" };
        const int channel = m_pteams ? m_pteams->GetChatChannel() : -1;
        std::vector<SetupItem> items;
        for (int i = 0; m_pteams && i < (trekClient.MyPlayerInfo()->IsTeamLeader() ? 3 : 2); ++i) {
            SetupItem item;
            item.id = i;
            item.fixed["Column"] = (float)i;
            item.texts["Label"] = names[i];
            item.numbers["State"] = i == channel ? 2.0f : m_pteams->HasUnread(i) ? 1.0f : 0.0f;
            item.clicks = { "Click" };
            items.push_back(item);
        }
        m_channels.Set(items);

        m_chatReader.ReadChat(m_chatInfo);
        PlayerInfo* pselected = GetSelected();
        m_chatInfo.strTyping = m_pteams ? m_pteams->GetTyped() : ZString();
        m_chatInfo.bTyping = !m_chatInfo.strTyping.IsEmpty();
        m_chatInfo.strTypingTo = pselected && pselected != trekClient.MyPlayerInfo() ? "To " + ZString(pselected->CharacterName()) + ":"
            : channel == 0 ? "To everyone:" : channel == 1 ? "To your team:" : "To the leaders:";
        m_pchat->SetInfo(m_chatInfo);
    }

    void ReadMapLists(const std::vector<SetupSetting>& settings, int teams, bool bCanChange)
    {
        int option = -1, version = -1;
        for (const SetupSetting& setting : settings) {
            if (setting.strLabel == "Map" || setting.strLabel == "Map size") {
                const bool bMap = setting.strLabel == "Map";
                (bMap ? option : version) = setting.now;
                SetValue(bMap ? "Setup current map" : "Setup current size",
                    setting.now >= 0 ? setting.options[setting.now] : setting.strValue);
            }
        }

        if (teams == m_mapTeams && option == m_mapOption && version == m_mapVersion && bCanChange == m_bMapChange)
            return;
        if (teams != m_mapTeams)
            m_maps = m_psettings->GetSetupMaps();
        if (teams != m_mapTeams || option != m_mapOption)
            m_mapSource = SourceOf(m_maps, option);
        m_mapTeams = teams;
        m_mapOption = option;
        m_mapVersion = version;
        m_bMapChange = bCanChange;
        ShowMapLists();
    }

    void ShowMapLists()
    {
        std::map<std::pair<int, int>, int> indices;
        for (int i = 0; i < (int)m_maps.size(); ++i)
            indices[{ m_maps[i].option, m_maps[i].version }] = i;
        const auto maps = MapsFrom(m_maps, m_mapSource);
        for (int group = 0; group < 2; ++group) {
            std::vector<SetupItem> items;
            for (const SetupMapRow& row : BrowseSetupMaps(maps, group, m_mapFilter, m_bByAlephs)) {
                SetupItem item;
                item.id = indices.at({ row.option, row.version });
                item.fixed["Row"] = (float)items.size();
                item.texts["Name"] = row.name;
                item.texts["Counts"] = std::to_string(row.sectors) + " / " + std::to_string(row.alephs);
                item.numbers["State"] = (float)GetSetupButton(true, m_bMapChange && row.available, IsSetupMap(row, m_mapOption, m_mapVersion));
                item.clicks = { "Click" };
                items.push_back(item);
            }
            m_mapLists[group].Set(items);
        }

        if (c_bSetupMapSort) {
            const bool bSources = HasSource(m_maps, MapSource::Modern);
            if (c_bSetupMapSource) {
                SetIfChanged<bool>(m_pbMapSources, bSources);
                SetIfChanged<bool>(m_pbMapVersions, ShowsVersions(m_maps, m_mapOption));
            }
            const char* labels[] = { "All", "Small", "Large", m_bByAlephs ? "Sort: alephs" : "Sort: sectors",
                "Small", "Large", "Classic maps", "Modern maps" };
            std::vector<SetupItem> tools;
            for (int id = 0; id < (c_bSetupMapSource ? 8 : 6); ++id) {
                SetupItem item;
                item.id = id;
                item.fixed["Slot"] = (float)id;
                item.texts["Label"] = labels[id];
                SetupButton state = GetSetupButton(true, true, id == m_mapFilter);
                if (id >= 6) {
                    state = GetSetupButton(bSources, true, m_mapSource == (id == 6 ? MapSource::Classic : MapSource::Modern));
                } else if (id >= 4) {
                    int index = FindSetupVersion(m_maps, m_mapOption, id - 4);
                    state = GetSetupButton(index >= 0, m_bMapChange && index >= 0 && m_maps[index].available, id - 4 == m_mapVersion);
                }
                item.numbers["State"] = (float)state;
                item.clicks = { "Click" };
                tools.push_back(item);
            }
            m_mapTools.Set(tools);
        }
    }

    void OnMapTool(int id)
    {
        if (!m_psettings || m_tab != c_tabMap || id < 0 || id > 7)
            return;
        if (id < 4 || id >= 6) {
            if (id >= 6) {
                if (!HasSource(m_maps, MapSource::Modern))
                    return;
                m_mapSource = id == 6 ? MapSource::Classic : MapSource::Modern;
            } else if (id == 3)
                m_bByAlephs = !m_bByAlephs;
            else
                m_mapFilter = id;
            ShowMapLists();
            return;
        }

        if (!m_psettings->CanChange())
            return;
        MissionParams params;
        m_psettings->GetParams(params);
        ReadMapLists(m_psettings->GetSettings(), params.nTeams, true);
        const int version = id - 4;
        const int index = FindSetupVersion(m_maps, m_mapOption, version);
        if (index < 0 || !m_maps[index].available || version == m_mapVersion)
            return;
        if (m_mapFilter != 0)
            m_mapFilter = SetupMapGroup(m_maps[index].sectors) + 1;
        m_psettings->PickSetupMap(m_mapOption, version);
    }

    void ReadSettings()
    {
        const std::vector<TRef<GameType>> types = GetTypes();
        const bool bCanChange = m_psettings->CanChange();
        const int type = m_psettings->GetGameType();
        MissionParams params;
        m_psettings->GetParams(params);

        if (c_bSetupFeatures && m_tab == c_tabFeatures) {
            static const char* const names[] = { "Classic", "Helium Run", "Your own" };
            static const char* const texts[] = { "All nine off", "On except research", "Turn each on or off" };
            const FeatureChoice choice = GetFeatureChoice(params.featuresChanged);
            std::vector<SetupItem> cards, features;
            for (int i = 0; i < 3; ++i) {
                SetupItem item;
                item.id = i;
                item.fixed["Column"] = (float)i;
                item.texts = { { "Name", names[i] }, { "Text", texts[i] } };
                item.numbers["State"] = (float)GetSetupButton(true, c_bSetupFeaturePicks && bCanChange && i < 2, i == (int)choice);
                item.clicks = { "Click" };
                cards.push_back(item);
            }
            m_featureCards.Set(cards);

            for (const SetupFeatureRow& row : GetSetupFeatures(params.featuresChanged)) {
                SetupItem item;
                item.id = (int)features.size();
                item.fixed = { { "Column", (float)row.column }, { "Row", (float)row.row }, { "Indent", row.indent ? 1.0f : 0.0f } };
                item.texts = { { "Name", row.name }, { "Text", row.text } };
                item.numbers["State"] = (float)GetSetupButton(true, CanPickFeature(params.featuresChanged, item.id, bCanChange), row.on);
                item.clicks = { "Click" };
                features.push_back(item);
            }
            m_features.Set(features);
        }

        std::vector<SetupItem> items;
        std::vector<std::vector<float>> values;
        for (const TRef<GameType>& ptype : types) {
            const int index = (int)items.size();
            MissionParams paramsType = params;
            ptype->Apply(paramsType);
            values.push_back(GetTypeValues(paramsType));
            SetupItem item;
            item.id = index;
            item.fixed = { { "Column", (float)(index % 3) }, { "Row", (float)(index / 3) } };
            item.texts["Label"] = GetText(ptype->GetName());
            item.numbers["State"] = (float)GetSetupButton(true, bCanChange, index == type);
            item.clicks = { "Click" };
            items.push_back(item);
        }
        m_presets.Set(items);

        const int nearest = type < (int)types.size() ? type : FindNearestType(GetTypeValues(params), values);
        const int cDifferences = CountDifferences(GetTypeValues(params), values[nearest]);
        SetValue("Setup differences", GetDifferencesText(cDifferences, GetText(types[nearest]->GetName()), params.featuresChanged != 0));
        SetValue("Setup back label", "Back to " + GetText(types[nearest]->GetName()));
        SetValue("Setup back", GetSetupButton(cDifferences > 0 && bCanChange, true));
        m_typeNearest = nearest;

        // On the Match tab they are one column, beside the map. On the other one each group has a heading, and the technology goes
        // under all of them.
        static const char* const headings[] = { "", "Winning", "Map and money", "Rules", "Technology" };
        const std::vector<SetupSetting> settings = m_psettings->GetSettings();
        if (c_bSetupMapGroups && m_tab == c_tabMap)
            ReadMapLists(settings, params.nTeams, bCanChange);
        std::vector<SetupItem> rows;
        int lines[5] = {}, cMost = 0;
        for (const SetupSetting& setting : settings)
            ++lines[setting.group];
        for (int group = SetupSetting::Winning; group <= SetupSetting::Rules; ++group)
            cMost = std::max(cMost, lines[group]);
        int next[5] = {};
        auto fnAddHeading = [&](int group, int column, int row) {
            SetupItem heading;
            heading.id = -1 - group;
            heading.fixed = { { "Column", (float)column }, { "Row", (float)row }, { "Kind", 0.0f } };
            heading.texts = { { "Label", headings[group] }, { "Value", "" } };
            heading.numbers["State"] = 0;
            heading.clicks = { "Click" };
            rows.push_back(heading);
        };
        if (m_tab == c_tabAdvanced) {
            for (int group = SetupSetting::Winning; group <= SetupSetting::Rules; ++group)
                fnAddHeading(group, group - SetupSetting::Winning, 0);
            fnAddHeading(SetupSetting::Technology, 0, cMost + 1);
        }
        for (size_t i = 0; i < settings.size(); ++i) {
            const SetupSetting& setting = settings[i];
            const int place = next[setting.group]++;
            if (m_tab == c_tabMap || m_tab == c_tabFeatures || (setting.group == SetupSetting::Match) != (m_tab == c_tabMatch))
                continue;
            const bool bTechnology = setting.group == SetupSetting::Technology;
            SetupItem item;
            item.id = (int)i;
            item.fixed["Column"] = (float)(m_tab == c_tabMatch ? 0 : bTechnology ? place % 3 : setting.group - SetupSetting::Winning);
            item.fixed["Row"] = (float)(m_tab == c_tabMatch ? place : bTechnology ? cMost + 2 + place / 3 : place + 1);
            item.fixed["Kind"] = setting.bSwitch ? 2.0f : 1.0f;
            item.texts["Label"] = setting.strLabel;
            item.texts["Value"] = setting.now >= 0 ? setting.options[setting.now] : setting.strValue;
            item.numbers["State"] = (float)GetSetupButton(true, setting.bEnabled, setting.bSwitch && setting.bOn);
            item.clicks = { "Click" };
            rows.push_back(item);
        }
        m_settingRows.Set(rows);

        // The script never gets the password itself
        const bool bName = m_psettings->CanChangeName();
        const char* szCaret = (GetTickCount() / 500) % 2 ? "|" : "";
        SetValue("Setup name", GetText(CensorBadWords(m_psettings->GetName())) + (m_psettings->IsTypingName() ? szCaret : ""));
        SetValue("Setup password", std::string(m_psettings->GetPasswordLength(), '*') + (m_psettings->IsTypingPassword() ? szCaret : ""));
        SetValue("Setup typing", m_psettings->IsTypingName() ? 1.0f : m_psettings->IsTypingPassword() ? 2.0f : 0.0f);
        SetValue("Setup name state", GetSetupButton(true, bName));
        SetValue("Setup save", GetSetupButton(m_psettings->CanChange(), m_psettings->HasChanges()));
        SetValue("Setup who", std::string(m_psettings->CanChange() ? (bName ? "" : "The server sets the name, the password and what is dim")
            : "Only the owner can change this, before the game starts"));
        SetValue("Setup map steps", GetSetupButton(m_psettings->CanChange(), true));

        params.strGameName[0] = params.strGamePassword[0] = '\0'; // the map stays the same while those are typed
        if (c_bSetupFeatures && c_bSetupFeaturePicks)
            params.featuresChanged = 0;
        if (!m_bHasMap || memcmp(&params, &m_paramsMap, sizeof(params)) != 0)
            ReadMap(params);
    }

    // Where the bases are when the match begins, as on the classic settings screen, for a box from 0 to 1 that is wider than high
    void ReadMap(const MissionParams& params)
    {
        m_bHasMap = true;
        memcpy(&m_paramsMap, &params, sizeof(params));

        const float aspectBox = 1.5f; // of the map in setup.lua
        std::vector<SetupItem> sectors, links;
        SetupMapCounts counts;
        ImissionPV mission(GetModeler());
        const char* szProblem = ImapPVMaker::IsValid(&params);
        if (!szProblem)
            szProblem = ImapPVMaker::Create(&params, &mission);
        if (!szProblem && mission.GetClusters()->n() > 0) {
            std::map<CMapPVCluster*, int> indices;
            std::vector<int> first, second;
            std::vector<std::pair<int, int>> alephs;
            float xMin = FLT_MAX, xMax = -FLT_MAX, yMin = FLT_MAX, yMax = -FLT_MAX;
            for (ClusterPVLink* plink = mission.GetClusters()->first(); plink != NULL; plink = plink->next()) {
                xMin = std::min(xMin, plink->data()->GetScreenX());
                xMax = std::max(xMax, plink->data()->GetScreenX());
                yMin = std::min(yMin, plink->data()->GetScreenY());
                yMax = std::max(yMax, plink->data()->GetScreenY());
            }
            const float height = std::max({ 0.001f, yMax - yMin, (xMax - xMin) / aspectBox }); // that the box shows
            auto fnX = [=](CMapPVCluster* pcluster) { return 0.5f + (pcluster->GetScreenX() - (xMin + xMax) / 2) / (height * aspectBox); };
            auto fnY = [=](CMapPVCluster* pcluster) { return 0.5f - (pcluster->GetScreenY() - (yMin + yMax) / 2) / height; };
            for (ClusterPVLink* plink = mission.GetClusters()->first(); plink != NULL; plink = plink->next()) {
                const int* rgcStations = plink->data()->GetStationsPerSide();
                const int* pcMost = std::max_element(rgcStations, rgcStations + c_cSidesMax);
                const Color color = *pcMost > 0 ? GetTeamColor((SideID)(pcMost - rgcStations)) : Color(0, 0, 0);
                SetupItem item;
                item.id = (int)sectors.size();
                if (c_bSetupMapCounts) {
                    indices.emplace(plink->data(), item.id);
                    if (params.nTeams == 2) {
                        if (rgcStations[0] > 0)
                            first.push_back(item.id);
                        if (rgcStations[1] > 0)
                            second.push_back(item.id);
                    }
                }
                item.fixed = { { "X", fnX(plink->data()) }, { "Y", fnY(plink->data()) }, { "Owned", *pcMost > 0 ? 1.0f : 0.0f },
                    { "Red", color.R() }, { "Green", color.G() }, { "Blue", color.B() } };
                sectors.push_back(item);
            }
            // All of them are one picture. One for each, as large as the map, filled the memory when a player went through the maps quickly
            SetupItem lines;
            int cLinks = 0;
            for (WarpPVLink* plink = mission.GetWarps()->first(); plink != NULL; plink = plink->next()) {
                CwarpPV* pwarp = plink->data();
                CwarpPV* pwarpTo = pwarp->GetDestination();
                if (!pwarpTo || pwarp->GetObjectID() <= pwarpTo->GetObjectID())
                    continue; // each link has a warp at both ends
                if (c_bSetupMapCounts) {
                    auto from = indices.find(pwarp->GetCluster());
                    auto to = indices.find(pwarpTo->GetCluster());
                    if (from != indices.end() && to != indices.end())
                        alephs.emplace_back(from->second, to->second);
                }
                const std::string strLink = std::to_string(++cLinks);
                lines.fixed["X1 " + strLink] = fnX(pwarp->GetCluster());
                lines.fixed["Y1 " + strLink] = fnY(pwarp->GetCluster());
                lines.fixed["X2 " + strLink] = fnX(pwarpTo->GetCluster());
                lines.fixed["Y2 " + strLink] = fnY(pwarpTo->GetCluster());
            }
            if (cLinks > 0) {
                lines.id = 0;
                lines.fixed["Count"] = (float)cLinks;
                links.push_back(lines);
            }
            if (c_bSetupMapCounts)
                counts = CountSetupMap((int)sectors.size(), alephs, first, second);
        }
        m_sectors.Set(sectors);
        m_links.Set(links);
        SetValue("Setup map problem", std::string(sectors.empty() ? "No picture of this map" : ""));
        if (c_bSetupMapCounts)
            SetValue("Setup map counts", SetupMapText(counts));
    }

    void Read()
    {
        if (m_shipSelected != NA && !GetSelected())
            m_shipSelected = NA;
        if (m_pteams)
            m_pteams->KeepOurTeam();

        MissionInfo* pmission = m_reader.GetMission();
        SetValue("Setup title", GetText(CensorBadWords(ZString(pmission->Name()))));
        SetValue("Setup subtitle", std::string("Core ") + pmission->GetIGCStaticFile());
        SetValue("Setup tab", (float)m_tab);
        SetValue("Setup leave label", std::string(IsWaitingRoom() ? "Back to the waiting room" : m_pteams ? "Leave the game" : "Back to the teams"));
        SetValue("Setup results", m_pteams ? m_pteams->GetAct(TeamsAct::Results) : SetupButton::Hidden);
        if (m_pteams) {
            ReadCards();
            ReadNews();
            ReadButtons();
        } else
            ReadSettings();
        ReadChecks();
        if (m_bPanel)
            SetValue("Setup live", GetWindow()->IsShowingLiveBase() ? 1.0f : 0.0f);
        else
            ReadChat();
        m_timeRead = Time::Now();
    }

public:
    NewSetupScreen(ClassicTeams* pteams, ClassicSettings* psettings, MissionInfo* pmissionSetup) :
        m_pteams(pteams),
        m_psettings(psettings),
        m_tab(pteams ? c_tabTeams : s_tabSettings),
        m_reader(pmissionSetup),
        m_bPanel(pmissionSetup && GetWindow()->WantsSetupInHangar()),
        m_pchat(new ChatPanel(ChatPanelInfo()))
    {
    }

    ~NewSetupScreen()
    {
        m_nextFrame.Forget();
    }

    bool Draw(UiEngine& uiEngine)
    {
        ScriptValues values;
        for (const char* szName : { "Setup title", "Setup subtitle", "Setup leave label", "Setup news", "Setup yes", "Setup no", "Setup note",
                "Setup others title", "Setup checks title", "Setup status", "Setup start label", "Setup ready label", "Setup differences",
                "Setup back label", "Setup name", "Setup password", "Setup who", "Setup map problem" })
            m_texts[szName] = MakeText(values, szName);
        if (c_bSetupMapCounts)
            m_texts["Setup map counts"] = MakeText(values, "Setup map counts");
        for (const char* szName : { "Setup rows", "Setup lines", "Setup columns", "Setup others", "Setup button rows", "Setup start", "Setup ready", "Setup results",
                "Setup tab", "Setup back", "Setup typing", "Setup name state", "Setup save", "Setup map steps", "Setup live" })
            m_numbers[szName] = MakeNumber(values, szName);
        m_checks.AddTo(values, "Setup checks", nullptr);
        m_cards.AddTo(values, "Setup cards", MakeClicked([this](const std::string& strClick, int id) { OnCard(strClick, (SideID)id); }));
        m_people.AddTo(values, "Setup people", MakeClicked([this](const std::string&, int id) { Select((ShipID)id); }));
        m_buttons.AddTo(values, "Setup buttons", MakeClicked([this](const std::string&, int id) {
            if (id < (int)m_buttonActions.size()) {
                const std::function<void()> fn = m_buttonActions[id]; // it may read the buttons again
                fn();
            }
        }));
        m_channels.AddTo(values, "Setup channels", MakeClicked([this](const std::string&, int id) {
            m_shipSelected = NA;
            m_pteams->SetChatChannel(id);
        }));
        if (c_bSetupFeatures) {
            if (c_bSetupFeaturePicks)
                SetText(MakeText(values, "Setup feature limits"), "Research and drone rides are saved choices only.");
            m_featureCards.AddTo(values, "Setup feature cards", MakeClicked([this](const std::string&, int id) {
                if (m_psettings && m_tab == c_tabFeatures)
                    m_psettings->PickFeatures(true, id);
            }));
            m_features.AddTo(values, "Setup features", MakeClicked([this](const std::string&, int id) {
                if (m_psettings && m_tab == c_tabFeatures)
                    m_psettings->PickFeatures(false, id);
            }));
        }
        m_presets.AddTo(values, "Setup presets", MakeClicked([this](const std::string&, int id) { m_psettings->ChooseGameType(id); }));
        m_settingRows.AddTo(values, "Setup settings", MakeClicked([this](const std::string&, int id) { OnSetting(id); }));
        if (c_bSetupMapGroups) {
            for (const char* szName : { "Setup current map", "Setup current size" })
                m_texts[szName] = MakeText(values, szName);
            auto fnPick = MakeClicked([this](const std::string&, int id) {
                if (!m_psettings || m_tab != c_tabMap || id < 0 || id >= (int)m_maps.size() || !m_maps[id].available)
                    return;
                m_psettings->PickSetupMap(m_maps[id].option, m_maps[id].version);
            });
            m_mapLists[0].AddTo(values, "Setup small maps", fnPick);
            m_mapLists[1].AddTo(values, "Setup large maps", fnPick);
            if (c_bSetupMapSource) {
                values["Setup map sources"] = Expose<bool>(m_pbMapSources);
                values["Setup map versions"] = Expose<bool>(m_pbMapVersions);
            }
            if (c_bSetupMapSort)
                m_mapTools.AddTo(values, "Setup map tools", MakeClicked([this](const std::string&, int id) { OnMapTool(id); }));
        }
        m_sectors.AddTo(values, "Setup sectors", nullptr);
        m_links.AddTo(values, "Setup links", nullptr);
        m_pchat->AddTo(values);
        Read();

        auto fnDo = [this](const std::function<void()>& fn) { return [this, fn]() { Defer(fn); return true; }; };
        const ScriptActions actions = {
            { "setup.tab.0", fnDo([this]() { OpenTab(c_tabMatch); }) },
            { "setup.tab.1", fnDo([this]() { OpenTab(c_tabAdvanced); }) },
            { "setup.tab.2", fnDo([this]() { OpenTab(c_tabTeams); }) },
            { "setup.tab.3", fnDo([this]() { if (c_bSetupMapGroups) OpenTab(c_tabMap); }) },
            { "setup.tab.4", fnDo([this]() { if (c_bSetupFeatures) OpenTab(c_tabFeatures); }) },
            { "setup.leave", fnDo([this]() { OnLeave(); }) },
            { "setup.results", fnDo([this]() { m_pteams->Press(TeamsAct::Results); }) },
            { "setup.start", fnDo([this]() { OnStart(); }) },
            { "setup.map.previous", fnDo([this]() { m_psettings->StepMap(false); }) },
            { "setup.map.next", fnDo([this]() { m_psettings->StepMap(true); }) },
            { "setup.back", fnDo([this]() { m_psettings->ChooseGameType(m_typeNearest); }) },
            { "setup.name", fnDo([this]() { m_psettings->TypeName(); }) },
            { "setup.password", fnDo([this]() { m_psettings->TypePassword(); }) },
            { "setup.save", fnDo([this]() { m_psettings->Save(false); }) },
            { "setup.undo", fnDo([this]() { m_psettings->Undo(); }) },
            { "setup.ready", fnDo([this]() { OnReady(); }) },
            { "setup.yes", fnDo([this]() { OnNews(true); }) },
            { "setup.no", fnDo([this]() { OnNews(false); }) },
            { "chat.type", fnDo([this]() { if (m_psettings) OpenTab(c_tabTeams); }) }, // the keys go there already on that tab
        };
        const char* szScript = m_bPanel ? "menubase/setuppanel.lua" : "menubase/setupscreen.lua";
        m_pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, values));
        m_pimage->Update();
        const bool bEmpty = m_pimage->GetBounds().GetRect().IsEmpty();
        debugf("Game setup: %s\n", bEmpty ? "the new one failed, see lua.log. The classic one shows" : "the new one shows");
        return !bEmpty;
    }

    Image* GetImage() override          { return m_pimage; }
    Screen* GetClassic()                { return m_pteams ? (Screen*)m_pteams : m_psettings; }
    void OnClose() override             { GetClassic()->OnClose(); }
    void OnChatPage(bool bUp) override  { m_pchat->Page(bUp); }
    bool OnEscape() override            { return GetClassic()->OnEscape(); }
    bool IsHangarPanel() override       { return m_bPanel; }
    bool SavesBeforeStart() override    { return GetClassic()->SavesBeforeStart(); }
    bool HasUnsavedSetup() override     { return GetClassic()->HasUnsavedSetup(); }
    void SaveSetup() override           { GetClassic()->SaveSetup(); }

    void OnSetupChanged() override
    {
        GetClassic()->OnSetupChanged();
    }

    void OnFrame() override
    {
        std::weak_ptr<bool> palive = m_palive;
        GetClassic()->OnFrame();
        if (!palive.lock())
            return;
        if (Time::Now() - m_timeRead >= 0.1f)
            Read();
        else if (m_bPanel && !(m_psettings && (m_psettings->IsTypingName() || m_psettings->IsTypingPassword())))
            return; // nothing is being typed here, and the sector beside it needs the time
        else if (m_pteams)
            ReadChat(); // without a wait between a key and its letter
        else
            ReadSettings();
    }
};

int NewSetupScreen::s_tabSettings = NewSetupScreen::c_tabMatch;

static TRef<Screen> DrawSetupScreen(UiEngine& uiEngine, NewSetupScreen* pnew)
{
    TRef<NewSetupScreen> pscreen = pnew;
    return pscreen->Draw(uiEngine) ? (Screen*)pscreen : NULL;
}

TRef<Screen> CreateNewTeamsScreen(UiEngine& uiEngine, ClassicTeams* pteams, MissionInfo* pmissionSetup)
{
    return DrawSetupScreen(uiEngine, new NewSetupScreen(pteams, NULL, pmissionSetup));
}

TRef<Screen> CreateNewSettingsScreen(UiEngine& uiEngine, ClassicSettings* psettings, MissionInfo* pmissionSetup)
{
    return DrawSetupScreen(uiEngine, new NewSetupScreen(NULL, psettings, pmissionSetup));
}
