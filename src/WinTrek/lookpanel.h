#ifndef _LOOKPANEL_H_
#define _LOOKPANEL_H_

#include <viewbuttons.h>
#include <smallsize.h>
#include <smallmove.h>
#include <smalltwice.h>
#include <functional>
#include <shipwarning.h>
#include <liveframe.h>
#include <livefront.h>
#include "secondview.h"
#include "hudparts.h"

// What the panels around the two live pictures show while the player looks at a sector (job 11b). The window fills it in, and
// flyingpanels.cpp hands it to Artwork/flying/look.lua.

enum LookEdge
{
    lookEdgeNone    = 0,
    lookEdgeShip    = 1,    // your ship has the mouse and the keys: around its picture, or its bars
    lookEdgeMap     = 2,    // the map has them
};

inline bool SectorButtonHeld(int button)
{
    const bool left = (button == 0) != (::GetSystemMetrics(SM_SWAPBUTTON) != 0);
    return (::GetAsyncKeyState(left ? VK_LBUTTON : VK_RBUTTON) & 0x8000) != 0;
}

constexpr bool c_bSectorTaps = c_bSmallTwice && c_bSmallSize && c_bSmallMove && c_bSmallPick;

struct LookPanelInfo
{
    bool            bLooking = false;       // otherwise nothing else counts
    bool            bViews = false;         // the four views count. If not, there are only the words about the controls
    bool            bSectorLarge = false;
    std::function<void(SizeRequest)> requestSize;
    std::function<void(SectorTap)> tap;
    unsigned tapId = 0;    // changes when a press is canceled
    bool sectorPointer = false, sectorOwns = false, sectorTurning = false;
    IclusterIGC* sector = nullptr;
    std::function<void(int,const Point&)> beginPull;
    int             view = shipViewBars;
    ShipViewLayout  layout;
    TRef<SecondView> live;
    ShipWarning     warning = ShipWarning::None;
    LookEdge        edge = lookEdgeNone;
    const char*     szHint = "";            // about the controls, with %s for the key. See LookControls::GetHint
    ZString         strShipSector;
    ZString         strMapSector;

    bool operator==(const LookPanelInfo& other) const
    {
        return bLooking == other.bLooking && bViews == other.bViews && bSectorLarge == other.bSectorLarge
            && view == other.view && layout.large == other.layout.large
            && layout.second == other.layout.second && layout.frame == other.layout.frame && layout.title == other.layout.title
            && layout.gauges == other.layout.gauges && warning == other.warning && edge == other.edge && szHint == other.szHint
            && strShipSector == other.strShipSector && strMapSector == other.strMapSector && live == other.live;
    }
};

TRef<Image> CreateSectorPick();

// The values behind the script. A click waits until TakeClick, because it can close the panel that it came from.
class LookPanel : public IObject
{
private:
    struct LiveSnap
    {
        HudPart::BoxRef box = std::make_shared<HudPart::Box>();
        TRef<SimpleModifiableValue<float>> x = new SimpleModifiableValue<float>(0.0f);
        TRef<SimpleModifiableValue<float>> y = new SimpleModifiableValue<float>(0.0f);
        TRef<Number> mode;
        unsigned id = 0;
        float size = 1.0f;
        bool resized = false;
    };

    TRef<HudPart>                              m_ppartLive;
    HudPart::BoxRef                            m_pboxLive;
    std::shared_ptr<LiveSnap>                   m_snap;
    TRef<Image>                                 m_pshipControls, m_psectorPick;
    TRef<WrapImage>                             m_pwrapControls;
    std::shared_ptr<bool>                       m_sectorLarge = std::make_shared<bool>(false);
    LookPanelInfo                               m_info;             // what the values have now
    TRef<SimpleModifiableValue<bool>>           m_pbLooking;
    TRef<SimpleModifiableValue<bool>>           m_pbGauges;
    std::map<std::string, TRef<SimpleModifiableValue<float>>>   m_numbers;
    std::map<std::string, TRef<SimpleModifiableValue<ZString>>> m_texts;
    bool                                        m_bClick = false;
    ShipViewClick                               m_click = ShipViewClick::Window;
    const char*                                 m_szHint = NULL;    // the one that m_texts has, with its key

    void SetArea(const std::string& strName, const ViewArea& area);
    std::shared_ptr<Exposer> CreateButton(ShipViewClick click);

public:
    LookPanel();
    Image* ForLiveMap(Image* shipControls);

    Boolean* GetLooking() { return m_pbLooking; }
    Boolean* GetGauges()  { return m_pbGauges; }        // the round gauges are over the second picture

    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& values);        // for look.lua
    void AddGaugesTo(std::map<std::string, std::shared_ptr<Exposer>>& values);  // for gauges.lua: where they go, and how large they are
    void AddPlacesTo(std::map<std::string, std::shared_ptr<Exposer>>& values);  // for places.lua: what the other panels keep clear of

    const LookPanelInfo& Read();        // once per frame
    bool IsSectorLarge() const { return m_info.bLooking && m_info.bSectorLarge; }
    void UpdateLive(bool shown);
    static FlightBox LiveBox();
    bool TakeClick(ShipViewClick& click);
};

#endif
