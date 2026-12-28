#ifndef _investpanel_h_
#define _investpanel_h_

#include "investsounds.h"
#include "loadout.h"
#include "buyart.h"

bool InvestSoundsEnabled();

//////////////////////////////////////////////////////////////////////////////
//
// The investments panel of the new hangar: what our side can build and
// research. Its layout is Artwork/menubase/investments.lua. The rules are in
// loadout.h, for this and the older pane.
//
//////////////////////////////////////////////////////////////////////////////

struct InvestRow {
    int         id = 0;             // the ObjectID of its bucket
    ZString     strName;            // "Build Miner (2/4)"
    ZString     strPrice;
    ZString     strStatus;
    std::string strPicture;         // its file in Artwork, empty if there is none
    ZString     strClassic;         // the picture of the older pane, to show instead
    float       fPaid = 0.0f;       // from 0 to 1
    float       fBuilt = 0.0f;
    bool        bAvailable = true;  // or something else has to come first. Then it only has a bar if it is paid for in part
    bool        bAlert = false;     // the status says why it can't be built now
    ZString     strDescription;
    IbucketIGC* pbucket = NULL;     // for comparing rows only
    ZString     strValue;
    float       fGold = 0.0f;
    float       fGreen = 0.0f;
    BuyArt      art{};
};

enum class InvestTab { Unlit, Lit, Selected };

// What the panel shows
struct InvestPanelInfo {
    bool                    bOpen = false;
    std::vector<InvestRow>  rows;
    int                     iSelected = -1;     // into the rows, -1 for none
    int                     iGroup = 0;         // the selected tab
    bool                    rgbLit[c_cInvestmentGroups] = {};
    bool                    bShowAll = false;
    bool                    bShowCompleted = true;
    int                     cListsShown = 0;    // a new number scrolls the list back to its start
    ZString                 strEmpty;           // in place of the rows when there are none

    // the selected row in large, otherwise the row under the mouse or the selection
    ZString                 strName;            // empty hides the rest
    ZString                 strCost;
    ZString                 strTime;
    ZString                 strDescription;
    ZString                 strNeeds;           // everything that has to come first
    ZString                 strMapHint;         // what the rings on the map mean, empty if there are none for it

    ZString                 strPaidLine;
    ZString                 strOwned;
    ZString                 strDuration;
    ZString                 strPayLabel;
    ZString                 strReady;

    // always about the selected one
    ZString                 strInvest = "Invest";
    ZString                 strPart = "Add 10%";
    bool                    bCanInvest = false;
    bool                    bCanPart = false;
    bool                    bLarge = false;
};

enum class InvestAction {
    Point,      // the mouse went to another row, or away from them all
    Select,     // clicked
    Invest,     // double click
    Part,       // right click
};

// The values behind the layout. It knows nothing of the game, so previews use it too.
class InvestPanel : public IObject {
public:
    // The row is its id. When the mouse points at something, bOn tells whether it went there or left.
    typedef std::function<void(InvestAction action, int id, bool bOn)> Handler;

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    // Everything in a row can change without making the row again
    struct Item {
        int                 id;
        IbucketIGC*         pbucket;
        std::shared_ptr<bool> pbDouble;
        Changeable<ZString> pstrValue;
        Changeable<float>   pfGold, pfGreen;
        std::string         strPicture;
        ZString             strClassic;
        Changeable<ZString> pstrName, pstrPrice, pstrStatus, pstrDescription;
        Changeable<float>   pfPaid, pfBuilt;
        Changeable<bool>    pbAvailable, pbAlert, pbSelected;
        BuyArt              art{};
    };

    std::vector<Item>       m_items;
    TRef<ContainerList>     m_plistRows;
    Changeable<bool>        m_pbOpen, m_pbShowAll, m_pbShowCompleted, m_pbCanInvest, m_pbCanPart, m_pbLarge;
    Changeable<float>       m_pfRowChoice, m_pfRowLimit;
    Changeable<float>       m_rgpfLocks[c_cInvestmentGroups];
    Changeable<float>       m_rgpfTabs[c_cInvestmentGroups];
    Changeable<float>       m_pfScroll;     // how far the list is scrolled, from 0 to 1. The script changes it too
    Changeable<ZString>     m_pstrEmpty, m_pstrName, m_pstrCost, m_pstrTime, m_pstrDescription, m_pstrNeeds, m_pstrInvest, m_pstrPart;
    Changeable<ZString>     m_pstrPaidLine, m_pstrOwned, m_pstrDuration, m_pstrPayLabel, m_pstrReady;
    int                     m_cListsShown = 0;
    Handler                 m_fnHandler;

    void FillRows(const std::vector<InvestRow>& rows);

public:
    InvestPanel(const InvestPanelInfo& info, const Handler& fnHandler);

    // The names of the actions that the script needs.
    static const std::vector<std::string>& GetActionNames();

    // Adds what investments.lua needs to the values of a screen.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const InvestPanelInfo& info);
};

// The picture for a model such as "ss510", or an empty text if Artwork doesn't have it
std::string GetInvestPicture(const ZString& strModel);

// The picture that the older pane has for a model, in its original colors.
ZString GetClassicInvestPicture(const ZString& strModel);

// The same for any of the cyan pictures. The prefix is 'i' for something to invest in and 'l' for a part of a ship.
std::string GetModernPicture(char chPrefix, const ZString& strModel);

// Reads the panel's contents from the game, and does what its rows and buttons say.
class InvestPanelReader {
private:
    Time    m_timeRead = Time::Now();
    bool    m_bChanged = true;      // don't wait for the next reading
    bool    m_bWasOpen = false;
    bool    m_bLarge = false;
    int     m_idSelected = -1;      // nothing at first, so that no click where the panel opens spends money
    int     m_idPointed = -1;

    IsideIGC* m_pside = NULL;
    std::map<int, IbucketIGC*> m_visible;
    int     m_idPaid = -1;
    Time    m_timePaid = Time::Now();

    IbucketIGC* VisibleBucket(int id) const;
    static void ReadRow(InvestRow& row, IbucketIGC* pbucket, bool justPaid);
    using ItemType = std::pair<int, int>; // bucket type and buyable id
    using WatchKey = std::pair<int, ItemType>; // bucket id and item
    struct Ownership {
        int count = -1;
        std::vector<int> ids;
        BaseArrival base;
    };
    std::map<ItemType, Ownership> m_counts;
    std::map<WatchKey, Ownership> m_watches;
    ImissionIGC* m_pmission = NULL;
    MissionID m_missionID = NA;
    Time m_timeReady = Time::Now();

    const Ownership& TeamCount(IbucketIGC* pbucket);
    void ReadDeliveries(InvestPanelInfo& info, Time now);
    void ReadDetails(InvestPanelInfo& info, IbucketIGC* pbucket);

public:
    // Call it every frame. It reads the game five times a second.
    void Read(InvestPanelInfo& info);

    void Do(InvestAction action, int id, bool bOn);
    void InvestInSelected(bool bPart);
    void ShowGroup(int iGroup);
    void ToggleShowAll();
    void ToggleShowCompleted();
    void DoAction(const std::string& strAction); // one of InvestPanel::GetActionNames, except the one that closes it
};

#endif
