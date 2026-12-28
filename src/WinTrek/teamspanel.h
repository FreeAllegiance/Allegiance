#ifndef _teamspanel_h_
#define _teamspanel_h_

#include <teamsrules.h>
#include <teamfilter.h>
#include <map>

//////////////////////////////////////////////////////////////////////////////
//
// The teams panel of the new hangar and the live base: who is in each team,
// what they fly and where, and what the old team pane lets a player do. Its
// layout is Artwork/menubase/teams.lua.
//
//////////////////////////////////////////////////////////////////////////////

// A button at the top
struct TeamsTab {
    int     id = 0;             // the SideID
    ZString strName;
    ZString strCount;           // "3 players"
    Color   color = Color::White();

    bool operator==(const TeamsTab& other) const;
};

enum class TeamsButton { TakeMeTo, Give100, Give500, Deposit, Deposits, Accept, Reject, Boot,
    Order, Message, Invite, Leader, Follow, Resign, Command, Count }; // in the order of the script
enum class TeamsButtonState { Hidden, Disabled, Enabled };

// What the panel shows
struct TeamsPanelInfo {
    bool                    bOpen = false;
    std::vector<TeamsTab>   tabs;
    int                     iTab = 0;           // into the tabs
    ZString                 strFaction;         // of the shown team
    std::vector<TeamsRow>   rows;               // in the order they show
    int                     iSelected = -1;     // into the rows, -1 for none
    TeamsSort               sort = TeamsSort::Name;
    bool                    bReversed = false;
    ZString                 strSelected;        // over the buttons
    TeamsButtonState        buttons[(int)TeamsButton::Count] = {};
    ZString                 strDeposits = "Stop their deposits";
    int                     wing = -1;          // ours, -1 for none
    bool                    bLarge = false;
    ZString                 strClock;
    TeamFilter              filter = TeamFilter::Ours;
    std::map<int, ZString>  teamNames;          // second line under a foreign name
    struct Health {
        int percent = -1;
        bool bHit = false;
    };
    std::map<ShipID, Health> health;
    ZString                 strOurs, strOther;
    ZString                 strShipPlace;
};

// The values behind the layout. It knows nothing of the game, so previews use it too.
class TeamsPanel : public IObject {
public:
    // Gets a row that was clicked, and whether that was with the right button.
    typedef std::function<void(int id, bool bMenu)> RowClicked;

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    // Only these change while the same people stay in the same order, so that a click isn't lost when somebody's money changes.
    struct Row {
        TeamsRow            info;
        Changeable<bool>    pbSelected;
        Changeable<float>   pfHull;
        Changeable<float>   pfPilotActivity, pfPilotRole;
        Changeable<bool>    pbHit;
        Changeable<ZString> pstrName, pstrShip, pstrPlace, pstrWing, pstrState, pstrRank, pstrKills, pstrMoney, pstrKillCount, pstrTeam;

        void SetInfo(const TeamsRow& infoNew);
    };

    std::vector<Row>        m_rows;
    std::vector<TeamsTab>   m_tabs;
    TRef<ContainerList>     m_plistRows, m_plistTabs;
    Changeable<bool>        m_pbOpen, m_pbReversed, m_pbLarge;
    Changeable<float>       m_pfSort, m_pfTab, m_pfWing, m_pfFilter, m_pfScroll;
    Changeable<ZString>     m_pstrFaction, m_pstrSelected, m_pstrDeposits, m_pstrClock;
    Changeable<ZString>     m_pstrOurs, m_pstrOther, m_pstrShipPlace;
    Changeable<float>       m_rgpfButtons[(int)TeamsButton::Count];
    RowClicked              m_fnRowClicked;

    void FillRows(const std::vector<TeamsRow>& rows);
    void FillTabs();

public:
    TeamsPanel(const TeamsPanelInfo& info, const RowClicked& fnRowClicked);

    // The names of the actions that the script needs.
    static const std::vector<std::string>& GetActionNames();

    // Adds what teams.lua needs to the values of a screen.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const TeamsPanelInfo& info);
};

// Reads the panel's contents from the game, and does what its buttons say.
class TeamsPanelReader {
private:
    int             m_idTeam = NA;      // the one whose list shows, NA for ours
    int             m_idSelected = NA;
    std::vector<int> m_idsTabs;
    TeamsSort       m_sort = TeamsSort::Name;
    bool            m_bReversed = false;
    bool            m_bLargeRequested = false;

    bool            m_bFiltered = false;
    TeamFilter      m_filter = TeamFilter::Ours;
    struct Listed {
        SideID side;
        bool   bAsking;
    };
    std::map<int, Listed> m_listed;
    Listed          m_selected = { NA, false };

    struct HullSample {
        int before = -1;
        int percent = -1;
        Time dropped = 0;
    };
    SideID m_sideHull = NA;
    std::map<ShipID, HullSample> m_hulls;

    SideID GetShown() const;
    PlayerInfo* FindSelected();   // null if nobody is, or if they have left that team
    void ReadTabs(TeamsPanelInfo& info);
    void ReadRows(TeamsPanelInfo& info);
    void ReadButtons(TeamsPanelInfo& info);

public:
    // Call it every frame.
    void Read(TeamsPanelInfo& info);

    void Select(int id, bool bMenu);
    bool DoAction(const std::string& strAction); // false if it isn't one of this panel
};

#endif
