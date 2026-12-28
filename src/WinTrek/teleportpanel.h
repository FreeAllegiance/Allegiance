#ifndef _teleportpanel_h_
#define _teleportpanel_h_

//////////////////////////////////////////////////////////////////////////////
//
// The teleport panel of the new hangar: the bases to teleport to and the
// ships to board. Its layout is Artwork/menubase/teleport.lua.
//
//////////////////////////////////////////////////////////////////////////////

struct TeleportRow {
    bool    bShip = false;      // or a base
    int     id = 0;             // its ObjectID. Ships and bases count separately
    ZString strName;
    ZString strShip;            // what kind, empty for a base
    ZString strSector;
    int     cManned = 0;
    int     cTurrets = 0;
    bool    bHere = false;      // we are in this base or aboard this ship
    bool    bDim = false;       // we can't keep our ship there
    ZString strBaseLine;
    ZString strNote;            // why we can't go to this base, or that it can't keep our ship. See GetBaseNote in launchrules.h

    bool operator==(const TeleportRow& other) const;
};

enum class TeleportSort { Name, Ship, Sector, Turrets }; // the columns, in the order of the script

// What the panel shows
struct TeleportPanelInfo {
    bool                        bOpen = false;
    std::vector<TeleportRow>    rows;               // in the order they show
    int                         iSelected = -1;     // into the rows, -1 for none
    TeleportSort                sort = TeleportSort::Name;
    bool                        bReversed = false;
    ZString                     strLocation;
    ZString                     strButton;          // what the button says, empty if there is nothing to do
    ZString                     strProblem;         // why the selected base can't be chosen. The button is gray and says this instead
};

// By name puts bases before ships, and by turrets puts the ship with the most free ones first. Bases have no kind of ship and no
// turrets, so they always come last then. Equal rows go by name.
void SortTeleportRows(std::vector<TeleportRow>& rows, TeleportSort sort, bool bReversed);

// The values behind the layout. It knows nothing of the game, so previews use it too.
class TeleportPanel : public IObject {
public:
    // Gets a row that was clicked, and whether that was the second click of a double click.
    typedef std::function<void(bool bShip, int id, bool bDouble)> RowClicked;

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    std::vector<TeleportRow>        m_rows;
    std::vector<Changeable<bool>>   m_selected; // one for each row
    TRef<ContainerList>             m_plistRows;
    Changeable<bool>                m_pbOpen, m_pbReversed;
    Changeable<float>               m_pfSort;
    Changeable<ZString>             m_pstrLocation;
    Changeable<ZString>             m_pstrButton;
    Changeable<ZString>             m_pstrProblem;
    RowClicked                      m_fnRowClicked;

    void FillRows();

public:
    TeleportPanel(const TeleportPanelInfo& info, const RowClicked& fnRowClicked);

    // Adds what teleport.lua needs to the values of a screen.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const TeleportPanelInfo& info);
};

// Reads the panel's contents from the game, and does what its buttons say.
class TeleportPanelReader {
private:
    bool            m_bSelected = false;
    bool            m_bShip = false;    // of the selected row
    int             m_id = 0;
    TeleportSort    m_sort = TeleportSort::Name;
    bool            m_bReversed = false;

    ImodelIGC* FindSelected() const;

public:
    // Call it every frame.
    void Read(TeleportPanelInfo& info);

    void Select(bool bShip, int id);
    int  SelectedStationId() const;
    void ClearSelection();
    void Go();                          // to the selected row
    void SortBy(TeleportSort sort);     // the other way around if it was sorted by this already
};

#endif
