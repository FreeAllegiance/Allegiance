#ifndef _livebase_h_
#define _livebase_h_

#include <livebaserules.h>
#include <shipquick.h>
#include <doormarks.h>
#include <hangarbuttons.h>
#include "sectormappanel.h"

bool UsesHangarStart(MissionInfo* pmission);
float HangarSecondsLeft();
void NoteHangarStart(MissionInfo* pmission);

// Reserve the rows above Launch and return the share taken by the side panel.
float UpdateLiveDoorSpace(float doors);

//////////////////////////////////////////////////////////////////////////////
//
// The live base: the new hangar with the sector outside behind its panels,
// for players who choose it (Ui.LiveBase). NewHangarScreen in basescreen.cpp
// shows both. This is what only the live base has. Its layout is
// Artwork/menubase/livebase.lua, and its rules are in Inc/livebaserules.h.
//
//////////////////////////////////////////////////////////////////////////////

// A button that launches from another base. Without a name there is none.
struct LiveLaunchBase {
    ZString strName;            // "Outpost, Altair"
    ZString strState;           // "Quiet", or what is wrong there
    bool    bWarning = false;
};

// The order buttons, which are those of the command view. The numbers are the ones of OrderValues in console.h.
const int c_cLiveRecipients = 4;    // yourself, the sector, the team and all, and after them the wings
const int c_cLiveVerbs = c_cidMax - c_cidAttack;

struct LiveOrders {
    int     recipient = -1;
    ZString strRecipient = "nobody";
    int     verb = -1;
    bool    rgbVerbOn[c_cLiveVerbs] = {};
    ZString strHint;            // "Right click what to attack", while an order waits for that. Empty if there is nothing to say
    bool    bWingsOpen = false;
};

struct LiveHullPreview {
    ZString model, description;
    float speed = 0, hull = 0, signature = -1;
    bool locked = false;
    ZString symbol;             // the file of its picked icon, see GetFleetFile
};

// What it shows besides the values of the hangar
struct LiveBaseInfo {
    bool    bShow = false;      // this layout and not the hangar's. Only read when the layout is made
    bool    bCanOpen = false;   // the hangar's, with a button that opens the live base. The same
    int     idDoorBase = -1, cDoors = 0, litDoor = 0;
    ZString strDoorHint;
    std::vector<DoorMark> doorMarks = std::vector<DoorMark>(c_maxLaunchSlots);
    ZString strLaunchFrom;      // "from Garrison in Vega"
    ZString strNotice;          // about moving to another base, for a few seconds. Empty if there is nothing to say
    bool    bNoticeUrgent = false;
    ZString strNoView;          // "Waiting for the view of Vega...", in the middle of the window. Empty while it is there
    ZString strLooking;         // "Looking at Altair", with a button that goes back. Empty at our own base
    ZString strNoRadar;         // why that sector is dark or empty, with a button that asks our team for a probe. Empty if it isn't
    bool    bProbeAsked = false;    // it was pressed just now
    bool    bViewButtons = false;   // the map only looks, so the view can follow a ship and be a free camera
    bool    bCanFollow = false, bFollows = false, bFreeCamera = false;
    std::vector<LiveShipRow> ship;  // its weapons, parts and cargo
    bool    bShipsOpen = false;         // the list of ships to change to
    bool    bShipJustTaken = false;     // from it, so its place still takes the clicks
    std::vector<LiveShipOffer> ships;   // only read while it is open, and it stays after that
    std::map<int, LiveHullPreview> previews;
    bool    bShipBusy = false;
    ZString strWarning;         // "Outpost in Altair is at risk", or empty
    ZString strWarningButton;   // "Go there". Empty if there is nothing to do
    LiveLaunchBase launch[c_cLiveLaunchBases];  // the first ones have a name, if any
    LiveOrders orders;
};

// The values behind the layout. It knows nothing of the game, so previews use it too.
class LiveBasePanel : public IObject {
public:
    typedef std::function<void(int idHull)> ShipClicked;    // a ship in the list that we can take

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    Changeable<float>   m_pfDoors, m_pfLitDoor;
    Changeable<ZString> m_pstrDoorHint, m_pstrShipDoorLine;
    Changeable<float>   m_rgpfDoorX[c_maxLaunchSlots], m_rgpfDoorY[c_maxLaunchSlots];
    Changeable<ZString> m_pstrLaunchFrom, m_pstrNotice, m_pstrLooking, m_pstrWarning, m_pstrWarningButton;
    Changeable<ZString> m_pstrNoView, m_pstrNoRadar;
    Changeable<bool>    m_pbProbeAsked;
    Changeable<bool>    m_pbViewButtons, m_pbCanFollow, m_pbFollows, m_pbFreeCamera;
    Changeable<bool>    m_pbNoticeUrgent;
    Changeable<ZString> m_rgpstrLaunchName[c_cLiveLaunchBases], m_rgpstrLaunchState[c_cLiveLaunchBases];
    Changeable<bool>    m_rgpbLaunchWarning[c_cLiveLaunchBases];
    Changeable<float>   m_pfRecipient, m_pfVerb;
    Changeable<ZString> m_pstrRecipient, m_pstrOrderHint;
    Changeable<bool>    m_rgpbVerbOn[c_cLiveVerbs];
    Changeable<bool>    m_pbWingsOpen;
    std::vector<LiveShipRow> m_ship;
    TRef<ContainerList> m_plistShip;

    // Only another ship makes the rows new: one that changes under the mouse would lose its click
    struct OfferRow {
        int                 id;
        std::string         strName;
        Changeable<ZString> pstrPrice, pstrNote;
        Changeable<bool>    pbNow, pbGray;
        Changeable<bool>    pbPreview, pbTake;
        Changeable<float>   pfSpeed, pfHull, pfSignature;
    };
    struct QuickList {
        std::vector<QuickHull> rows;
        int pointed = -1, preview = -1;
        bool enabled = false, open = false, busy = false;
    };
    std::shared_ptr<QuickList> m_quick = std::make_shared<QuickList>();
    std::shared_ptr<bool> m_ready = std::make_shared<bool>(false);
    Changeable<bool>    m_pbShipsOpen, m_pbShipJustTaken, m_pbOtherShips;
    std::vector<OfferRow> m_offers;
    TRef<ContainerList> m_plistOffers;
    ShipClicked         m_fnShip;

    void FillShip();
    void FillOffers(const std::vector<LiveShipOffer>& offers, const LiveBaseInfo& info);
    void SetOffers(const LiveBaseInfo& info);

public:
    LiveBasePanel(const LiveBaseInfo& info, const ShipClicked& fnShip);

    int GetPreviewHull() const { return m_quick->preview; }

    // "order.to.1" and so on
    static std::vector<std::string> GetOrderActionNames();

    // Adds what livebase.lua needs to the values of a screen.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const LiveBaseInfo& info);
};

// Reads the rest from the game, asks the server for the sector behind the panels, and does what the map and the buttons do only here.
class LiveBaseReader {
private:
    LiveViewRequest m_view;
    LiveViewWait    m_wait;
    int             m_idStation = -1;               // the base we were in at the last frame
    int             m_idLooking = c_noLiveSector;   // or else the view is of our base
    LiveMoveTracker m_move;
    bool            m_bLaunchAfter = false;         // Launch was pressed during the move
    std::string     m_strMoveTo, m_strMoveFrom, m_strShipBefore;
    ZString         m_strNotice, m_strWarning;
    ZString         m_strNoLaunch;                  // why we can't launch from our own base, or empty
    bool            m_bNoticeUrgent = false;
    float           m_secondsNotice = 0.0f;         // that it still shows
    int             m_versionMap = -1;              // the one that has our rings
    LiveWarningChooser m_warnings;
    int             m_idWarning = c_noLiveSector;   // the sector that it shows
    LiveWarningGuard m_guardWarning;
    LiveLaunchBases m_launchBases;
    std::vector<int> m_launchIds;                   // the stations on the buttons
    float           m_secondsLaunchBases = 0.0f;    // until they are looked for again
    LiveLaunchGuard m_guard;
    std::vector<int> m_loadoutBefore;               // our ship and everything in it when the move began
    bool            m_bLaunchNow = false;           // Update just said so
    bool            m_bLaunching = false;           // we asked the server to
    bool            m_bWingsOpen = false;
    LiveShipList    m_shipList;
    std::vector<LiveShipOffer> m_ships;             // in the list, while it is open
    std::map<int, Money> m_shipCosts;               // with their parts, by the id of the hull
    std::map<int, LiveHullPreview> m_previews;
    float           m_secondsShips = 0.0f;          // until the list is read again
    OverlayMask     m_omBefore = 0;                 // the panels that were open
    LiveShipTracker m_shipChange;
    std::string     m_strShipWanted;
    int             m_idShipToShow = -1;            // in the sector that we ask the server for next
    bool            m_bSectorReady = false;         // see LogDocking


    void UpdateMove(IstationIGC* pstation, float dt);
    void UpdateShipChange(float dt);
    void UpdateShips(IstationIGC* pstation, float dt);
    void OpenShips();
    void UpdateView(IstationIGC* pstation, float dt);
    void LogDocking(int idWanted);
    void UpdateWarning(float dt);
    void UpdateLaunchBases(IstationIGC* pstation, float dt);
    std::vector<int> FindLaunchBases(IstationIGC* pstation);
    void LaunchFrom(size_t iButton);
    void ShowProblem(const char* szNotice);
    LiveMapClick GetClick(IclusterIGC* pcluster) const;
    void StartMove(IstationIGC* pstation);
    void GoToSector(IclusterIGC* pcluster);
    void SayWhyNoMove(IclusterIGC* pcluster);
    void ReadMap(SectorMapInfo& map, IstationIGC* pstation) const;
    void ReadOrders(LiveOrders& orders) const;
    void DoOrder(const std::string& strAction);
    void LookAsAsked(IstationIGC* pstation);

public:
    ~LiveBaseReader();

    // To another base, or into another ship. While it is, the notice says so, and no box covers the screen
    static bool IsMovingQuietly();

    // Look at that sector, and at the ship in it if there is one and we see it. It can come from another screen that closes for it, so the
    // next Update of the one that shows then does it.
    static void AskToLook(IclusterIGC* pcluster, ImodelIGC* pmodel);

    // Call it every frame, but not before the screen is up: opening it can still tell the server to show us nothing. True if we
    // should launch now.
    bool Update(float dt);
    void Read(LiveBaseInfo& info, SectorMapInfo& map);

    // The sector whose details the map keeps, or c_noLiveSector
    int GetLookedAt() const { return m_idLooking; }

    // A click on the map. False if it does the same as in the hangar.
    bool ChooseSector(IclusterIGC* pcluster);

    // False for the buttons that do the same as in the hangar.
    bool DoAction(const std::string& strAction);

    // Changes our ship for this one, with the parts that it last had
    void TakeShip(int idHull);

    // The server has answered that, or a launch
    void OnPurchaseCompleted(bool bEverything) { m_shipChange.OnAnswer(bEverything); }

    // Other parts or prices
    void OnTechTreeChanged();

    // The list of wings and that of ships, for Escape
    bool HasOpenList() const { return m_bWingsOpen || m_shipList.IsOpen(); }
    void CloseList() { m_bWingsOpen = false; m_shipList.Close(); }
};

// Where the camera outside is. Stations don't move, so it only has to look for ours when it starts.
class LiveBaseCamera {
private:
    Vector      m_vecTarget = Vector(0, 0, 0);
    float       m_height = c_liveCameraHeight;
    float       m_distance = c_liveCameraDistanceNoBase;
    float       m_angle = 0.0f;
    float       m_seconds = 0.0f;
    bool        m_bArriving = false;
    Vector      m_vecPosition = Vector(0, 0, 0);
    Orientation m_orientation;

    void Place();

public:
    // Looks at our base if it is in this sector, or else at the largest one we see there. The point is what the server says to look at,
    // or null. When it arrives it comes in from farther away.
    void Start(IclusterIGC* pcluster, const Vector* pvecPoint, bool bArrives);
    void Update(float dt);

    const Vector& GetPosition() const           { return m_vecPosition; }
    const Orientation& GetOrientation() const   { return m_orientation; }
};

#endif
