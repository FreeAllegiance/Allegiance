#include "pch.h"
#include "console.h"
#include "teamcolor.h"
#include "scriptvalue.h"
#include "training.h"
#include "badwords.h"
#include "basescreen.h"
#include "playerpopup.h"
#include "teamactions.h"
#include "teamspanel.h"
#include "teamwindow.h"
#include "teamhealth.h"
#include "teamchoices.h"
#include "pilotmarks.h"

//////////////////////////////////////////////////////////////////////////////
//
// TeamsPanel
//
//////////////////////////////////////////////////////////////////////////////

template <typename T>
static TRef<SimpleModifiableValue<T>> NewValue(const T& value)
{
    return new SimpleModifiableValue<T>(value);
}

bool TeamsTab::operator==(const TeamsTab& other) const
{
    return id == other.id && strName == other.strName && strCount == other.strCount && color == other.color;
}

void TeamsPanel::Row::SetInfo(const TeamsRow& infoNew)
{
    info = infoNew;
    if (c_bPilotMarks) {
        SetIfChanged<float>(pfPilotActivity, (float)info.pilotActivity);
        SetIfChanged<float>(pfPilotRole, (float)info.pilotRole);
    }
    SetIfChanged<ZString>(pstrName, info.strName.c_str());
    SetIfChanged<ZString>(pstrShip, info.strShip.c_str());
    SetIfChanged<ZString>(pstrPlace, info.strPlace.c_str());
    SetIfChanged<ZString>(pstrWing, info.strWing.c_str());
    SetIfChanged<ZString>(pstrState, info.strState.c_str());
    SetIfChanged<ZString>(pstrRank, info.rank < 0 ? ZString() : ZString(info.rank));
    SetIfChanged<ZString>(pstrKills, ZString(info.cKills) + " / " + ZString(info.cDeaths));
    if (c_bLargeTeams)
        SetIfChanged<ZString>(pstrKillCount, TeamKills(info.bHuman, info.cKills).c_str());
    SetIfChanged<ZString>(pstrMoney, info.money < 0 ? ZString() : FormatMoney(info.money));
}

TeamsPanel::TeamsPanel(const TeamsPanelInfo& info, const RowClicked& fnRowClicked) :
    m_plistRows(new ContainerList({})),
    m_plistTabs(new ContainerList({})),
    m_pbOpen(NewValue(info.bOpen)),
    m_pbReversed(NewValue(info.bReversed)),
    m_pfSort(NewValue((float)info.sort)),
    m_pfTab(NewValue((float)info.iTab)),
    m_pfWing(NewValue((float)info.wing)),
    m_pstrFaction(NewValue(info.strFaction)),
    m_pstrSelected(NewValue(info.strSelected)),
    m_pstrDeposits(NewValue(info.strDeposits)),
    m_fnRowClicked(fnRowClicked)
{
    if (c_bLargeTeams) {
        if (c_bTeamChoices)
            m_pstrShipPlace = NewValue(info.strShipPlace);
        m_pbLarge = NewValue(info.bLarge);
        m_pstrClock = NewValue(info.strClock);
        if (c_bTeamHealth) {
            m_pstrOurs = NewValue(info.strOurs);
            m_pstrOther = NewValue(info.strOther);
        }
        if (c_bTeamFilters) {
            m_pfFilter = NewValue((float)info.filter);
            m_pfScroll = NewValue(0.0f);
        }
    }
    for (auto& pfButton : m_rgpfButtons)
        pfButton = NewValue(0.0f);
    SetInfo(info);
}

const std::vector<std::string>& TeamsPanel::GetActionNames()
{
    static const std::vector<std::string> compact = {
        "teams.close", "teams.take", "teams.give.100", "teams.give.500", "teams.deposit", "teams.deposits", "teams.accept", "teams.reject", "teams.boot",
        "teams.tab.0", "teams.tab.1", "teams.tab.2", "teams.tab.3", "teams.tab.4", "teams.tab.5", "teams.tab.6",
        "teams.sort.0", "teams.sort.1", "teams.sort.2", "teams.sort.3", "teams.sort.4", "teams.sort.5", "teams.sort.6",
        "teams.wing.0", "teams.wing.1", "teams.wing.2", "teams.wing.3", "teams.wing.4", "teams.wing.5", "teams.wing.6", "teams.wing.7",
        "teams.wing.8", "teams.wing.9",
    };
    if (!c_bLargeTeams)
        return compact;
    static const auto names = []() {
        auto all = compact;
        all.push_back("teams.large");
        all.push_back("teams.small");
        if (c_bTeamFilters) {
            all.push_back("teams.large.filtered"); // older scripts still expand with tabs
            all.push_back("teams.filter.0");
            all.push_back("teams.filter.1");
            all.push_back("teams.filter.2");
        }
        if (c_bTeamChoices)
            all.insert(all.end(), { "teams.order", "teams.message", "teams.invite", "teams.leader",
                "teams.follow", "teams.resign", "teams.command" });
        return all;
    }();
    return names;
}

void TeamsPanel::FillRows(const std::vector<TeamsRow>& rows)
{
    m_plistRows->RemoveAll();
    m_rows.clear();
    for (const TeamsRow& info : rows) {
        Row row;
        row.pbSelected = NewValue(false);
        if (c_bPilotMarks) {
            row.pfPilotActivity = NewValue(0.0f);
            row.pfPilotRole = NewValue(0.0f);
        }
        if (c_bLargeTeams && c_bTeamHealth) {
            row.pfHull = NewValue(-1.0f);
            row.pbHit = NewValue(false);
        }
        // not through a list of their addresses: TRef's & empties it and gives the address inside
        row.pstrName = NewValue(ZString());
        row.pstrShip = NewValue(ZString());
        row.pstrPlace = NewValue(ZString());
        row.pstrWing = NewValue(ZString());
        row.pstrState = NewValue(ZString());
        row.pstrRank = NewValue(ZString());
        row.pstrKills = NewValue(ZString());
        row.pstrMoney = NewValue(ZString());
        if (c_bLargeTeams)
            row.pstrKillCount = NewValue(ZString());
        if (c_bLargeTeams && c_bTeamFilters)
            row.pstrTeam = NewValue(ZString());
        row.SetInfo(info);
        m_rows.push_back(row);

        const RowClicked fnRowClicked = m_fnRowClicked;
        const int id = info.id;
        auto fnMakeClick = [fnRowClicked, id](bool bMenu) {
            return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fnRowClicked, id, bMenu]() {
                if (fnRowClicked)
                    fnRowClicked(id, bMenu);
                return true;
            }));
        };

        std::map<std::string, std::shared_ptr<Exposer>> values = {
            { "Name", Expose<ZString>(row.pstrName) },
            { "Ship", Expose<ZString>(row.pstrShip) },
            { "Place", Expose<ZString>(row.pstrPlace) },
            { "Wing", Expose<ZString>(row.pstrWing) },
            { "State", Expose<ZString>(row.pstrState) },
            { "Rank", Expose<ZString>(row.pstrRank) },
            { "Kills", Expose<ZString>(row.pstrKills) },
            { "Money", Expose<ZString>(row.pstrMoney) },
            { "Me", TypeExposer<bool>::Create(info.bMe) },
            { "Asking", TypeExposer<bool>::Create(info.bAsking) },
            { "Old", TypeExposer<bool>::Create(info.bOld) },
            { "Selected", Expose<bool>(row.pbSelected) },
            { "Click", fnMakeClick(false) },
            { "Menu", fnMakeClick(true) },
        };
        if (c_bPilotMarks) {
            values["Pilot activity"] = Expose<float>(row.pfPilotActivity);
            values["Pilot role"] = Expose<float>(row.pfPilotRole);
        }
        if (c_bLargeTeams)
            values["Kill count"] = Expose<ZString>(row.pstrKillCount);
        if (c_bLargeTeams && c_bTeamFilters)
            values["Team"] = Expose<ZString>(row.pstrTeam);
        if (c_bLargeTeams && c_bTeamHealth) {
            values["Hull percent"] = Expose<float>(row.pfHull);
            values["Taking hits"] = Expose<bool>(row.pbHit);
        }
        m_plistRows->InsertAtEnd(new UiObjectContainer(std::move(values)));
    }
}

void TeamsPanel::FillTabs()
{
    m_plistTabs->RemoveAll();
    int index = 0;
    for (const TeamsTab& tab : m_tabs) {
        m_plistTabs->InsertAtEnd(new UiObjectContainer({
            { "Index", TypeExposer<float>::Create((float)index++) },
            { "Name", StringExposer::CreateStatic(tab.strName) },
            { "Count", StringExposer::CreateStatic(tab.strCount) },
            { "Red", TypeExposer<float>::Create(tab.color.R()) },
            { "Green", TypeExposer<float>::Create(tab.color.G()) },
            { "Blue", TypeExposer<float>::Create(tab.color.B()) },
        }));
    }
}

void TeamsPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    if (c_bLargeTeams) {
        if (c_bTeamFilters) {
            map["Teams filter"] = Expose<float>(m_pfFilter);
            map["Teams scroll"] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(m_pfScroll);
        }
        if (c_bTeamChoices)
            map["Teams ship place"] = Expose<ZString>(m_pstrShipPlace);
        map["Teams large"] = Expose<bool>(m_pbLarge);
        map["Teams clock"] = Expose<ZString>(m_pstrClock);
        if (c_bTeamHealth) {
            map["Teams ours"] = Expose<ZString>(m_pstrOurs);
            map["Teams other"] = Expose<ZString>(m_pstrOther);
        }
    }
    map["Teams open"] = Expose<bool>(m_pbOpen);
    map["Teams tabs"] = TypeExposer<TRef<ContainerList>>::Create(m_plistTabs);
    map["Teams tab"] = Expose<float>(m_pfTab);
    map["Teams faction"] = Expose<ZString>(m_pstrFaction);
    map["Teams rows"] = TypeExposer<TRef<ContainerList>>::Create(m_plistRows);
    map["Teams sort"] = Expose<float>(m_pfSort);
    map["Teams reversed"] = Expose<bool>(m_pbReversed);
    map["Teams selected"] = Expose<ZString>(m_pstrSelected);
    map["Teams deposits"] = Expose<ZString>(m_pstrDeposits);
    map["Teams wing"] = Expose<float>(m_pfWing);
    const int count = (int)(c_bLargeTeams && c_bTeamChoices ? TeamsButton::Count : TeamsButton::Order);
    for (int i = 0; i < count; ++i)
        map["Teams button " + std::to_string(i)] = Expose<float>(m_rgpfButtons[i]);
    for (WingID wing = 0; wing < c_widMax; ++wing)
        map["Teams wing " + std::to_string(wing)] = StringExposer::CreateStatic(c_pszWingName[wing]);
}

void TeamsPanel::SetInfo(const TeamsPanelInfo& info)
{
    bool bSame = m_rows.size() == info.rows.size();
    for (size_t i = 0; i < m_rows.size() && bSame; ++i)
        bSame = m_rows[i].info.IsSamePerson(info.rows[i]);
    if (!bSame)
        FillRows(info.rows);
    for (size_t i = 0; i < m_rows.size(); ++i) {
        if (!(m_rows[i].info == info.rows[i]))
            m_rows[i].SetInfo(info.rows[i]);
        if (c_bLargeTeams && c_bTeamHealth) {
            const auto it = info.health.find((ShipID)info.rows[i].id);
            const auto health = it == info.health.end() ? TeamsPanelInfo::Health() : it->second;
            SetIfChanged<float>(m_rows[i].pfHull, (float)health.percent);
            SetIfChanged<bool>(m_rows[i].pbHit, health.bHit);
        }
        if (c_bLargeTeams && c_bTeamFilters) {
            const auto team = info.teamNames.find(info.rows[i].id);
            SetIfChanged<ZString>(m_rows[i].pstrTeam, team == info.teamNames.end() ? ZString() : team->second);
        }
        SetIfChanged<bool>(m_rows[i].pbSelected, (int)i == info.iSelected);
    }
    if (!(m_tabs == info.tabs)) {
        m_tabs = info.tabs;
        FillTabs();
    }
    SetIfChanged<float>(m_pfTab, (float)info.iTab);
    SetIfChanged<ZString>(m_pstrFaction, info.strFaction);
    SetIfChanged<float>(m_pfSort, (float)info.sort);
    SetIfChanged<bool>(m_pbReversed, info.bReversed);
    SetIfChanged<ZString>(m_pstrSelected, info.strSelected);
    SetIfChanged<ZString>(m_pstrDeposits, info.strDeposits);
    SetIfChanged<float>(m_pfWing, (float)info.wing);
    for (int i = 0; i < (int)TeamsButton::Count; ++i)
        SetIfChanged<float>(m_rgpfButtons[i], (float)info.buttons[i]);
    if (c_bLargeTeams) {
        if (c_bTeamFilters) {
            if (m_pfFilter->GetValue() != (float)info.filter || (info.bLarge && !m_pbLarge->GetValue()))
                SetIfChanged<float>(m_pfScroll, 0.0f);
            SetIfChanged<float>(m_pfFilter, (float)info.filter);
        }
        if (c_bTeamChoices)
            SetIfChanged<ZString>(m_pstrShipPlace, info.strShipPlace);
        SetIfChanged<bool>(m_pbLarge, info.bLarge);
        SetIfChanged<ZString>(m_pstrClock, info.strClock);
        if (c_bTeamHealth) {
            SetIfChanged<ZString>(m_pstrOurs, info.strOurs);
            SetIfChanged<ZString>(m_pstrOther, info.strOther);
        }
    }
    SetIfChanged<bool>(m_pbOpen, info.bOpen);
}

//////////////////////////////////////////////////////////////////////////////
//
// TeamsPanelReader
//
//////////////////////////////////////////////////////////////////////////////

// Calls it for everybody in the team, and with bRequests for those who ask to join it.
static void ForEachPlayer(SideID side, bool bRequests, const std::function<void(PlayerInfo*)>& fn)
{
    SideInfo* pside = trekClient.MyMission()->GetSideInfo(side);
    if (!pside)
        return;
    TRef<List> plist = bRequests ? pside->GetRequestList() : pside->GetMemberList();
    for (int i = 0; i < plist->GetCount(); ++i) {
        PlayerInfo* pplayer = trekClient.FindPlayer(IntItemIDWrapper<ShipID>(plist->GetItem(i)));
        if (pplayer && pplayer->GetShip())
            fn(pplayer);
    }
}

// Our commander's list also has the players who ask to join
static bool ShowsRequests(SideID side)
{
    return side == trekClient.GetSideID() && trekClient.GetPlayerInfo()->IsTeamLeader();
}

SideID TeamsPanelReader::GetShown() const
{
    return (SideID)GetShownTeam(m_idTeam == NA ? trekClient.GetSideID() : m_idTeam, trekClient.GetSideID(), m_idsTabs);
}

PlayerInfo* TeamsPanelReader::FindSelected()
{
    PlayerInfo* pplayer = m_idSelected == NA ? NULL : trekClient.FindPlayer((ShipID)m_idSelected);
    if (m_bFiltered) {
        const auto it = m_listed.find(m_idSelected);
        MissionInfo* pmission = trekClient.MyMission();
        if (pplayer && pplayer->GetShip() && pmission && trekClient.GetCore() && trekClient.GetShip()
            && trekClient.GetPlayerInfo() && trekClient.GetSide()
            && it != m_listed.end() && it->second.side == m_selected.side && it->second.bAsking == m_selected.bAsking) {
            const SideID side = pplayer->SideID();
            const SideID ours = trekClient.GetSideID();
            const bool canReview = ours >= 0 && ours < pmission->NumSides() && ShowsRequests(ours);
            const bool asking = canReview && pmission->FindRequest(ours, pplayer->ShipID());
            SideInfo* pside = side >= 0 && side < pmission->NumSides() ? pmission->GetSideInfo(side) : NULL;
            const bool listed = asking ? pplayer->IsHuman() : pside && pside->FindPlayer(pplayer->ShipID());
            const bool allowed = asking == m_selected.bAsking && InTeamFilter(m_filter, asking || side == ours,
                pplayer->IsHuman(), !asking && ShowsInTeamList(pplayer), asking, canReview);
            if (CanPickTeamRow(m_idSelected, m_selected.side, side, listed, allowed))
                return pplayer;
        }
        m_idSelected = NA;
        return NULL;
    }
    if (!pplayer || !pplayer->GetShip())
        return NULL;
    const SideID side = GetShown();
    if (pplayer->SideID() == side)
        return ShowsInTeamList(pplayer) ? pplayer : NULL;
    return ShowsRequests(side) && trekClient.MyMission()->FindRequest(side, pplayer->ShipID()) ? pplayer : NULL;
}

static ZString SideFigures(IsideIGC* pside)
{
    IsideIGC* ours = trekClient.GetSide();
    int bases = 0;
    for (StationLinkIGC* plink = pside->GetStations()->first(); plink; plink = plink->next()) {
        if (pside == ours || plink->data()->SeenBySide(ours))
            ++bases;
    }
    int research = -1;
    if (pside == ours) {
        research = 0;
        for (BucketLinkIGC* plink = pside->GetBuckets()->first(); plink; plink = plink->next()) {
            IbucketIGC* pbucket = plink->data();
            if (pbucket->GetBucketType() == OT_development && pbucket->GetMoney() > 0 && !pbucket->GetCompleteF())
                ++research;
        }
    }
    std::string figures = TeamFigures(bases, pside->GetKills(), research);
    if (pside != ours)
        figures.insert(figures.find(' '), " known");
    return figures.c_str();
}

void TeamsPanelReader::ReadTabs(TeamsPanelInfo& info)
{
    MissionInfo* pmission = trekClient.MyMission();
    const SideID sideOurs = trekClient.GetSideID();
    info.tabs.clear();
    m_idsTabs.clear();

    auto fnAdd = [&](SideID side, const ZString& strName, const Color& color) {
        int cPlayers = 0;
        int cRequests = 0;
        ForEachPlayer(side, false, [&cPlayers](PlayerInfo* pplayer) { cPlayers += pplayer->IsHuman() ? 1 : 0; });
        if (ShowsRequests(side))
            ForEachPlayer(side, true, [&cRequests](PlayerInfo*) { ++cRequests; });
        if (cPlayers == 0 && side != sideOurs && !(side != SIDE_TEAMLOBBY && pmission->SideActive(side)))
            return;

        IsideIGC* pside = side == SIDE_TEAMLOBBY ? NULL : trekClient.GetCore()->GetSide(side);
        TeamsTab tab;
        tab.id = side;
        tab.strName = strName;
        tab.strCount = GetTeamsCount(cPlayers, cRequests,
            pside && side != sideOurs && trekClient.GetSide() && IsideIGC::AlliedSides(trekClient.GetSide(), pside)).c_str();
        tab.color = color;
        info.tabs.push_back(tab);
        m_idsTabs.push_back(side);
    };

    // ours is the first one
    if (sideOurs >= 0 && sideOurs < pmission->NumSides())
        fnAdd(sideOurs, CensorBadWords(pmission->SideName(sideOurs)), GetTeamColor(trekClient.GetSide()));
    for (SideID side = 0; side < pmission->NumSides(); side++) {
        IsideIGC* pside = trekClient.GetCore()->GetSide(side);
        if (side != sideOurs && pside)
            fnAdd(side, CensorBadWords(pmission->SideName(side)), GetTeamColor(pside));
    }
    fnAdd(SIDE_TEAMLOBBY, "Not on a team", 0.5f * Color::White());

    const SideID sideShown = GetShown();
    info.iTab = 0;
    for (size_t i = 0; i < m_idsTabs.size(); ++i) {
        if (m_idsTabs[i] == sideShown)
            info.iTab = (int)i;
    }
    if (c_bTeamHealth && info.bLarge) {
        const SideID preferred = m_bFiltered && FindSelected() && !m_selected.bAsking ? m_selected.side : sideShown;
        const TeamsTab* other = NULL;
        for (const TeamsTab& tab : info.tabs) {
            if (tab.id == SIDE_TEAMLOBBY)
                continue;
            if (tab.id == sideOurs)
                info.strOurs = ZString("Your team: ") + SideFigures(trekClient.GetSide());
            else if (!other || tab.id == preferred)
                other = &tab;
        }
        if (other)
            info.strOther = other->strName + ": " + SideFigures(trekClient.GetCore()->GetSide((SideID)other->id));
    }
    if (m_bFiltered) {
        info.strFaction = "";
        return;
    }
    IsideIGC* psideShown = sideShown == SIDE_TEAMLOBBY ? NULL : trekClient.GetCore()->GetSide(sideShown);
    info.strFaction = psideShown && psideShown->GetCivilization() ? psideShown->GetCivilization()->GetName() : "";
}

void TeamsPanelReader::ReadRows(TeamsPanelInfo& info)
{
    const SideID sideShown = GetShown();
    const SideID sideOurs = trekClient.GetSideID();
    IshipIGC* pshipOurs = trekClient.GetShip();
    info.rows.clear();
    info.teamNames.clear();
    m_listed.clear();
    info.filter = m_filter;
    std::map<ShipID, HullSample> previous;
    if (c_bTeamHealth && info.bLarge && sideOurs == m_sideHull)
        previous.swap(m_hulls);
    else
        m_hulls.clear();
    m_sideHull = sideOurs;
    const Time now = c_bTeamHealth && info.bLarge ? Time::Now() : Time(0);

    auto fnAdd = [&](PlayerInfo* pplayer, bool bAsking, SideID listedSide) {
        const SideID side = m_bFiltered ? pplayer->SideID() : listedSide;
        const bool bOurs = pplayer->SideID() == sideOurs;
        if (m_bFiltered) {
            const int id = pplayer->ShipID();
            if (id < 0 || m_listed.count(id) || (bAsking ? !pplayer->IsHuman() : side != listedSide))
                return;
            if (!InTeamFilter(m_filter, bOurs || bAsking, pplayer->IsHuman(), !bAsking && ShowsInTeamList(pplayer),
                bAsking, ShowsRequests(sideOurs)))
                return;
            m_listed[id] = { side, bAsking };
            if (!bOurs && m_filter == TeamFilter::Everyone) {
                for (const TeamsTab& tab : info.tabs)
                    if (tab.id == side && side != SIDE_TEAMLOBBY)
                        info.teamNames[id] = tab.strName;
            }
        }
        else if (!bAsking && !ShowsInTeamList(pplayer))
            return;
        IshipIGC* pship = pplayer->GetShip();
        const ShipState state = pplayer->LastSeenState();
        const bool bAboard = state == c_ssObserver || state == c_ssTurret;

        TeamsRow row;
        row.id = pplayer->ShipID();
        row.bHuman = pplayer->IsHuman();
        row.bCommander = pplayer->IsTeamLeader() && !bAsking && side != SIDE_TEAMLOBBY;
        row.bMe = pplayer == trekClient.GetPlayerInfo();
        row.bAsking = bAsking;
        row.bOld = !bOurs && !pplayer->StatusIsCurrent();
        if (c_bPilotMarks) {
            const PilotMarks marks = GetPilotMarks(state, row.bHuman, bAsking, pplayer->SideID() == SIDE_TEAMLOBBY,
                row.bOld, row.bCommander, pplayer->IsMissionOwner());
            row.pilotActivity = marks.activity;
            row.pilotRole = marks.role;
        }
        row.strName = pplayer->CharacterName();
        if (side != SIDE_TEAMLOBBY && !bAsking) {
            if (c_bTeamHealth && info.bLarge && bOurs && side == sideOurs && pship->GetSide() == trekClient.GetSide()
                && pship->GetCluster() && pship->GetCluster() == GetWindow()->GetSceneCluster()
                && (pship == pshipOurs || pshipOurs->CanSee(pship))) {
                const ShipID id = pplayer->ShipID();
                const int percent = TeamHull(bOurs, true, pship->GetFraction());
                HullSample& sample = m_hulls[id];
                const auto old = previous.find(id);
                if (old != previous.end()) {
                    if (percent == old->second.percent)
                        sample = old->second;
                    else if (percent < old->second.percent) {
                        sample.before = old->second.percent;
                        sample.dropped = now;
                    }
                }
                sample.percent = percent;
                info.health[id] = { percent, TeamHit(sample.before, percent, (int)(now.clock() - sample.dropped.clock())) };
            }
            PlayerInfo* pplayerParent = bAboard ? trekClient.FindPlayer(pplayer->LastSeenParent()) : NULL;
            const ZString strShip = GetTeamListShip(pplayer);
            row.strShip = state == c_ssObserver ? "Observer" : state == c_ssTurret ? "Turret gunner" : strShip == "<none>" ? "" : (PCC)strShip;
            row.strPlace = pplayerParent ? ZString("With ") + pplayerParent->CharacterName() : GetTeamListSector(pplayer);
            if (row.strPlace == "unknown")
                row.strPlace = "Unknown";
            else if (state == c_ssDocked)
                row.strPlace += ", in base";
            const WingID wing = pship->GetWingID();
            if (bOurs && wing >= 0 && wing < c_widMax)
                row.strWing = c_pszWingName[wing];
            if (bOurs && row.bHuman)
                row.money = pplayer->GetMoney();
        }
        if (row.bHuman)
            row.rank = pplayer->GetPersistScore(NA).GetRank();
        row.cKills = pplayer->MissionKills();
        row.cDeaths = pplayer->MissionDeaths();

        PayGoes pay = PayGoes::Nowhere;
        const bool bShowPay = bOurs && row.bHuman && !bAsking;
        IshipIGC* pshipPaid = bShowPay ? pship->GetAutoDonate() : NULL;
        if (bShowPay && pshipOurs->GetAutoDonate() == pship)
            pay = PayGoes::FromUsToThem;
        else if (pshipPaid)
            pay = pshipPaid == pshipOurs ? PayGoes::FromThemToUs : PayGoes::ToSomebodyElse;
        row.strState = GetTeamsState(row.bCommander, bAsking, bOurs && !bAsking ? (PCC)GetTeamListOrders(pplayer) : "", pay,
            pshipPaid ? pshipPaid->GetName() : "");
        info.rows.push_back(row);
    };

    // Add requests first so membership on another team cannot replace them.
    const SideID requests = m_bFiltered ? sideOurs : sideShown;
    if (ShowsRequests(requests))
        ForEachPlayer(requests, true, [&](PlayerInfo* pplayer) { fnAdd(pplayer, true, requests); });
    if (m_bFiltered) {
        for (int id : m_idsTabs) {
            const SideID side = (SideID)id;
            if (side != SIDE_TEAMLOBBY)
                ForEachPlayer(side, false, [&](PlayerInfo* pplayer) { fnAdd(pplayer, false, side); });
        }
    }
    else
        ForEachPlayer(sideShown, false, [&](PlayerInfo* pplayer) { fnAdd(pplayer, false, sideShown); });
    SortTeamsRows(info.rows, m_sort, m_bReversed);
    info.sort = m_sort;
    info.bReversed = m_bReversed;
}

// The old pane also allows donations to allies. The filters keep them on our team.
static TeamActions PanelActions(PlayerInfo* pplayer, SideID shown, bool filtered, bool asking)
{
    if (!filtered || !pplayer)
        return GetTeamActions(pplayer, shown);
    const SideID ours = trekClient.GetSideID();
    TeamActions actions = GetTeamActions(pplayer, asking ? ours : pplayer->SideID());
    if (asking || pplayer->SideID() != ours) {
        actions.bEnableDonate = actions.bEnableAutoDonate = actions.bEnableStopDonate = false;
        actions.bHideStopDonate = true;
        if (!asking || pplayer->SideID() != SIDE_TEAMLOBBY) {
            actions.bEnableAccept = actions.bEnableBoot = false;
            actions.bHideAccept = actions.bHideBoot = true;
        }
    }
    else if (Training::IsTraining())
        actions.bEnableDonate = actions.bEnableAutoDonate = actions.bEnableStopDonate = false;
    if (asking)
        actions.bEnableTakeMeTo = false;
    return actions;
}

static bool CanUseChoices(bool large)
{
    if (!c_bTeamChoices || !large || !trekClient.MyMission() || !trekClient.GetCore() || !trekClient.GetShip())
        return false;
    PlayerInfo* me = trekClient.GetPlayerInfo();
    if (!me || !me->IsHuman() || me->GetShip() != trekClient.GetShip() || !trekClient.GetSide())
        return false;
    const SideID side = trekClient.GetSideID();
    return side >= 0 && side < trekClient.MyMission()->NumSides() && me->SideID() == side;
}

static std::string PanelVote(bool take)
{
    return TeamVote(take, trekClient.MyMissionInProgress(), trekClient.MyMission()->IsWaitingRoom(),
        trekClient.GetPlayerInfo()->IsTeamLeader(), Training::IsTraining());
}

static TeamChoice SelectedChoice(PlayerInfo* player, bool asking)
{
    TeamChoice who;
    if (!player)
        return who;
    IshipIGC* ship = player->GetShip();
    const WingID wing = trekClient.GetShip()->GetWingID();
    who.other = player->ShipID() >= 0 && player->ShipID() != trekClient.GetShipID() && ship != trekClient.GetShip();
    who.ours = player->SideID() == trekClient.GetSideID() && ship->GetSide() == trekClient.GetSide();
    who.human = player->IsHuman();
    who.request = asking;
    who.training = Training::IsTraining();
    who.wing = wing >= 0 && wing < c_widMax && wing != ship->GetWingID();
    who.leaderAllowed = who.ours && who.human && GetWindow()->CanHandOverCommand(player);
    return who;
}

// Nobody is typing. A ship that was picked for an order doesn't count: another pick takes its place.
static ConsoleImage* IdleTeamConsole()
{
    ConsoleImage* image = GetWindow()->GetConsoleImage();
    return image && image->GetConsoleData() && !image->IsComposing() ? image : NULL;
}

static bool CanFollowSelected(bool order, IshipIGC* ship)
{
    IshipIGC* source = ship->GetSourceShip();
    IclusterIGC* cluster = GetWindow()->GetSceneCluster();
    const bool visible = source && cluster && source->GetCluster() == cluster
        && (source == trekClient.GetShip()->GetSourceShip() || trekClient.GetShip()->CanSee(source));
    return CanTeamFollow(order, visible, GetWindow()->CanFollow(), GetWindow()->IsFollowing());
}

void TeamsPanelReader::ReadButtons(TeamsPanelInfo& info)
{
    PlayerInfo* pplayer = FindSelected();
    if (!pplayer)
        m_idSelected = NA;
    info.iSelected = -1;
    for (size_t i = 0; i < info.rows.size() && pplayer; ++i) {
        if (info.rows[i].id == m_idSelected)
            info.iSelected = (int)i;
    }

    if (c_bTeamChoices && info.bLarge && info.iSelected < 0) {
        m_idSelected = NA;
        pplayer = NULL;
    }
    const TeamActions actions = PanelActions(pplayer, GetShown(), m_bFiltered, m_selected.bAsking);
    auto fnSet = [&info](TeamsButton button, bool bHide, bool bEnable) {
        info.buttons[(int)button] = bHide ? TeamsButtonState::Hidden : bEnable ? TeamsButtonState::Enabled : TeamsButtonState::Disabled;
    };
    const bool bNoGiving = Training::IsTraining();
    fnSet(TeamsButton::TakeMeTo, actions.bHideTakeMeTo, actions.bEnableTakeMeTo);
    fnSet(TeamsButton::Give100, false, actions.bEnableDonate && !bNoGiving);
    fnSet(TeamsButton::Give500, false, actions.bEnableDonate && !bNoGiving);
    fnSet(TeamsButton::Deposit, actions.bHideAutoDonate, actions.bEnableAutoDonate && !bNoGiving);
    fnSet(TeamsButton::Deposits, actions.bHideStopDonate, actions.bEnableStopDonate && !bNoGiving);
    fnSet(TeamsButton::Accept, actions.bHideAccept, actions.bEnableAccept);
    // two buttons, so that a player who was let in while the commander looked isn't thrown out by mistake
    const bool bAsking = pplayer && (m_bFiltered ? m_selected.bAsking : pplayer->SideID() == SIDE_TEAMLOBBY);
    fnSet(TeamsButton::Reject, actions.bHideBoot || !bAsking, actions.bEnableBoot);
    fnSet(TeamsButton::Boot, actions.bHideBoot || bAsking, actions.bEnableBoot);

    info.strSelected = pplayer ? pplayer->CharacterName() : "";
    info.strDeposits = pplayer && (!m_bFiltered || (!bAsking && pplayer->SideID() == trekClient.GetSideID()))
        && pplayer->GetShip()->GetAutoDonate() ? "Stop their deposits" : "Take their deposits";
    info.wing = trekClient.GetShip()->GetWingID();
    if (!CanUseChoices(info.bLarge))
        return;

    fnSet(TeamsButton::Resign, false, !PanelVote(false).empty());
    fnSet(TeamsButton::Command, false, !PanelVote(true).empty());
    if (!pplayer)
        return;
    const TeamsRow& row = info.rows[info.iSelected];
    info.strShipPlace = row.strShip.c_str();
    if (!row.strShip.empty() && !row.strPlace.empty())
        info.strShipPlace += ", ";
    info.strShipPlace += row.strPlace.c_str();

    const TeamChoice who = SelectedChoice(pplayer, row.bAsking);
    const bool ready = IdleTeamConsole() != NULL;
    const bool order = ready && CanTeamChoice(0, who);
    fnSet(TeamsButton::Order, false, order);
    fnSet(TeamsButton::Message, false, ready && CanTeamChoice(1, who));
    fnSet(TeamsButton::Invite, false, CanTeamChoice(2, who));
    fnSet(TeamsButton::Leader, false, CanTeamChoice(3, who));
    fnSet(TeamsButton::Follow, false, order && CanFollowSelected(order, pplayer->GetShip()));
}

void TeamsPanelReader::Read(TeamsPanelInfo& info)
{
    const auto flags = GetWindow()->GetOverlayFlags();
    info.bOpen = (flags & (ofTeam | ofExpandedTeam)) != 0;
    info.bLarge = false;
    info.strClock = ZString();
    info.strOurs = info.strOther = "";
    info.health.clear();
    if (c_bTeamChoices) {
        info.strSelected = info.strShipPlace = "";
        info.iSelected = -1;
        for (int i = (int)TeamsButton::Order; i < (int)TeamsButton::Count; ++i)
            info.buttons[i] = TeamsButtonState::Disabled;
    }
    if (!info.bOpen || !trekClient.MyMission() || !trekClient.GetCore() || !trekClient.GetShip() || !trekClient.GetPlayerInfo()
        || !trekClient.GetSide()) {
        info.bOpen = false;
        m_hulls.clear();
        m_bLargeRequested = false;
        m_bFiltered = false;
        m_listed.clear();
        m_idTeam = NA;
        m_idSelected = NA;
        return;
    }
    info.bLarge = ShowTeamWindow(m_bLargeRequested, (flags & ofTeam) != 0, info.bOpen);
    m_bLargeRequested = info.bLarge;
    if (m_bFiltered && !info.bLarge) {
        m_bFiltered = false;
        m_idSelected = NA;
    }
    if (c_bLargeTeams && trekClient.MyMission()->GetStage() == STAGE_STARTED) {
        const float elapsed = Time::Now() - trekClient.GetCore()->GetMissionParams()->timeStart;
        if (elapsed >= 0)
            info.strClock = TeamClock((int)elapsed).c_str();
    }
    ReadTabs(info);
    ReadRows(info);
    ReadButtons(info);
}

void TeamsPanelReader::Select(int id, bool bMenu)
{
    if (m_bFiltered) {
        const auto it = m_listed.find(id);
        if (it == m_listed.end()) {
            m_idSelected = NA;
            return;
        }
        m_selected = it->second;
    }
    m_idSelected = id;
    PlayerInfo* pplayer = FindSelected();
    if (bMenu && pplayer) {
        const OverlayMask flags = GetWindow()->GetOverlayFlags();
        OpenPlayerChatMenu(pplayer, ShowTeamWindow(m_bLargeRequested, (flags & ofTeam) != 0, (flags & ofExpandedTeam) != 0));
    }
}

bool TeamsPanelReader::DoAction(const std::string& strAction)
{
    if (strAction.compare(0, 6, "teams.") != 0)
        return false;

    if (c_bLargeTeams && c_bTeamFilters && strAction == "teams.large.filtered") {
        m_bLargeRequested = m_bFiltered = true;
        m_filter = TeamFilter::Ours;
        m_idSelected = NA;
        m_listed.clear();
        return true;
    }
    if (c_bLargeTeams && (strAction == "teams.large" || strAction == "teams.small")) {
        if (m_bFiltered) {
            m_idSelected = NA;
            m_listed.clear();
            m_bFiltered = false;
        }
        m_bLargeRequested = strAction == "teams.large";
        return true;
    }

    const std::string strWhat = strAction.substr(6);
    const int number = isdigit((unsigned char)strWhat.back()) ? strWhat.back() - '0' : 0;
    if (m_bFiltered && strWhat.compare(0, 7, "filter.") == 0) {
        if (number <= 2 && (TeamFilter)number != m_filter) {
            m_filter = (TeamFilter)number;
            m_idSelected = NA;
            m_listed.clear();
        }
        return true;
    }
    if (strWhat == "resign" || strWhat == "command" || strWhat == "order" || strWhat == "follow"
        || strWhat == "message" || strWhat == "invite" || strWhat == "leader") {
        const auto flags = GetWindow()->GetOverlayFlags();
        if (!CanUseChoices(ShowTeamWindow(m_bLargeRequested, (flags & ofTeam) != 0, (flags & ofExpandedTeam) != 0)))
            return true;
        if (strWhat == "resign" || strWhat == "command") {
            const std::string vote = PanelVote(strWhat == "command");
            if (!vote.empty())
                trekClient.SendChat(trekClient.GetShip(), CHAT_TEAM, NA, NA, vote.c_str());
            return true;
        }

        PlayerInfo* player = FindSelected();
        if (!player)
            return true;
        const bool asking = m_bFiltered ? m_selected.bAsking : player->SideID() != GetShown();
        const TeamChoice who = SelectedChoice(player, asking);
        if (strWhat == "invite") {
            if (CanTeamChoice(2, who)) {
                const WingID wing = trekClient.GetShip()->GetWingID();
                const ZString text = ZString("Join my wing: ") + c_pszWingName[wing];
                trekClient.SendChat(trekClient.GetShip(), CHAT_INDIVIDUAL, player->ShipID(), NA, text);
            }
            return true;
        }
        if (strWhat == "leader") {
            if (CanTeamChoice(3, who))
                GetWindow()->MakeLeader(player);
            return true;
        }

        ConsoleImage* image = IdleTeamConsole();
        if (!image)
            return true;
        ConsoleData* data = image->GetConsoleData();
        IshipIGC* ship = player->GetShip();
        if (strWhat == "message") {
            if (CanTeamChoice(1, who)) {
                if (data->IsComposingCommand())
                    image->QuitComposing();
                image->StartChat();
                data->PickShip(ship);
            }
            return true;
        }
        const bool follow = strWhat == "follow";
        const bool order = CanTeamChoice(0, who);
        if (!order || (follow && !CanFollowSelected(order, ship)))
            return true;
        if (!follow) {
            GetWindow()->StartOrder(ship, ShowTeamWindow(m_bLargeRequested, (flags & ofTeam) != 0, (flags & ofExpandedTeam) != 0));
            return true;
        }
        data->PickShip(ship);
        if (GetWindow()->GetConsoleImage() == image && image->GetConsoleData() == data
            && data->IsComposingCommand() && data->GetPickedObject() == ship
            && FindSelected() == player && player->GetShip() == ship
            && CanFollowSelected(CanTeamChoice(0, SelectedChoice(player, asking)), ship)) {
            GetWindow()->ToggleFollow();
            // Or the next order would go to the ship that we follow
            if (data->IsComposingCommand() && data->GetPickedObject() == ship)
                image->QuitComposing();
        }
        return true;
    }
    PlayerInfo* pplayer = FindSelected();
    const TeamActions actions = PanelActions(pplayer, GetShown(), m_bFiltered, m_selected.bAsking); // it can have changed since the button was drawn

    if (strWhat == "close")
        GetWindow()->TurnOffOverlayFlags(ofTeam | ofExpandedTeam);
    else if (strWhat.compare(0, 4, "tab.") == 0) {
        if (!m_bFiltered && number < (int)m_idsTabs.size()) {
            m_idTeam = m_idsTabs[number];
            m_idSelected = NA;
        }
    }
    else if (strWhat.compare(0, 5, "sort.") == 0) {
        const TeamsSort sort = (TeamsSort)number;
        m_bReversed = sort == m_sort && !m_bReversed;
        m_sort = sort;
    }
    else if (strWhat.compare(0, 5, "wing.") == 0)
        ChooseWing((WingID)number);
    else if (!pplayer)
        return true;
    else if (strWhat == "take" && actions.bEnableTakeMeTo && !actions.bHideTakeMeTo)
        TakeMeTo(pplayer->ShipID());
    else if (c_bTeamChoices && Training::IsTraining() && (strWhat == "give.100" || strWhat == "give.500"
        || strWhat == "deposit" || strWhat == "deposits"))
        return true;
    else if (strWhat == "give.100" && actions.bEnableDonate)
        GiveMoney(pplayer->ShipID(), 100);
    else if (strWhat == "give.500" && actions.bEnableDonate)
        GiveMoney(pplayer->ShipID(), 500);
    else if (strWhat == "deposit" && actions.bEnableAutoDonate)
        DepositWith(pplayer->ShipID());
    else if (strWhat == "deposits" && actions.bEnableStopDonate)
        ToggleDeposits(pplayer->ShipID());
    else if (strWhat == "accept" && actions.bEnableAccept)
        AcceptRequest(pplayer->ShipID());
    else if (strWhat == "reject" && actions.bEnableBoot && pplayer->SideID() == SIDE_TEAMLOBBY)
        AskToReject(pplayer->ShipID());
    else if (strWhat == "boot" && actions.bEnableBoot && pplayer->SideID() != SIDE_TEAMLOBBY)
        AskToBoot(pplayer->ShipID());
    return true;
}
