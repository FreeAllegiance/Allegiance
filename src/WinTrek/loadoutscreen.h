#ifndef _loadoutscreen_h_
#define _loadoutscreen_h_

#include "screen.h"
#include "basescreen.h"
#include "shopart.h"
#include "buyart.h"

//////////////////////////////////////////////////////////////////////////////
//
// The new loadout, shown while Ui.UseOldBaseUi is false. Its layout is
// Artwork/menubase/loadout.lua. The numbers and the rules for buying come
// from load.h, for this and the older screen.
//
//////////////////////////////////////////////////////////////////////////////

class ShipEditor : public Screen {
public:
    virtual bool CanLaunch() const = 0;
    virtual void QueueLaunch() = 0;
};

TRef<ShipEditor> CreateShipEditor(UiEngine& uiEngine, int pointed,
    const std::function<void()>& close, const std::function<void(bool)>& canLaunch);

// A number of a part, such as "Range" and "800"
struct LoadoutNumber {
    ZString strLabel;       // empty for a place with nothing in it
    ZString strValue;
    float   fBar;           // from 0 to 1, or -1 for no bar

    LoadoutNumber(const ZString& strLabel = "", const ZString& strValue = "", float fBar = -1.0f) :
        strLabel(strLabel), strValue(strValue), fBar(fBar) {}

    bool operator==(const LoadoutNumber& other) const;
};

// How full a bar of the ship is, with a mark for what the ship comes with
struct LoadoutStatistic {
    ZString strValue;
    float   fBar;           // from 0 to 1
    float   fFactory;

    LoadoutStatistic(const ZString& strValue = "", float fBar = 0.0f, float fFactory = 0.0f) :
        strValue(strValue), fBar(fBar), fFactory(fFactory) {}
};

enum class LoadoutGroup { Weapons, Missiles, Turrets, Equipment, Cargo };
const int c_cLoadoutGroups = 5;

struct LoadoutSlot {
    LoadoutGroup    group = LoadoutGroup::Weapons;
    ZString         strName;        // of its part, empty if it has none
    ZString         strAmount;      // or the gunner's name
    ZString         strModel;       // of the part, for its picture

    // while the mouse is over it
    ZString         strTitle;
    ZString         strDescription;
    std::vector<LoadoutNumber> numbers; // up to 6: the left column from the top, and then the right one
    ShopArt picture{};
    BuyArt art{};

    bool operator==(const LoadoutSlot& other) const;
};

// The list that takes the ship's place while it is open. A cargo slot holds any part, so its list has two columns.
enum class LoadoutList { None, Ships, Parts, CargoParts };

const int c_idEmptySlot = -1;   // the choice that empties the slot
const int c_idNoChoice = -2;

struct LoadoutChoice {
    int     id = c_idNoChoice;  // the ObjectID of the hull or part
    ZString strName;
    ZString strPrice;
    ZString strNote;            // "Flying now", "$2,450 short", or what unlocks it
    bool    bShort = false;     // the note says what we are short
    bool    bLocked = false;    // can't be chosen
    bool    bOther = false;     // in the second column, for parts of other ships
    ShopArt picture{};
    BuyArt  art{};
    ZString strModel;
    ZString strFlying;          // independent of the preview and shortfall
    ZString strIcon;            // its icon on F3, for a ship without a picture
};

struct HullPicture {
    std::string classPath, modernPath;
    TRef<Image> classic;
};

HullPicture GetHullPicture(Modeler* pmodeler, const ZString& model);

// A line in the list of ships for one that we can have. The cost is that of the whole ship.
LoadoutChoice GetShipChoice(int id, const ZString& strName, Money cost, Money shortfall, bool bLookingAt, const ZString& strFlying);

struct LoadoutBuyButton {
    ZString strText = "Confirm change";
    ZString strNarrow = "Confirm change";   // for a narrow window
    bool    bEnabled = false;
};

// bPaid is for a change that costs nothing more than the ship we have, and bOwned if there is no change at all.
LoadoutBuyButton GetBuyButton(Money cost, Money shortfall, bool bPaid, bool bOwned, bool bTeamCanCover, bool bModern);

// The order on the screen
enum LoadoutStatisticID { lsMaxSpeed, lsAcceleration, lsTurnRate, lsHitPoints, lsEnergy, lsScanRange, lsSignature, c_cLoadoutStatistics };

const int c_cSavedLoadouts = 10;

// What the new loadout shows
struct LoadoutInfo : BaseStatusInfo {
    int     idDoorBase = -1, cDoors = 0, litDoor = 0;
    ZString strShipDoorLine;
    ZString strShipValue;           // "+ $250 ship", empty for a free ship
    ZString strHull;
    ZString strModel;               // of the hull, such as "fig21"
    ZString strPrice;
    ZString strDescription;
    LoadoutStatistic stats[c_cLoadoutStatistics];
    ZString strDefense;
    std::vector<LoadoutSlot> slots;
    int     iPointed = -1;          // into the slots, -1 for none
    int     iPinned = -1;
    int     cCashSlots = 0;         // for cash only
    bool    rgbSaved[c_cSavedLoadouts] = {}; // whether the numbers 0 to 9 have a saved loadout for this hull
    ZString strHud;                 // the names of the HUD and its version
    bool    bModernPictures = false;    // the cyan ones
    LoadoutBuyButton buy;
    bool    bCanLaunch = true;
    bool    bCanSwitch = true;      // there is another ship for the arrows
    LoadoutList list = LoadoutList::None;
    std::vector<LoadoutChoice> choices;
    std::vector<LoadoutChoice> hulls;
    int     cHullCards = 11;        // a smaller panel can ask for fewer
    int     idPreview = c_idNoChoice;
    int     idLit = c_idNoChoice;   // the choice that stands out
    int     cListsShown = 0;        // a new number scrolls the list to that choice
    bool    bDetails = false;       // the mouse is over a part in the list, and the details are about that instead of a slot
    LoadoutSlot details;
    ChatPanelInfo chat;             // only the first notice and the newest line show
};

// What the mouse did. A slot goes by its index, and a choice in the list by its id. bOn tells whether it went there or left.
enum class LoadoutEvent { PointSlot, ClickSlot, PointChoice, ClickChoice, ClickHull, PointHull, ShipPage };
typedef std::function<void(LoadoutEvent event, int id, bool bOn)> LoadoutHandler;

// The new loadout's layout. It knows nothing of the game, so the previews in introscreen.cpp use it too.
class LoadoutLayout : public IObject {
private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    struct Statistic {
        Changeable<ZString> pstrValue;
        Changeable<float>   pfBar, pfFactory;
    };

    Modeler*            m_pmodeler;
    TRef<Number>        m_ptime;
    LoadoutHandler      m_fnHandler;

    Changeable<ZString> m_pstrBase, m_pstrShip, m_pstrKillBonus, m_pstrOrdersLabel, m_pstrOrders, m_pstrAboard, m_pstrLaunch,
        m_pstrMoney, m_pstrShipValue, m_pstrHull, m_pstrPrice, m_pstrDescription, m_pstrDefense, m_pstrHud;
    Changeable<float>   m_pfShields, m_pfHull, m_pfCashSlots;
    Statistic           m_stats[c_cLoadoutStatistics];
    Changeable<bool>    m_rgpbSaved[c_cSavedLoadouts];
    TRef<ChatPanel>     m_pchat;

    std::vector<LoadoutSlot>        m_slots;
    bool                            m_bModernPictures = false;
    std::vector<Changeable<bool>>   m_pointed;  // one for each slot
    bool                            m_bShipDetails = false;
    Changeable<bool>                m_pbCanChange;
    int                             m_iPointed = -1;
    TRef<ContainerList>             m_rgplistSlots[c_cLoadoutGroups];
    TRef<ContainerList>             m_plistPointed; // the slot under the mouse, or nothing

    // Everything in a choice but its name can change without making the list again
    struct Choice {
        int                 id;
        ZString             strName;
        bool                bLocked, bOther;
        Changeable<ZString> pstrPrice, pstrNote;
        Changeable<bool>    pbShort, pbLit;
        ShopArt             picture{};
        BuyArt              art{};
        ZString             strModel, strFlying;

        void Update(const LoadoutChoice& choice, bool bLit);
    };

    Changeable<float>               m_pfList, m_pfChoicesScroll, m_pfOthersScroll;  // the script scrolls too
    Changeable<ZString>             m_pstrBuy, m_pstrBuyNarrow, m_pstrShipCount;
    Changeable<bool>                m_pbCanBuy, m_pbCanLaunch, m_pbCanSwitch;
    std::vector<Choice>             m_choices;
    TRef<ContainerList>             m_plistChoices, m_plistOthers;
    std::vector<Choice>             m_hulls;
    TRef<ContainerList>             m_plistHulls;
    Changeable<float>               m_pfCapacity;
    Changeable<bool>                m_pbPreviousPage, m_pbNextPage;
    int                             m_page = 0, m_capacity = 0, m_idPreview = c_idNoChoice;
    int                             m_cListsShown = 0;
    bool                            m_bDetails = false;
    LoadoutSlot                     m_details;

    ZString             m_strModel;
    TRef<Image>         m_pimageShip;
    TRef<RectValue>     m_prectShip, m_prectSector;
    bool                m_bEmbedded = false;
    bool                m_bPlaces = false;
    bool                m_bShipDoors = false;
    Changeable<float>   m_pfDoors, m_pfLitDoor, m_pfShipDoorSpace;
    Changeable<ZString> m_pstrShipDoorLine;
    Changeable<float>   m_pfPicture, m_pfHeight, m_pfStats, m_pfUpgrades, m_pfSaved, m_pfBottom;
    Changeable<float>   m_pfView; // whole ship, small map or large map
    Changeable<ZString> m_pstrSector, m_pstrWait;
    TRef<DockedMap>     m_pmap;
    bool                m_bLarge = false;
    TRef<WrapImage>     m_pwrapShip;
    TRef<Image>         m_pimage;

    LoadoutLayout(Modeler* pmodeler, Number* ptime, const LoadoutHandler& fnHandler);
    std::shared_ptr<Exposer> ExposeEvent(LoadoutEvent event, int id, bool bOn);
    void FillSlots();
    void FillChoices(const std::vector<LoadoutChoice>& choices);
    void SetList(const LoadoutInfo& info);
    void SetStrip(const LoadoutInfo& info, int capacity);
    void FillPointed();
    std::map<std::string, std::shared_ptr<Exposer>> ExposePicture(const LoadoutSlot& slot);

public:
    typedef std::map<std::string, std::function<bool()>> Actions;

    // The names of the actions that the script needs.
    static const std::vector<std::string>& GetActionNames();

    // Logs how long the script takes. Null if it failed, and then lua.log says why.
    static TRef<LoadoutLayout> Create(UiEngine& uiEngine, Modeler* pmodeler, Number* ptime, const LoadoutInfo& info,
        const Actions& actions, const LoadoutHandler& fnHandler = nullptr, bool bSector = false, bool bEmbedded = false);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const LoadoutInfo& info);
    void TurnPage(int step) { m_page += step; }
    bool HasShipDetails() const { return m_bShipDetails; }
    bool HasSector() const { return m_pmap != nullptr; }
    void SwapViews() { m_bLarge = !m_bLarge; }
    void SetSector(IclusterIGC* pcluster, const ZString& name, const ZString& wait = "");

    Image* GetImage() { return m_pimage; }
};

// The turning 3D ship of the loadout, to draw over a scripted screen, which can't show 3D itself. It stands upright and is as
// large as fits in the rectangle all the way around. The rectangle is in pixels from the top left corner of the window, as in
// scripts, and can change. The model is one of Artwork's, such as "fig21". Null if it can't be loaded.
TRef<Image> CreateTurningShip(Modeler* pmodeler, Number* ptime, const ZString& strModel, RectValue* prect);

// The names that the game has for these, such as "Light" and "anti-utility"
const char* GetDefenseName(DefenseTypeID defense);
const char* GetWeaponDamageName(DamageTypeID damage);
const char* GetMissileDamageName(DamageTypeID damage);

#endif
