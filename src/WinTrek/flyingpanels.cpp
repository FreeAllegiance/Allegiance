#include "pch.h"
#include "consoledata.h"
#include "console.h"
#include "scriptvalue.h"
#include "basescreen.h"
#include "chatpanel.h"
#include "flyingpanels.h"
#include "podpanel.h"
#include "flightorders.h"
#include "cockpitplaces.h"
#include "flighteye.h"
#include "eyeplaces.h"
#include "flightrings.h"
#include "flighttarget.h"
#include "flightmapbox.h"
#include "flightlists.h"
#include "sectorsight.h"
#include "flyingtext.h"
#include "gamefeatures.h"
#include "gamecontrols.h"
#include "hudgrounds.h"
#include <hudkeep.h>
#include "hudparts.h"
#include "indicator.h"
#include "investpanel.h"
#include "largemap.h"
#include "lookpanel.h"
#include "namestrip.h"
#include "panelareas.h"
#include "sectormappanel.h"
#include "symbolpictures.h"
#include "teamspanel.h"
#include <arcgauge.h>
#include <cargoicons.h>
#include <hudpartmouse.h>
#include <hudstyles.h>
#include <oldparts.h>
#include <ordericons.h>
#include <scoreboard.h>
#include <trainingpointers.h>
#include <twoplaces.h>
#include <weaponrows.h>

extern unsigned g_controlsOpened;

namespace {
    const float c_secondsPerCostLine = 60.0f;
    const float c_secondsPerScores = 1.0f;

    const float  c_secondsPaged = 10.0f;    // as in ChatListPaneImpl::AutoscrollOff
    const size_t c_cNewestMessages = c_cChatLinesMax;   // enough for the most lines that the menu allows, because each takes one at least

    // The pilot's name for a gunner, TurretOfImage in dialog.mdl: where it starts, down from the top of the window, and the gap over it
    // when it has to move. weapons_top in Artwork/flying/places.lua has the same gap.
    const float c_turretTop = 75.0f;
    const float c_turretGap = 4.0f;

    // The old panels that the player can have inside the Modern style (MoveOldPanels): their places in dialog.mdl, in pixels of any window.
    // Those at the top count down from there, and the others up from the bottom.
    const float c_oldGap = 8.0f;                // between one of them and a Modern panel
    const float c_oldNewsTop = 8.0f;            // CriticalTipImage, and 12 more for each line of chat
    const float c_oldTipsTop = 34.0f;           // the third line. They are 600 wide
    const float c_oldTipsWidth = 600.0f;
    const float c_oldTypingBottom = 148.0f;     // ChatCompositionImage
    const float c_oldTargetTop = 159.0f;        // TargetDisplayImage, at the bottom middle
    const float c_oldWeaponsBottom = 40.0f;     // MergedInventoryPaneImage, whose left edge is 250 from the right one of the window
    const float c_oldWeaponsLeft = 250.0f;
    const float c_glassTargetTop = 30.0f;       // GHLargeTargetView, the only target display at the top right: 300 high
    const float c_glassTargetHeight = 300.0f;
    const float c_glassTargetLeft = 230.0f;     // from the right

    double GetMilliseconds()
    {
        static const double s_perMillisecond = []() {
            LARGE_INTEGER frequency;
            QueryPerformanceFrequency(&frequency);
            return (double)frequency.QuadPart / 1000.0;
        }();
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return (double)counter.QuadPart / s_perMillisecond;
    }

    // The launch camera has its own flag. In the command view from a ship, the flags of the cockpit are off (UpdateOverlayFlags in WinTrek.cpp).
    // The flags don't follow a ship that is lost or docks while that camera is on, so the ship is asked too.
    PanelView GetView(OverlayMask om)
    {
        return GetPanelView((om & (ofInCockpit | ofInChase)) != 0, (om & ofInFlightCommand) != 0, (om & ofInStationCommand) != 0,
            (om & ofGloatCam) != 0, (om & ofInFlight) && trekClient.GetShip() && trekClient.GetShip()->GetCluster() != NULL);
    }

    // Whether ModelData::GetPercentHitPoints and GetPercentShields know something about it. Otherwise they say 0.
    bool IsConditionKnown(ImodelIGC* pmodel)
    {
        return pmodel->GetCluster() && trekClient.GetShip()->CanSee(pmodel)
            && (pmodel->GetCluster() == trekClient.GetCluster() || pmodel->GetCluster() == GetWindow()->GetSceneCluster()
                || pmodel == trekClient.GetShip()->GetStation());
    }

    // What is known of the target's ship: its hull now, or the last one seen, as in ModelData::GetModelTypeDesc. May be null.
    const IhullTypeIGC* GetKnownHull(IshipIGC* pship, bool bInSight)
    {
        if (bInSight)
            return pship->GetBaseHullType();
        const PlayerInfo* ppi = (PlayerInfo*)(pship->GetPrivateData());
        const HullID hid = ppi ? ppi->LastSeenShipType() : NA;
        return hid != NA ? trekClient.m_pCoreIGC->GetHullType(hid) : nullptr;
    }

    TargetKind GetTargetKind(ImodelIGC* pmodel, const IhullTypeIGC* phull)
    {
        switch (pmodel ? pmodel->GetObjectType() : OT_invalid) {
        case OT_ship:
            if (!phull)
                return TargetKind::Other;
            if (phull->HasCapability(c_habmLifepod))
                return TargetKind::Pod;
            return phull->HasCapability(c_habmFighter) ? TargetKind::Fighter : TargetKind::LargeShip;
        case OT_station:    return TargetKind::Base;
        case OT_asteroid:   return TargetKind::Asteroid;
        case OT_probe:      return TargetKind::Probe;
        case OT_mine:       return TargetKind::Mine;
        default:            return TargetKind::Other;
        }
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// PanelPointers
//
// Where a training mission points at the parts of one panel. Its script says it,
// because only that knows where they are (places.point_at in
// Artwork/flying/places.lua).
//
//////////////////////////////////////////////////////////////////////////////

class PanelPointers : public IObject
{
private:
    struct Part
    {
        TRef<Number> px, py, pxBend, pyBend;
        TRef<Number> pshown;    // 0 while the panel doesn't have it
    };
    std::map<std::string, Part> m_parts;

    static float Read(Number* pnumber)
    {
        pnumber->Update();
        return pnumber->GetValue();
    }

public:
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
    {
        TRef<PanelPointers> pthis = this;
        typedef std::function<void(sol::this_state, std::string, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> PlaceFunction;
        map["Pointer place"] = TypeExposer<PlaceFunction>::Create(PlaceFunction(
            [pthis](sol::this_state state, std::string strPart, TRef<Number> px, TRef<Number> py, TRef<Number> pxBend, TRef<Number> pyBend, TRef<Number> pshown) {
                if (!px || !py || !pxBend || !pyBend || !pshown)
                    throw std::runtime_error("Pointer place needs a name, two points and whether it shows");
                pthis->m_parts[strPart] = { px, py, pxBend, pyBend, pshown };
                // not if another script gave a new one since, as after a change of colors
                AtScriptClose(state, [pthis, strPart, px]() {
                    auto found = pthis->m_parts.find(strPart);
                    if (found != pthis->m_parts.end() && (Number*)found->second.px == (Number*)px)
                        pthis->m_parts.erase(found);
                });
            }
        ));
    }

    bool Get(const std::string& strPart, PointerPlace& place) const
    {
        const auto found = m_parts.find(strPart);
        if (found == m_parts.end() || Read(found->second.pshown) < 0.5f)
            return false;
        const Part& part = found->second;
        place = { Read(part.px), Read(part.py), Read(part.pxBend), Read(part.pyBend) };
        return true;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// FlyingPanel
//
// One panel: its script, the switch of the old panel, and what it costs. It
// is an empty image unless it shows. GetPanelLook in hudstyles.h picks the
// old or the new one.
//
//////////////////////////////////////////////////////////////////////////////

class FlyingPanel : public WrapImage
{
public:
    typedef std::map<std::string, std::shared_ptr<Exposer>> Values;

    // What lies over what, from the bottom to the top
    enum class Layer
    {
        Panel,
        Moved,      // the bars and moved parts below the windows (ArrangeMoved)
        Window,     // what a key opens for a while: a list with buttons, or the line that the player types
        LargeMap,
        Message,    // a warning or a question
        Count
    };

    struct Options
    {
        int             viewsNew = viewAll;     // the views that have the new one, bits of PanelView
        bool            bOldInOther = true;     // the old one shows in the hangar or the loadout as well
        OverlayMask     omOldInOther = ofInHangar | ofInLoadout;    // there it has one of these flags, as in dialog.mdl. 0 if it always shows
        TRef<Boolean>   pboolInMenu;            // the player can switch the panel off, old or new. Null if not. The old one reads it too
        int             viewsAlways = 0;        // the views where that choice doesn't count, bits of PanelView
        bool            bMouse = false;         // the mouse works on it
        HudStylePart    stylePart = HudStylePart::Count;    // the player can have an older look of it in the Modern style too, see hudstyles.h
        int             viewsOlder = viewAll;   // the views where that choice counts, bits of PanelView
        bool            bInHangar = false;      // the new one also shows in the new hangar, at its place in the command view of a base
        bool            bInAnyHangar = false;   // the same with every style, and also in the one without the live base
        PanelAreas::Keep keepNamesOff = PanelAreas::Keep::Block;    // where no name in space can be
        std::map<std::string, std::function<bool()>> actions;       // what the buttons call that a script shares with the hangar
        TRef<HudPart>   ppart;                  // the player can move it. Null if not
        HudPart::BoxRef pbox;                   // where its script draws that part. AddPanel makes it
        TRef<HudPart>   ppartOfBar;             // the panel is the bar, the corner and the pin of this part. Null if not
        TRef<Boolean>   pboolBarInFront;        // that part shows something in Layer::Message, so its bar lies over that. Null if it never does
        TRef<FlyingPanel> ppanelStatus;         // only the main gauges give way to the Software bar
        Layer           layer = Layer::Panel;
    };

private:
    const std::string       m_strName;
    const char*             m_szScript;
    TRef<ModifiableBoolean> m_pboolShowOld;
    Options                 m_options;
    Values                  m_values;
    TRef<PanelPointers>     m_ppointers;
    TRef<Image>             m_pimageScript;     // null until it shows for the first time
    bool                    m_bFailed = false;
    bool                    m_bShowsNew = false;
    bool                    m_bOpen = true;
    std::vector<NameArea>   m_drawn;        // where it drew something in the last frame
    double                  m_msCost = 0.0;
    int                     m_cFrames = 0;

    void SetShowOld(bool bShowOld)
    {
        if (m_pboolShowOld->GetValue() != bShowOld)
            m_pboolShowOld->SetValue(bShowOld);
    }

    void Load(UiEngine& uiEngine)
    {
        const double msStart = GetMilliseconds();
        m_pimageScript = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(m_szScript, m_options.actions, m_values));
        m_pimageScript->Update();
        debugf("Flying panels: %s took %d ms\n", m_szScript, (int)(GetMilliseconds() - msStart));
    }

public:
    FlyingPanel(const std::string& strName, const char* szScript, ModifiableBoolean* pboolShowOld, const Options& options, const Values& values) :
        WrapImage(Image::GetEmpty()),
        m_strName(strName),
        m_szScript(szScript),
        m_pboolShowOld(pboolShowOld),
        m_options(options),
        m_values(values),
        m_ppointers(new PanelPointers())
    {
        m_ppointers->AddTo(m_values);
        SetShowOld(true);
    }

    ~FlyingPanel()
    {
        SetShowOld(true);
    }

private:
    PanelLook GetLook(bool bModern, PanelView view, bool bOldInOther, bool bLoaded) const
    {
        if (m_options.bInAnyHangar && view == viewOther && GetWindow()->IsShowingNewHangar()) {
            view = viewCommandInBase;
            bModern = true;
        }
        if (m_options.bInHangar && view == viewOther && GetWindow()->IsShowingLiveBase())
            view = viewCommandInBase;
        const bool bHidden = m_options.pboolInMenu && !m_options.pboolInMenu->GetValue() && !(view & m_options.viewsAlways);
        if (bModern && IsOlderIn(view))
            return bHidden ? PanelLook::Neither : PanelLook::Old;
        return GetPanelLook(bModern, view, m_options.viewsNew, bOldInOther, bLoaded, m_bFailed, bHidden);
    }

    // The player chose an older look for this part of the Modern style. It shows where the new one would, and nowhere else.
    bool IsOlderIn(PanelView view) const
    {
        return m_options.stylePart != HudStylePart::Count && (view & m_options.viewsNew & m_options.viewsOlder)
            && GetWindow()->GetPartStyle(m_options.stylePart) != hudModern;
    }

    void RunScript(UiEngine& uiEngine)
    {
        if (!m_pimageScript)
            Load(uiEngine);

        const double msStart = GetMilliseconds();
        m_pimageScript->Update();
        m_msCost += GetMilliseconds() - msStart;

        // A script that works is never empty, not even with nothing to show: see Artwork/flying/target.lua
        if (m_pimageScript->GetBounds().GetRect().IsEmpty()) {
            debugf("Flying panels: %s failed, so the old panel stays for this game. See lua.log\n", m_szScript);
            m_bFailed = true;
            m_pimageScript = nullptr;
        }
    }

public:
    bool IsOff() const
    {
        const HudPart* part = m_options.ppartOfBar ? m_options.ppartOfBar : m_options.ppart;
        return part && part->IsOff();
    }

    // What the Modern style shows in this view. A script that isn't loaded yet counts as loaded, because it will be.
    PanelLook GetModernLook(PanelView view) const
    {
        return GetLook(true, view, m_options.bOldInOther, true);
    }

    bool OffIn(PanelView view) const
    {
        return IsOff() && GetModernLook(view) == PanelLook::New;
    }

    // The same, if the old one shows there because the player chose it, and not because the script failed
    bool ShowsOlder(PanelView view) const
    {
        return IsOlderIn(view) && GetModernLook(view) == PanelLook::Old;
    }

    // Whether the switch of the old one is on, in any style
    bool ShowsOld() const
    {
        return m_pboolShowOld->GetValue();
    }

    // Loads the script before it is needed. False if there was nothing to do.
    bool Preload(UiEngine& uiEngine)
    {
        if (m_pimageScript || m_bFailed)
            return false;
        RunScript(uiEngine);
        m_msCost = 0.0;
        return true;
    }

    // Picks the old or the new one. True if the new one shows. Its script is run only then, and loaded if it wasn't yet.
    bool Pick(UiEngine& uiEngine, bool bModern, PanelView view, OverlayMask om)
    {
        // Without its flags the old one is on its way out. The new hangar has none of them, and the old map and weapons slid away over it.
        const bool bOldInOther = m_options.bOldInOther && (m_options.omOldInOther == 0 || (om & m_options.omOldInOther) != 0);
        if (GetLook(bModern, view, bOldInOther, true) == PanelLook::New)
            RunScript(uiEngine);

        const PanelLook look = GetLook(bModern, view, bOldInOther, m_pimageScript != nullptr);
        const bool bNew = look == PanelLook::New;
        m_bShowsNew = bNew;
        if (bNew)
            ++m_cFrames;
        const bool open = PartShows(m_bOpen, bNew && IsOff());
        SetImage(bNew && open ? (Image*)m_pimageScript : Image::GetEmpty());     // this also lets go of the mouse
        // An older look that the player chose also goes where the new one would be covered
        const bool bOld = (!bModern && !bNew) || (look == PanelLook::Old && (open || !IsOlderIn(view)));
        SetShowOld(bOld && !(m_options.ppanelStatus && m_options.ppanelStatus->ReplacesGauges()));
        return bNew;
    }

    // For a panel that a key hides and that the mouse works on: a script that hides itself would keep a mouse that is dragging. The
    // old one stays hidden too, as it would be seen sliding away. It counts from the next Pick.
    void SetOpen(bool bOpen)
    {
        m_bOpen = bOpen;
    }

    bool ShowsNew() const
    {
        return m_bShowsNew && PartShows(m_bOpen, IsOff());
    }

    bool ShowsStatus() const
    {
        return ShowsNew() && m_options.pbox->pshown && m_options.pbox->pshown->GetValue() > 0.5f;
    }

    // Switching off the Software bar must not uncover the old one underneath.
    bool ReplacesGauges() const
    {
        return ShowsStatus() || (m_bShowsNew && IsOff());
    }

    bool HasPart(HudPart* ppart) const
    {
        return m_options.ppart == ppart;
    }

    // Windows stay above moved parts. Their bars follow the same order as their panels.
    bool IsUnder(HudPart* ppart, const std::vector<HudPart*>& windows) const
    {
        if (m_options.pboolBarInFront && m_options.pboolBarInFront->GetValue())
            return false;
        const HudPart* pown = m_options.ppartOfBar ? m_options.ppartOfBar : m_options.ppart;
        const auto window = std::find(windows.begin(), windows.end(), ppart);
        if (window != windows.end()) {
            if (m_options.layer == Layer::Window)
                return pown && std::find(windows.begin(), window, pown) != window && ppart->Covers(m_drawn);
            return m_options.layer == Layer::Panel && ppart->Covers(m_drawn);
        }
        return pown != ppart && m_options.layer == Layer::Panel && (!pown || pown->GetOrder() < ppart->GetOrder()) && ppart->Covers(m_drawn);
    }

    bool IsBar() const
    {
        return m_options.ppartOfBar != nullptr;
    }

    // Where it draws this part that the player can move, or null if it doesn't show it
    HudPart::BoxRef GetBox(HudPart* ppart) const
    {
        return m_options.ppart == ppart && ShowsNew() ? m_options.pbox : nullptr;
    }

    // What it drew in the last frame, in pixels of the window
    const std::vector<NameArea>& GetDrawn() const
    {
        return m_drawn;
    }

    bool HasFailed() const
    {
        return m_bFailed;
    }

    // Where a training mission points at this part of it. False if the new one doesn't show, or not that part.
    bool GetPointerPlace(const std::string& strPart, PointerPlace& place) const
    {
        return ShowsNew() && m_ppointers->Get(strPart, place);
    }

    // Where the new one is, if its script tells that (places.tell_box in Artwork/flying/places.lua) and it has something to show
    bool GetShownRect(Rect& rect) const
    {
        PointerPlace place;
        if (!GetPointerPlace("Box", place))
            return false;
        rect = Rect(place.x, place.y, place.xBend, place.yBend);
        return true;
    }

    // How far down from the top of the window the new one goes. 0 if it has nothing to show, because then it is only the one pixel.
    float GetBottom()
    {
        const float bottom = ShowsNew() ? m_pimageScript->GetBounds().GetRect().YMax() : 0.0f;
        return bottom > 1.0f ? bottom : 0.0f;
    }

    void Render(Context* pcontext) override
    {
        m_drawn.clear();
        if (m_pboolShowOld->GetValue())
            return;
        const double msStart = GetMilliseconds();
        {
            PanelAreas::Watch watch(pcontext, m_options.keepNamesOff);
            WrapImage::Render(pcontext);
            watch.TakeDrawn(m_drawn);
        }
        m_msCost += GetMilliseconds() - msStart;
    }

    // Adds "target 0.12 ms" to the line and starts again. Nothing if it didn't show.
    void TakeCost(ZString& strLine)
    {
        if (m_cFrames > 0) {
            char sz[80];
            _snprintf_s(sz, _TRUNCATE, "%s%s %.2f ms", strLine.IsEmpty() ? "" : ", ", m_strName.c_str(), m_msCost / m_cFrames);
            strLine += sz;
        }
        m_msCost = 0.0;
        m_cFrames = 0;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// FlyingPanels
//
//////////////////////////////////////////////////////////////////////////////

class FlyingPanelsImpl : public FlyingPanels
{
private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    TRef<UiEngine>                  m_puiEngine;
    std::vector<TRef<FlyingPanel>>  m_panels;
    TRef<GroupImage>                m_pgroup;       // all of the panels but those in the next one
    TRef<GroupImage>                m_pgroupMouse;  // the ones that the mouse works on
    TRef<GroupImage>                m_pgroupTop;    // the other layers
    Changeable<bool>                m_pbOverOld;    // a part that the player moved lies over one of an older look, so these layers go over those (ArrangeMoved)
    TRef<Image>                     m_pimageTop;    // their place under the older parts, and the one over them
    TRef<Image>                     m_pimageFront;
    TRef<GroupImage>                m_layers[(int)FlyingPanel::Layer::Count];   // in it. None for Layer::Panel, which has the two groups above

    // A panel that the player can move. It is in its place among the others, or in the one in Layer::Moved
    struct MovablePanel
    {
        HudPart*        ppart;
        TRef<Image>     ppanel;
        TRef<Image>     pimageMoved;        // the same, and under it what keeps clicks from what it hides
        TRef<WrapImage> pplace;
        TRef<WrapImage> pplaceMoved;
    };
    std::vector<MovablePanel>       m_movable;

    // What is in Layer::Moved: those places, and the bars, which are always there. A part's bar comes after its panels
    struct MovedImage
    {
        HudPart*        ppart;
        TRef<Image>     pimage;
    };
    std::vector<MovedImage>         m_moved;
    TRef<GroupImage>                m_pwindows;
    std::map<HudPart*, TRef<GroupImage>> m_windowPairs;
    std::vector<HudPart*>           m_windowOrder;
    std::vector<int>                m_movedOrders;  // how far up each of them lies now, see HudPart::GetOrder
    std::vector<TRef<HudPart>>      m_parts;
    TRef<FlyingPanel>               m_ppanelFirstBar;   // of the bars, which are the last panels
    Changeable<bool>                m_pbNewsInFront;    // big news or a vote shows, which lie over all parts
    TRef<HudPart>                   m_ppartStatus;
    TRef<FlyingPanel>               m_ppanelStatus;
    TRef<Boolean>                   m_pboolCenterInMenu;
    TRef<ModifiableBoolean>         m_pboolStatus;
    Changeable<float>               m_pfStatusEnd;
    TRef<HudPart>                   m_ppartChat;
    Changeable<float>               m_pfChatStart;
    TRef<HudPart>                   m_ppartOrders, m_ppartTarget, m_ppartInvest, m_ppartScores, m_ppartRings;
    struct FirstBox {
        FlightBox (*get)(int, int, bool);
        Changeable<float> x, y, width, height;
    };
    std::vector<FirstBox>           m_flightBoxes;
    FirstBox                        m_eyeBox = {};
    TRef<FlyingPanel>               m_ppanelEye;
    Changeable<bool>                m_pbEyeSeen;
    Changeable<float>               m_pfEyeReplacesSeen, m_pfKeepLookWords;
    TRef<HudPart>                   m_ppartWeapons, m_ppartCargo;
    TRef<SimpleModifiableValue<bool>> m_pbPointer;  // the mouse pointer is on the screen
    TRef<SimpleModifiableValue<bool>> m_pbEmptyShows;   // and one of those parts isn't pinned
    TRef<WrapImage>                 m_pwrap;        // the group, or empty while none of them shows
    TRef<Image>                     m_pimage;
    bool                            m_bTiming = false;
    Time                            m_timeCostStart;

    Changeable<float>   m_pfRingDiameter, m_pfTargetClearance;
    Changeable<bool>    m_pbHasTarget;
    Changeable<bool>    m_pbTargetIsShip;
    Changeable<bool>    m_pbTargetHasArmor, m_pbTargetHasShield;
    Changeable<bool>    m_pbTargetInRange;
    Changeable<ZString> m_pstrTargetName;
    Changeable<ZString> m_pstrTargetBonus;
    Changeable<ZString> m_pstrTargetRange;
    Changeable<ZString> m_pstrTargetSpeed;
    Changeable<ZString> m_pstrTargetIntercept;
    Changeable<ZString> m_pstrTargetKind;       // empty if it has an icon
    Changeable<float>   m_pfTargetArmor, m_pfTargetShield;
    Changeable<float>   m_pfTargetRed, m_pfTargetGreen, m_pfTargetBlue;

    // One item each, replaced only when it is another one: a drawing's colors and an exposed picture can't change.
    TRef<ContainerList> m_plistTargetSide;
    TRef<ContainerList> m_plistTargetIcon;
    TRef<Surface>       m_psurfaceTargetIcon;   // the one in the list, or null

    // The newest first, and empty from where there are no more
    static const int    c_cTips = 3;
    static const int    c_cNews = 4;
    Changeable<ZString> m_vpstrTips[c_cTips];
    Changeable<ZString> m_vpstrNews[c_cNews];
    Changeable<bool>    m_pbHasVote;
    Changeable<ZString> m_pstrVoteQuestion;
    Changeable<ZString> m_pstrVoteKeys;

    // What else is on the screen, so that the messages keep clear of it (Artwork/flying/places.lua)
    TRef<Number>        m_pnumberChatLines;     // NumChatLines in dialog.mdl
    Changeable<float>   m_pfChatLines;
    Changeable<float>   m_pfChatRows;           // the player's choice for the new chat, which can be more than the old one has room for
    Changeable<float>   m_pfChatLineHeight;
    Changeable<bool>    m_pbNewChatShows;
    Changeable<float>   m_pfNewChatBottom;      // where the new chat ends, which depends on how its text wraps
    Changeable<bool>    m_pbNewTypingShows, m_pbOldTypingShows;
    Changeable<bool>    m_pbOldTipsShow;        // only if the player chose them
    Changeable<bool>    m_pbNewTargetShows, m_pbOldTargetShows;
    Changeable<bool>    m_pbOldNewsShows, m_pbOldVoteShows;
    Changeable<float>   m_pfOldRoomBottom;      // where the old waiting-room text ends, 0 if it doesn't show
    Changeable<bool>    m_pbNewOrdersShow, m_pbOldOrdersShow, m_pbOldPillsShow;
    Changeable<bool>    m_pbModernPlaces;       // the chat at the bottom left and the map at the top right. Never in the command view
    Changeable<bool>    m_pbInCommand;          // the command view
    Changeable<bool>    m_pbInBase;             // and the player is in a base
    Changeable<bool>    m_pbLooking;            // or it shows another sector than the one that the ship is in
    Changeable<ZString> m_pstrLooking;          // that one, or empty
    Changeable<ZString> m_pstrNoRadar;          // why the sector in the command view is dark or empty, or empty itself
    Changeable<bool>    m_pbNoRadar;            // it says something
    Changeable<bool>    m_pbProbeAsked;         // the button for a probe was pressed just now
    Changeable<bool>    m_pbViewButtons;        // the player can move the view of the sector in the command view, see "StartPull" in Treki.h
    Changeable<float>   m_pfNamesLevel;
    Changeable<ZString> m_pstrNamesKey;
    unsigned            m_controlsOpened = g_controlsOpened;
    Changeable<bool>    m_pbNamesStrip;
    Changeable<bool>    m_pbCanFollow, m_pbFollows, m_pbFreeCamera;
    TRef<FlyingPanel>   m_ppanelTarget, m_ppanelNews, m_ppanelVote, m_ppanelRoom, m_ppanelOrders, m_ppanelLives, m_ppanelShip;
    PanelView           m_view = viewOther;

    // The waiting-room text. The title and the countdown have places of their own, and the other lines follow without a gap.
    static const int    c_cRoomLines = 8;
    Changeable<ZString> m_pstrRoomTitle;
    Changeable<ZString> m_pstrRoomCountdown;
    Changeable<ZString> m_vpstrRoomLines[c_cRoomLines];
    Changeable<float>   m_vpfRoomKinds[c_cRoomLines];   // 0 is a hint, 1 a notice and 2 plain, as in places.lua

    Changeable<bool>    m_pbShowLastOrders;
    Changeable<ZString> m_pstrQueuedOrder;
    Changeable<ZString> m_pstrAcceptedOrder;
    Changeable<bool>    m_pbHasLives, m_pbHasKills;
    Changeable<bool>    m_pbHasClock;           // the game ends at a time
    Changeable<ZString> m_pstrClock;
    Changeable<ZString> m_pstrLives, m_pstrKills;

    TRef<Number>        m_pnumberThrottle;      // playerThrottle in dialog.mdl
    TRef<Number>        m_pnumberFlash;         // Flash in dialog.mdl: 1 for moments after the ship is hit
    Changeable<float>   m_pfThrust, m_pfFuel, m_pfAmmo, m_pfEnergy, m_pfArmor, m_pfShield;  // 0 to 1, in whole percents
    Changeable<bool>    m_pbFlash;
    Changeable<ZString> m_pstrSpeed, m_pstrSignature, m_pstrBonus;
    Changeable<bool>    m_pbAutopilot, m_pbArtifact, m_pbCloaked, m_pbVectorLock, m_pbFlag, m_pbSeen;

    // The ship and the base in the command view, with the values above
    Changeable<bool>    m_pbNewShipShows;
    Changeable<ZString> m_pstrShipLine, m_pstrShipBonus, m_pstrShipSignature;
    Changeable<bool>    m_pbIsPod;
    Changeable<float>   m_pfEndurance;
    Changeable<bool>    m_pbHasStation;
    Changeable<ZString> m_pstrStation;
    Changeable<float>   m_pfStationArmor, m_pfStationShield;
    Changeable<float>   m_pfStationRed, m_pfStationGreen, m_pfStationBlue;
    Changeable<ZString> m_pstrVersion;

    // The order buttons. What was clicked waits for the end of the next Update, like a click on the map.
    static const int    c_cRecipientButtons = 4;    // without the wings
    static const int    c_cVerbs = c_cidMax - c_cidAttack;
    Changeable<bool>    m_pbNewBarShows;
    Changeable<float>   m_pfRecipient, m_pfVerb;    // the numbers of FlyingValues
    Changeable<ZString> m_pstrRecipient;
    Changeable<ZString> m_pstrRockHint;
    Changeable<bool>    m_vpbVerbOn[c_cVerbs];
    Changeable<bool>    m_pbWingsOpen;              // the list of wings
    TRef<FlyingPanel>   m_ppanelBar, m_ppanelBack;

    // What is around the two live pictures while the player looks at a sector
    TRef<LookPanel>     m_plook;
    TRef<FlyingPanel>   m_ppanelLook, m_ppanelGauges, m_ppanelWindowGauges, m_ppanelVersion;
    std::function<void(ConsoleData*)> m_fnPressed;  // what the button that was clicked does, or null

    // What can change inside a row of the weapons panel without making its images again
    struct WeaponItem {
        Changeable<ZString> pstrText;
        Changeable<float>   pfBar;          // 0 without one, 1 while arming and 2 while mounting, as in weapons.lua
        Changeable<float>   pfFraction;
        Changeable<bool>    pbPicked, pbOutOfAmmo, pbLonger;
    };
    Changeable<bool>        m_pbWeaponsOpen;
    Changeable<float>       m_pfWeaponsMinimum, m_pfCargoMinimum;
    Changeable<ZString>     m_pstrShipType;
    struct RowList {
        std::vector<WeaponRow>  rows;       // the ones in the list
        std::vector<WeaponItem> items;      // one for each of them
        TRef<ContainerList>     plist = new ContainerList({});
    };
    RowList                 m_weapons, m_cargo;
    TRef<FlyingPanel>       m_ppanelWeapons, m_ppanelCargo;

    // What happens to the player: an escape pod, a ripcord or no lives left. One at a time, as in state.lua
    enum class State { None, Ripcord, Pod, NoLives };
    State                   m_state = State::None;
    Changeable<float>       m_pfState;
    Changeable<bool>        m_pbStateBox;       // it has a box over the tips
    Changeable<ZString>     m_pstrState;
    Changeable<bool>        m_pbHasTurretOf;
    Changeable<ZString>     m_pstrTurretOf;     // the pilot's name, for a gunner

    // The scores: read once a second, and only while they show
    std::vector<ScoreLine>  m_scoreLines;   // the ones in the list
    TRef<ContainerList>     m_plistScoreLines;
    Changeable<float>       m_pfScoreInHangar;
    Changeable<float>       m_pfScoreGaps;  // between the parts of the panel
    Changeable<ZString>     m_pstrGameTime;
    TRef<FlyingPanel>       m_ppanelScores;
    Time                    m_timeScores;
    bool                    m_bScoresOpen = false;  // the G key
    bool                    m_bCloseScores = false; // its button was clicked, which waits like the others

    // The investments (F5) and the teams (F6) of the new hangar. What was clicked waits like the others.
    InvestPanelReader       m_investReader;
    InvestPanelInfo         m_investInfo;
    TRef<InvestPanel>       m_pinvest;
    InvestAction            m_investAction = InvestAction::Select;
    int                     m_idInvest = -1;        // the row that was clicked, or -1
    TeamsPanelReader        m_teamsReader;
    TeamsPanelInfo          m_teamsInfo;
    TRef<TeamsPanel>        m_pteams;
    int                     m_idTeamsRow = -1;      // the same
    bool                    m_bTeamsMenu = false;   // it was the right button
    Changeable<bool>        m_pbTeamsSmall;         // the short list
    Changeable<ZString>     m_pstrMoney;
    std::string             m_strSideAction;        // the button of one of them that was clicked, or empty
    TRef<FlyingPanel>       m_ppanelInvest, m_ppanelTeams;

    // The same as in the new hangar, without its notices
    ChatPanelReader         m_chatReader;
    ChatPanelInfo           m_chatInfo;
    TRef<ChatPanel>         m_pchat;
    TRef<FlyingPanel>       m_ppanelChat, m_ppanelTyping;
    bool                    m_bChatPaged = false;   // the player may be reading older lines
    Time                    m_timeChatPaged;

    // The map. What the mouse did waits for the next frame, as in the new hangar, except pointing at a sector.
    SectorMapReader         m_mapReader;
    SectorMapInfo           m_mapInfo;
    TRef<SectorMapPanel>    m_pmap;
    TRef<FlyingPanel>       m_ppanelMap;
    bool                    m_bMapShows = false;
    SectorMapAction         m_mapAction = SectorMapAction::Choose;
    int                     m_idMapSector = -1;     // the one that was clicked, or -1

    Changeable<float>       m_pfMapPlotMinimum;
    Changeable<bool>        m_pbMapOpen;            // the F7 key

    // With the new hangar, the command view has the same map as the live base, and in flight there is a small one with its look. The one
    // above is hidden then (HasNewFlightMap in livebaserules.h).
    struct NamedMap {
        SectorMapReader         reader;
        SectorMapInfo           info;
        TRef<SectorMapPanel>    pmap;
        TRef<FlyingPanel>       ppanel;
        Changeable<bool>        pbHas;              // the player gets it
        bool                    bShows = false;
        SectorMapAction         action = SectorMapAction::Choose;
        int                     idSector = -1;      // the one that was clicked, or -1

        NamedMap() :
            reader(true, true),
            pmap(new SectorMapPanel(SectorMapInfo(), [this](SectorMapAction actionNew, int idSectorNew, bool bCanDrag) {
                if (RunsAtOnce(actionNew))
                    reader.Do(actionNew, idSectorNew, bCanDrag);
                else {
                    action = actionNew;
                    idSector = idSectorNew;
                }
            })),
            pbHas(new SimpleModifiableValue<bool>(false))
        {
        }
        NamedMap(const NamedMap&) = delete;
        NamedMap& operator=(const NamedMap&) = delete;
    };
    NamedMap                m_commandMap;
    NamedMap                m_flightMap;
    Changeable<bool>        m_pbCommandMapOpen;

    // The large map, over these and over the hangar
    TRef<LargeMap>          m_plarge;
    TRef<FlyingPanel>       m_ppanelLarge;
    Changeable<bool>        m_pbLargeOpen;
    Changeable<bool>        m_pbLargeLow;           // the small map is at the bottom left, so this one starts there too

    Changeable<ZString>     m_pstrLocation;
    Changeable<bool>        m_pbInTurret;
    TRef<FlyingPanel>       m_ppanelLocation;
    TRef<ModifiableNumber>  m_pnumberTurretOfDrop;  // TurretOfDrop in dialog.mdl

    // What moves the old panels that the player has inside this style, also in dialog.mdl (MoveOldPanels)
    TRef<ModifiableNumber>  m_pnumberChatDrop, m_pnumberMessagesDrop, m_pnumberTipsRise, m_pnumberTypingRise, m_pnumberTargetDrop, m_pnumberWeaponsRise, m_pnumberOldRoomTop;
    Changeable<float>       m_pfChatDrop, m_pfMessagesDrop;     // the same numbers, for places.lua
    Changeable<float>       m_pfOldTargetBottom;    // where the old target display at the top right ends, 0 if there is none
    TRef<FlyingPanel>       m_ppanelTips, m_ppanelTurretOf, m_ppanelNoRadar;

    // Without the name of a switch (szShowOld) it has no old panel
    TRef<FlyingPanel> AddPanel(const std::string& strName, const char* szScript, const char* szShowOld, FlyingPanel::Values values,
        FlyingPanel::Options options = FlyingPanel::Options())
    {
        // for places.lua, which every script has
        values["Modern places"] = Expose<bool>(m_pbModernPlaces);
        values["In command"] = Expose<bool>(m_pbInCommand);
        values["In base"] = Expose<bool>(m_pbInBase);
        values["Is looking"] = Expose<bool>(m_pbLooking);
        values["Has no radar"] = Expose<bool>(m_pbNoRadar);
        values["View buttons"] = Expose<bool>(m_pbViewButtons);
        values["Names strip"] = Expose<bool>(m_pbNamesStrip);
        values["Command map open"] = Expose<bool>(m_pbCommandMapOpen);
        m_plook->AddPlacesTo(values);
        if (c_bFlightEye) {
            values["Keep look words"] = Expose<float>(m_pfKeepLookWords);
            values["Eye replaces Seen"] = Expose<float>(m_pfEyeReplacesSeen);
        }
        values.emplace("Round bars size", Expose<float>(GetHudMiddleSizeValue(HudMiddle::RoundBars)));     // the window's keep theirs
        if (c_bFlightRings && strName != "gauges" && strName != "window gauges")
            values["Ring clearance"] = Expose<float>(m_pfRingDiameter);
        values["Parts pointer"] = Expose<bool>(m_pbPointer);
        values["Empty parts show"] = Expose<bool>(m_pbEmptyShows);
        AddHudGroundsTo(values);
        if (c_bPodLayout && strName == "state")
            AddPodValues(values, options);

        TRef<ModifiableBoolean> pboolShowOld;
        if (szShowOld)
            CastTo(pboolShowOld, (Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember(szShowOld));
        else
            pboolShowOld = new ModifiableBoolean(true);

        if (options.ppart)
            options.pbox = options.ppart->AddTo(values);

        TRef<FlyingPanel> ppanel = new FlyingPanel(strName, szScript, pboolShowOld, options, values);
        m_panels.push_back(ppanel);
        // In a group, the one that was added first lies over the others
        TRef<Image> pimage = ppanel;
        if (!options.bMouse)
            pimage = CreateUndetectableImage(ppanel);
        GroupImage* pgroup = options.bMouse ? m_pgroupMouse : m_pgroup;
        if (options.layer == FlyingPanel::Layer::Window && options.ppart) {
            if (!m_pwindows) {
                m_pwindows = new GroupImage();
                m_layers[(int)options.layer]->AddImage(m_pwindows);
            }
            TRef<GroupImage> pair = new GroupImage();
            pair->AddImage(CreateMovedImage(ppanel, pimage, options.ppart));
            m_windowPairs[options.ppart] = pair;
            m_pwindows->AddImageToTop(pair);
        }
        else if (options.layer == FlyingPanel::Layer::Window && options.ppartOfBar)
            m_windowPairs.at(options.ppartOfBar)->AddImageToTop(pimage);
        else if (options.ppartOfBar) {
            if (options.pboolBarInFront) {
                m_layers[(int)FlyingPanel::Layer::Message]->AddImageToTop(new OneOfTwoPlaces(ppanel, options.pboolBarInFront, true));
                pimage = new OneOfTwoPlaces(ppanel, options.pboolBarInFront, false);
            }
            AddMovedImage(options.ppartOfBar, pimage);
        }
        else if (options.layer != FlyingPanel::Layer::Panel)
            m_layers[(int)options.layer]->AddImage(pimage);
        else if (options.ppart) {
            TRef<WrapImage> pplace = new WrapImage(ppanel), pplaceMoved = new WrapImage(Image::GetEmpty());
            pgroup->AddImage(pplace);
            AddMovedImage(options.ppart, pplaceMoved);
            m_movable.push_back({ options.ppart, ppanel, CreateMovedImage(ppanel, pimage, options.ppart), pplace, pplaceMoved });
        }
        else
            pgroup->AddImage(ppanel);
        return ppanel;
    }

    void AddMovedImage(HudPart* ppart, Image* pimage)
    {
        m_moved.push_back({ ppart, pimage });
        m_layers[(int)FlyingPanel::Layer::Moved]->AddImageToTop(pimage);
    }

    // A part at the place where the player moved it. The mouse works on it if it does among the others, and else goes through to space.
    TRef<Image> CreateMovedImage(FlyingPanel* ppanel, Image* pimage, HudPart* ppart)
    {
        const TRef<FlyingPanel> prefPanel = ppanel;
        const TRef<HudPart> prefPart = ppart;
        const auto pspace = std::make_shared<TRef<Image>>();
        return new GroupImage(pimage, new HudPartMouse(
            [prefPanel, prefPart](const Point& point) { return prefPanel->GetBox(prefPart) && prefPart->HidesFromMouse(point, prefPanel->GetDrawn()); },
            [pspace]() -> Image* {
                ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
                if (!*pspace && pconsole)
                    *pspace = pconsole->CreateSpacePick();
                return *pspace;
            }
        ));
    }

    // What the player moved lies over everything that stayed, also over the bars there, and what was moved last lies on top. Each part has its
    // bar right over it. The mouse may be pulling one of them while the order changes, so the bars never leave their group. Space shows through
    // the background of a moved part, but another panel or a bar doesn't, and neither does a part of an older look.
    void ArrangeMoved()
    {
        std::vector<int> orders;
        for (const MovedImage& image : m_moved)
            orders.push_back(image.ppart->GetOrder());
        for (const auto& pair : m_windowPairs)
            orders.push_back(pair.first->GetOrder());
        if (orders != m_movedOrders) {
            m_movedOrders = orders;
            for (const MovablePanel& panel : m_movable) {
                const bool bMoved = panel.ppart->GetOrder() > 0;
                panel.pplace->SetImage(bMoved ? Image::GetEmpty() : (Image*)panel.ppanel);
                panel.pplaceMoved->SetImage(bMoved ? (Image*)panel.pimageMoved : Image::GetEmpty());
            }
            std::vector<MovedImage> sorted = m_moved;
            std::stable_sort(sorted.begin(), sorted.end(), [](const MovedImage& a, const MovedImage& b) { return a.ppart->GetOrder() < b.ppart->GetOrder(); });
            for (const MovedImage& image : sorted)
                m_layers[(int)FlyingPanel::Layer::Moved]->MoveImageToTop(image.pimage);
            m_windowOrder.clear();
            for (const auto& ppart : m_parts)
                if (m_windowPairs.count(ppart))
                    m_windowOrder.push_back(ppart);
            std::stable_sort(m_windowOrder.begin(), m_windowOrder.end(), [](HudPart* a, HudPart* b) { return a->GetOrder() < b->GetOrder(); });
            for (HudPart* ppart : m_windowOrder)
                m_pwindows->MoveImageToTop(m_windowPairs.at(ppart));
        }
        OldPartAreas oldParts;
        if (!m_windowPairs.empty() || std::any_of(orders.begin(), orders.end(), [](int order) { return order > 0; }))
            oldParts = ReadOldPartAreas();
        OldPartOrder order;
        for (const auto& ppart : m_parts) {
            const bool bAbove = ppart->GetOrder() > 0 || m_windowPairs.count(ppart);
            const bool bCoversOld = bAbove && order.Add(oldParts, [&ppart](const std::vector<NameArea>& areas) { return ppart->Covers(areas); });
            ppart->SetSolid(bCoversOld || (bAbove
                && std::any_of(m_panels.begin(), m_panels.end(), [&](const TRef<FlyingPanel>& ppanel) { return ppanel->IsUnder(ppart, m_windowOrder); })));
        }
        for (const auto& ppanel : m_panels) {
            if (ppanel->IsBar())
                order.AddBar(oldParts, ppanel->GetDrawn());
        }
        SetIfChanged<bool>(m_pbOverOld, order.AreMovedOver());
    }

    HudPart* AddPart(const char* szName, const char* szTitle, HudPart::Corner corner)
    {
        m_parts.push_back(new HudPart(szName, szTitle, HudScreen::Flight, corner));
        return m_parts.back();
    }

    void AddBoxNumbers(FlyingPanel::Values& values, const std::string& key, FirstBox& box)
    {
        auto add = [&](const char* suffix, Changeable<float>& value) {
            value = new SimpleModifiableValue<float>(0.0f);
            values[key + suffix] = Expose<float>(value);
        };
        add(" x", box.x);
        add(" y", box.y);
        add(" width", box.width);
        add(" height", box.height);
    }

    void AddFlightBox(FlyingPanel::Values& values, const std::string& key, FlightBox (*get)(int, int, bool))
    {
        FirstBox box;
        box.get = get;
        AddBoxNumbers(values, key, box);
        m_flightBoxes.push_back(box);
    }

    void ReadFlightBoxes()
    {
        const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
        if (c_bFlightMapBox)
            SetIfChanged<float>(m_pfMapPlotMinimum, (float)GetMapPlotMinimum(size.X(), size.Y()));
        if (c_bFlightTeam)
            SetIfChanged<float>(m_pfScoreInHangar, m_view == viewOther ? 1.0f : 0.0f);
        for (const auto& box : m_flightBoxes) {
            const FlightBox first = box.get(size.X(), size.Y(), m_view == viewFlight);
            SetIfChanged<float>(box.x, (float)first.x);
            SetIfChanged<float>(box.y, (float)first.y);
            SetIfChanged<float>(box.width, (float)first.width);
            SetIfChanged<float>(box.height, (float)first.height);
            if (box.get == GetRingBox) {
                const int width = int(first.width * m_ppartRings->GetWidthFactor() + 0.5f);
                const int height = int(first.height * m_ppartRings->GetHeightFactor() + 0.5f);
                const int below = FitFlightBox({0, 0, 0, 64}, size.X(), size.Y()).height;
                SetIfChanged<float>(m_pfRingDiameter, (float)GetRingDiameter(width, height, below));
            }
        }
    }

    std::shared_ptr<Exposer> CreateButton(const std::function<void(ConsoleData*)>& fnPressed)
    {
        return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, fnPressed]() {
            m_fnPressed = fnPressed;
            return true;
        }));
    }

    // Does what was clicked, or forgets it if the buttons went away since
    void FinishBar()
    {
        const std::function<void(ConsoleData*)> fnPressed = m_fnPressed;
        m_fnPressed = nullptr;
        if (fnPressed || !m_ppanelBar->ShowsNew())
            SetIfChanged<bool>(m_pbWingsOpen, false);
        if (fnPressed && (m_ppanelBar->ShowsNew() || m_ppanelBack->ShowsNew()))
            fnPressed(GetWindow()->GetConsoleImage()->GetConsoleData());
    }

    void ReadBar(const FlyingValues& values)
    {
        SetIfChanged<float>(m_pfRecipient, (float)values.recipient);
        SetIfChanged<ZString>(m_pstrRecipient, values.strRecipient);
        SetIfChanged<float>(m_pfVerb, (float)values.verb);
        SetText(m_pstrRockHint, GetRockHint(values.verb == c_cidBuild - c_cidAttack, values.verb == c_cidMine - c_cidAttack, values.bBuildsAnywhere)
            + GetTargetHint(values.verb == c_cidAttack - c_cidAttack, values.verb == c_cidCapture - c_cidAttack, values.verb == c_cidPickup - c_cidAttack));
        for (int i = 0; i < c_cVerbs; ++i)
            SetIfChanged<bool>(m_vpbVerbOn[i], values.rgbVerbOn[i]);
    }

    static void SetText(SimpleModifiableValue<ZString>* pstr, const std::string& str)
    {
        SetIfChanged<ZString>(pstr, ZString(str.c_str()));
    }

    static void ReplaceItem(ContainerList* plist, const std::map<std::string, std::shared_ptr<Exposer>>& map)
    {
        plist->RemoveAll();
        plist->InsertAtEnd(new UiObjectContainer(map));
    }

    void SetTargetColor(const Color& color)
    {
        if (m_plistTargetSide->GetList().size() == 1 && m_pfTargetRed->GetValue() == color.R()
            && m_pfTargetGreen->GetValue() == color.G() && m_pfTargetBlue->GetValue() == color.B())
            return;
        SetIfChanged<float>(m_pfTargetRed, color.R());
        SetIfChanged<float>(m_pfTargetGreen, color.G());
        SetIfChanged<float>(m_pfTargetBlue, color.B());
        ReplaceItem(m_plistTargetSide, {
            { "Red", TypeExposer<float>::Create(color.R()) },
            { "Green", TypeExposer<float>::Create(color.G()) },
            { "Blue", TypeExposer<float>::Create(color.B()) },
        });
    }

    // The new picture for it: of the symbol that the radar shows, or the old one if there is none
    static Surface* GetTargetPicture(ImodelIGC* pmodel, Surface* psurfaceOld)
    {
        RadarSymbolInfo symbol = { RadarSymbol::None };
        switch (pmodel ? pmodel->GetObjectType() : OT_invalid) {
            case OT_asteroid: {
                const AsteroidAbilityBitMask aabm = ((IasteroidIGC*)pmodel)->GetCapabilities();
                symbol.symbol = (aabm & (c_aabmMineHe3 | c_aabmMineLotsHe3)) ? RadarSymbol::Helium
                    : (aabm & ~c_aabmBuildable) ? RadarSymbol::SpecialRock : RadarSymbol::Rock;
                break;
            }
            case OT_warp:       symbol.symbol = RadarSymbol::Aleph;     break;
            case OT_probe:      symbol.symbol = RadarSymbol::Probe;     break;
            case OT_mine:       symbol.symbol = RadarSymbol::Mine;      break;
            case OT_missile:    symbol.symbol = RadarSymbol::Missile;   break;
            case OT_buoy:       symbol.symbol = RadarSymbol::Point;     break;
            case OT_treasure: {
                const TreasureCode code = ((ItreasureIGC*)pmodel)->GetTreasureCode();
                symbol.symbol = code == c_tcCash ? RadarSymbol::Cash : code == c_tcFlag ? RadarSymbol::Flag : RadarSymbol::Crate;
                break;
            }
            default:
                return psurfaceOld ? GetSymbolPictureFor(psurfaceOld) : nullptr;    // a ship or a base
        }
        Surface* psurface = GetThingPicture(psurfaceOld, symbol);
        return psurface ? psurface : psurfaceOld;
    }

    // The picture that the radar shows for it, which is loaded already
    void ReadTargetIcon(ImodelIGC* pmodel)
    {
        const bool bShip = pmodel && pmodel->GetObjectType() == OT_ship;
        const bool bInSight = pmodel && pmodel->GetCluster() && trekClient.GetShip()->CanSee(pmodel);
        const IhullTypeIGC* phull = bShip ? GetKnownHull((IshipIGC*)pmodel, bInSight) : nullptr;

        IObject* picon = nullptr;
        if (bShip && !bInSight)
            picon = phull ? phull->GetIcon() : nullptr;
        else if (pmodel)
            picon = pmodel->GetIcon();

        Surface* psurface = GetTargetPicture(pmodel, (Surface*)picon);
        if (!IsForScript(psurface))
            psurface = nullptr;

        if (m_psurfaceTargetIcon != psurface) {
            m_psurfaceTargetIcon = psurface;
            if (psurface) {
                ReplaceItem(m_plistTargetIcon, {
                    { "Picture", TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(psurface, "target icon")) },
                });
            }
            else {
                m_plistTargetIcon->RemoveAll();
            }
        }
        SetText(m_pstrTargetKind, psurface ? std::string() : GetTargetKindText(GetTargetKind(pmodel, phull)));
    }

    #include "flyingtarget.inl"

    static void SetTexts(Changeable<ZString>* ppstr, int count, const std::vector<ZString>& texts)
    {
        for (int i = 0; i < count; ++i)
            SetIfChanged<ZString>(ppstr[i], i < (int)texts.size() ? RemoveColorCodes(texts[i]) : ZString());
    }

    // The console clears big news and votes when they run out, and tips stay until newer ones push them out, as in the old panels
    void ReadMessages(const FlyingValues& values)
    {
        static const std::vector<ZString> s_exampleTips = { "An example of a message" }, s_exampleNews = { "An example of big news" };
        const bool bExamples = IsTransparencyOpen() || IsHudSettingsOpen();
        static const std::vector<ZString> empty;
        const bool newsOff = m_ppanelNews->OffIn(m_view);
        SetTexts(m_vpstrTips, c_cTips, m_ppanelTips->OffIn(m_view) ? empty : bExamples && values.tips.tips.empty() ? s_exampleTips : values.tips.tips);
        SetTexts(m_vpstrNews, c_cNews, newsOff ? empty : bExamples && values.tips.warnings.empty() ? s_exampleNews : values.tips.warnings);

        if (values.bHasVote) {
            const auto vote = SplitVoteText((PCC)RemoveColorCodes(values.strVote));
            SetText(m_pstrVoteQuestion, vote.first);
            SetText(m_pstrVoteKeys, vote.second);
        }
        SetIfChanged<bool>(m_pbHasVote, !newsOff && values.bHasVote);
    }

    // If the old text shows, the script gets no lines, so that the messages below only keep clear of the old one
    void ReadWaitingRoom()
    {
        std::vector<WaitingRoomLine> lines = GetWaitingRoomLines();
        const bool bOld = m_ppanelRoom->GetModernLook(m_view) == PanelLook::Old;
        SetIfChanged<float>(m_pfOldRoomBottom, bOld && !lines.empty() ? m_pnumberOldRoomTop->GetValue() + GetOldWaitingRoomHeight(lines) : 0.0f);
        if (bOld || m_ppanelRoom->OffIn(m_view))
            lines.clear();

        std::string strTitle, strCountdown;
        int cLines = 0;
        for (const WaitingRoomLine& line : lines) {
            if (line.kind == WaitingRoomLineKind::Title)
                strTitle = line.strText;
            else if (line.kind == WaitingRoomLineKind::Countdown)
                strCountdown = line.strText;
            else if (cLines < c_cRoomLines) {
                SetIfChanged<float>(m_vpfRoomKinds[cLines],
                    line.kind == WaitingRoomLineKind::Hint ? 0.0f : line.kind == WaitingRoomLineKind::Notice ? 1.0f : 2.0f);
                SetText(m_vpstrRoomLines[cLines], line.strText);
                ++cLines;
            }
        }
        SetText(m_pstrRoomTitle, strTitle);
        SetText(m_pstrRoomCountdown, strCountdown);
        for (; cLines < c_cRoomLines; ++cLines)
            SetText(m_vpstrRoomLines[cLines], std::string());
    }

    // The same sources as the old panels. Orders that are gone are empty, and lives and kills only count in some games.
    void ReadOrders(const FlyingValues& values)
    {
        SetIfChanged<bool>(m_pbShowLastOrders, values.bShowLastOrders);
        SetIfChanged<ZString>(m_pstrQueuedOrder, values.strQueuedOrder);
        SetIfChanged<ZString>(m_pstrAcceptedOrder, values.strAcceptedOrder);
        SetIfChanged<bool>(m_pbHasLives, values.bLives);
        SetIfChanged<bool>(m_pbHasKills, values.bKills);
        SetText(m_pstrLives, GetLivesText(RoundFlyingNumber(values.fLives)));
        SetText(m_pstrKills, GetKillsText(RoundFlyingNumber(values.fKills)));

        // The Classic screen has a picture for this, but nothing ever turned it on.
        const MissionParams* pmp = trekClient.m_pCoreIGC->GetMissionParams();
        const bool bClock = pmp && pmp->IsCountdownGame() && trekClient.IsInGame();
        SetIfChanged<bool>(m_pbHasClock, bClock);
        if (bClock)
            SetText(m_pstrClock, GetGameTimeText(true, int(pmp->GetCountDownTime() - (Time::Now() - pmp->timeStart))));
    }

    // The same sources as the old center display (DefaultCenterHudOn in dialog.mdl)
    void ReadCenter(const FlyingValues& values)
    {
        ModelData* pdata = values.pdataMe;
        if (!pdata->IsNotNull())
            return;
        SetIfChanged<float>(m_pfThrust, GetGaugeFraction(m_pnumberThrottle->GetValue()));
        SetIfChanged<float>(m_pfFuel, GetGaugeFraction(pdata->GetFuel()));
        SetIfChanged<float>(m_pfAmmo, GetGaugeFraction(pdata->GetAmmo()));
        SetIfChanged<float>(m_pfEnergy, GetGaugeFraction(pdata->GetPercentEnergy()));
        SetIfChanged<float>(m_pfArmor, GetGaugeFraction(pdata->GetPercentHitPoints()));
        SetIfChanged<float>(m_pfShield, GetGaugeFraction(pdata->GetPercentShields()));
        SetIfChanged<bool>(m_pbFlash, m_pnumberFlash->GetValue() == 1.0f);

        SetText(m_pstrSpeed, GetMySpeedText(pdata->GetSpeed()));
        SetText(m_pstrSignature, GetSignatureText(values.fSignature));
        SetText(m_pstrBonus, std::to_string(RoundFlyingNumber(values.fExperience)));
        SetIfChanged<bool>(m_pbAutopilot, values.bAutopilot);
        SetIfChanged<bool>(m_pbArtifact, values.bArtifact);
        SetIfChanged<bool>(m_pbCloaked, pdata->IsCloaked() == 1.0f);
        SetIfChanged<bool>(m_pbVectorLock, pdata->GetVectorLock() == 1.0f);
        SetIfChanged<bool>(m_pbFlag, values.bFlag);
        SetIfChanged<bool>(m_pbSeen, values.bSeen);
    }

    static bool HasHull(ModelData* pdata)
    {
        ImodelIGC* pmodel = pdata->GetModel();
        return pmodel && pmodel->GetObjectType() == OT_ship && ((IshipIGC*)pmodel)->GetBaseHullType();
    }

    // The same sources as the old texts (cortCommandModeInfo and cortCommandModeInfoBase in dialog.mdl). In a base the ship can be without a
    // hull, so there only what the old one shows is read.
    void ReadShip(const FlyingValues& values)
    {
        ModelData* pdata = values.pdataMe;
        SetText(m_pstrShipLine, GetOwnShipText(values.boardState, HasHull(pdata) ? (PCC)pdata->GetModelTypeDesc() : ""));
        SetText(m_pstrShipBonus, GetPercentText(values.fExperience));
        SetText(m_pstrShipSignature, GetPercentText(values.fSignature));

        if (m_view == viewCommandInBase) {
            ModelData* pstation = values.pdataMyStation;
            const bool bHasStation = pstation->IsNotNull();
            if (bHasStation) {
                const Color color = pstation->GetSideColor();
                SetIfChanged<ZString>(m_pstrStation, pstation->GetName() + " in " + pstation->GetSectorName());
                SetIfChanged<float>(m_pfStationArmor, GetBarFraction(pstation->GetPercentHitPoints()));
                SetIfChanged<float>(m_pfStationShield, GetBarFraction(pstation->GetPercentShields()));
                SetIfChanged<float>(m_pfStationRed, color.R());
                SetIfChanged<float>(m_pfStationGreen, color.G());
                SetIfChanged<float>(m_pfStationBlue, color.B());
            }
            SetIfChanged<bool>(m_pbHasStation, bHasStation);
        }
        SetIfChanged<ZString>(m_pstrVersion, values.strVersion);
    }

    // Makes the images of every row again, so it is only for when a row came, went or changed places
    void FillRows(RowList& list)
    {
        list.items.clear();
        list.plist->RemoveAll();
        for (const WeaponRow& row : list.rows) {
            WeaponItem item;
            item.pstrText = new SimpleModifiableValue<ZString>("");
            item.pfBar = new SimpleModifiableValue<float>(0.0f);
            item.pfFraction = new SimpleModifiableValue<float>(0.0f);
            item.pbPicked = new SimpleModifiableValue<bool>(false);
            item.pbOutOfAmmo = new SimpleModifiableValue<bool>(false);
            item.pbLonger = new SimpleModifiableValue<bool>(false);
            list.items.push_back(item);

            list.plist->InsertAtEnd(new UiObjectContainer({
                { "Key", StringExposer::CreateStatic(ZString(row.strKey.c_str())) },
                { "Icon", TypeExposer<float>::Create((float)row.icon) },
                { "Name", StringExposer::CreateStatic(ZString(row.strName.c_str())) },
                { "Dim", TypeExposer<bool>::Create(row.bDim) },
                { "Text", Expose<ZString>(item.pstrText) },
                { "Bar", Expose<float>(item.pfBar) },
                { "Fraction", Expose<float>(item.pfFraction) },
                { "Picked", Expose<bool>(item.pbPicked) },
                { "Out of ammo", Expose<bool>(item.pbOutOfAmmo) },
                { "Longer", Expose<bool>(item.pbLonger) },
            }));
        }
    }

    void ShowRows(RowList& list, std::vector<WeaponRow>&& rows)
    {
        const bool bSameRows = HasSameRows(rows, list.rows);
        list.rows = std::move(rows);
        if (!bSameRows)
            FillRows(list);

        for (size_t i = 0; i < list.rows.size(); ++i) {
            const WeaponRow& row = list.rows[i];
            const WeaponItem& item = list.items[i];
            SetText(item.pstrText, row.strText);
            SetIfChanged<float>(item.pfBar, row.bar == WeaponRowBar::Arming ? 1.0f : row.bar == WeaponRowBar::Mounting ? 2.0f : 0.0f);
            SetIfChanged<float>(item.pfFraction, row.fBar);
            SetIfChanged<bool>(item.pbPicked, row.bPicked);
            SetIfChanged<bool>(item.pbOutOfAmmo, row.bOutOfAmmo);
            SetIfChanged<bool>(item.pbLonger, row.bLonger);
        }
    }

    // The ship that the player flies or sits in, read again every frame, so a new ship or sector needs nothing special
    void ReadWeapons(OverlayMask om, const FlyingValues& values)
    {
        // The F4 key switches this flag, and the old panel shows with it too (dialog.mdl). While it is off the script draws nothing, and
        // the old panel stays hidden: it would be seen sliding away.
        // In a pod only the heading would be left, and the target and the messages have that corner.
        const bool bOpen = (om & ofInventory) != 0 && values.pdataMe->IsNotNull() && !m_pbPodCockpit->GetValue();
        if (bOpen && m_ppanelWeapons->GetModernLook(m_view) == PanelLook::New) {
            SetIfChanged<ZString>(m_pstrShipType, values.pdataMe->GetModelTypeDesc());

            ShipRows rows = ReadWeaponRows();
            const IhullTypeIGC* phull = trekClient.GetShip()->GetSourceShip()->GetBaseHullType();
            if (phull && phull->HasCapability(c_habmLifepod))
                rows = ShipRows();      // only the heading

            // Each list leaves room for the rows of the other one.
            if (m_ppartWeapons->IsOff())
                rows.weapons.clear();
            if (m_ppartCargo->IsOff())
                rows.cargo.clear();

            // without its own panel the cargo is under the weapons, where it always was
            if (m_ppanelCargo->HasFailed()) {
                std::move(rows.cargo.begin(), rows.cargo.end(), std::back_inserter(rows.weapons));
                rows.cargo.clear();
            }
            if (c_bFlightLists) {
                SetIfChanged<float>(m_pfWeaponsMinimum, (float)GetListHeight((int)rows.weapons.size(), 38, 24, 0));
                SetIfChanged<float>(m_pfCargoMinimum, (float)GetListHeight((int)rows.cargo.size(), 36, 24, 0));
            }
            ShowRows(m_weapons, std::move(rows.weapons));
            ShowRows(m_cargo, std::move(rows.cargo));
        }
        SetIfChanged<bool>(m_pbWeaponsOpen, bOpen);
    }

    #include "flyingstate.inl"
    #include "podpanel.inl"

    void FillScores()
    {
        m_plistScoreLines->RemoveAll();
        for (const ScoreLine& line : m_scoreLines) {
            m_plistScoreLines->InsertAtEnd(new UiObjectContainer({
                { "Kind", TypeExposer<float>::Create((float)(int)line.kind) },
                { "Section", TypeExposer<float>::Create((float)line.section) },
                { "Text", StringExposer::CreateStatic(ZString(line.strText.c_str())) },
                { "Rank", StringExposer::CreateStatic(ZString(line.strRank.c_str())) },
                { "Figure count", TypeExposer<float>::Create((float)line.cFigures) },
                { "Figure 1", StringExposer::CreateStatic(ZString(line.strFigures[0].c_str())) },
                { "Figure 2", StringExposer::CreateStatic(ZString(line.strFigures[1].c_str())) },
                { "Figure 3", StringExposer::CreateStatic(ZString(line.strFigures[2].c_str())) },
                { "Red", TypeExposer<float>::Create(line.red) },
                { "Green", TypeExposer<float>::Create(line.green) },
                { "Blue", TypeExposer<float>::Create(line.blue) },
            }));
        }
        SetIfChanged<float>(m_pfScoreGaps, m_scoreLines.empty() ? 0.0f : (float)m_scoreLines.back().section);
    }

    void ReadScores(Time now, OverlayMask om)
    {
        const bool bOpen = (om & ofGameState) != 0;
        if (bOpen && m_ppanelScores->GetModernLook(m_view) == PanelLook::New) {
            if (!m_bScoresOpen || now - m_timeScores >= c_secondsPerScores) {
                m_timeScores = now;
                std::vector<ScoreLine> lines = ReadScoreLines();
                if (!HasSameLines(lines, m_scoreLines)) {
                    m_scoreLines = std::move(lines);
                    FillScores();
                }
            }

            // The same sums as for the old panel (the end of DoFrame in WinTrek.cpp)
            const MissionParams* pmp = trekClient.m_pCoreIGC->GetMissionParams();
            const float seconds = now - pmp->timeStart;
            const bool bCountdown = pmp->IsCountdownGame();
            SetText(m_pstrGameTime, GetGameTimeText(bCountdown, int(bCountdown ? pmp->GetCountDownTime() - seconds : seconds)));
        }
        m_bScoresOpen = bOpen;
        m_ppanelScores->SetOpen(bOpen);
    }

    void FinishScores()
    {
        const bool bClose = m_bCloseScores && m_ppanelScores->ShowsNew();
        m_bCloseScores = false;
        if (bClose)
            GetWindow()->TurnOffOverlayFlags(ofGameState);
    }

    #include "flyingside.inl"

    // Does what was clicked, or forgets it if the panel went away since
    void FinishSidePanels()
    {
        const bool bInvest = m_ppanelInvest->ShowsNew() && m_investInfo.bOpen;
        const bool bTeams = m_ppanelTeams->ShowsNew() && m_teamsInfo.bOpen;
        std::string strAction;
        strAction.swap(m_strSideAction);
        const int idInvest = m_idInvest;
        const int idTeamsRow = m_idTeamsRow;
        m_idInvest = -1;
        m_idTeamsRow = -1;

        if (bInvest && strAction.compare(0, 7, "invest.") == 0) {
            if (strAction == "invest.close")
                GetWindow()->TurnOffOverlayFlags(ofInvestment);
            else
                m_investReader.DoAction(strAction);
        }
        else if (bInvest && idInvest != -1)
            m_investReader.Do(m_investAction, idInvest, true);
        else if (bTeams && !strAction.empty())
            m_teamsReader.DoAction(strAction);
        else if (bTeams && idTeamsRow != -1)
            m_teamsReader.Select(idTeamsRow, m_bTeamsMenu);
    }

    // The buttons of a script that the hangar has too
    void AddActions(FlyingPanel::Options& options, const std::vector<std::string>& names)
    {
        for (const std::string& strName : names) {
            options.actions[strName] = [this, strName]() {
                m_strSideAction = strName;
                return true;
            };
        }
    }

    #include "flyingchat.inl"

    // The one with names that this view has, or null for the one without. That one also stays if their scripts failed.
    NamedMap* GetNamedMap()
    {
        for (NamedMap* pnamed : { &m_commandMap, &m_flightMap }) {
            if (pnamed->ppanel->GetModernLook(m_view) == PanelLook::New)
                return pnamed;
        }
        return nullptr;
    }

    #include "flyingmap.inl"

    // The same as FinishMap
    void FinishNamedMap(NamedMap& named)
    {
        const bool bShows = named.ppanel->ShowsNew() && named.info.bOpen && GetNamedMap() == &named;
        const int idSector = named.idSector;
        named.idSector = -1;
        if (bShows && idSector != -1)
            named.reader.Do(named.action, idSector, false);
        else if (!bShows && named.bShows) {
            named.reader.Close(named.info);
            named.pmap->SetInfo(named.info, 0);
        }
        named.bShows = bShows;
    }

    // Does what was clicked, or forgets it if the map went away since
    void FinishMap()
    {
        const bool bShows = m_ppanelMap->ShowsNew() && m_mapInfo.bOpen && !GetNamedMap();
        const int idSector = m_idMapSector;
        m_idMapSector = -1;
        if (bShows && idSector != -1)
            m_mapReader.Do(m_mapAction, idSector, false);
        else if (!bShows && m_bMapShows) {
            m_mapReader.Close(m_mapInfo);
            m_pmap->SetInfo(m_mapInfo, 0);
        }
        m_bMapShows = bShows;
    }

    void ReadLocation(const FlyingValues& values)
    {
        SetIfChanged<ZString>(m_pstrLocation, values.strSector);
        SetIfChanged<bool>(m_pbInTurret, trekClient.GetShip()->GetParentShip() != NULL);
    }

    #include "flyinglook.inl"

    // The player's choice in the menu. If one of the scripts that it moves failed, its old panel is at the classic place, so all stay there.
    // The command view has only one place for each panel.
    void ReadPlaces()
    {
        bool bModernPlaces = GetWindow()->IsModernChatAndMap() && !(m_view & viewCommand);
        for (const auto& ppanel : { m_ppanelChat, m_ppanelTyping, m_ppanelMap, m_ppanelLocation })
            bModernPlaces = bModernPlaces && ppanel->GetModernLook(viewFlight) == PanelLook::New;
        SetIfChanged<bool>(m_pbModernPlaces, bModernPlaces);
        SetIfChanged<bool>(m_pbInCommand, (m_view & viewCommand) != 0);
        SetIfChanged<bool>(m_pbInBase, m_view == viewCommandInBase);
        const bool bLooking = m_view == viewCommandInFlight && GetWindow()->IsLookOnScreen();
        SetIfChanged<ZString>(m_pstrLooking, bLooking ? ZString(trekClient.GetLookCluster()->GetName()) : ZString());
        SetIfChanged<bool>(m_pbLooking, bLooking);
        const ZString strNoRadar = (m_view & viewCommand) ? GetSceneNoRadarLine() : ZString();
        SetIfChanged<ZString>(m_pstrNoRadar, strNoRadar);
        SetIfChanged<bool>(m_pbNoRadar, !strNoRadar.IsEmpty());
        SetIfChanged<bool>(m_pbProbeAsked, WasProbeAsked());
        const bool bViewButtons = (m_view & viewCommand) && m_view != viewLost && GetWindow()->ShowsOtherSectors();
        SetIfChanged<bool>(m_pbViewButtons, bViewButtons);
        const int level = GetWindow()->GetRadarMode();
        SetIfChanged<float>(m_pfNamesLevel, (float)level);
        if (m_controlsOpened != g_controlsOpened && GetWindow()->GetPopupContainer()->IsEmpty()) {
            m_controlsOpened = g_controlsOpened;
            SetText(m_pstrNamesKey, GetPlayerKeyName(TK_CycleRadar));
        }
        SetIfChanged<bool>(m_pbNamesStrip, ShowsNameStrip(level, (m_view & viewCommand) != 0));
        SetIfChanged<bool>(m_pbCanFollow, bViewButtons && GetWindow()->CanFollow());
        SetIfChanged<bool>(m_pbFollows, GetWindow()->IsFollowing());
        SetIfChanged<bool>(m_pbFreeCamera, GetWindow()->IsFreeCamera());
    }

    // Puts the pilot's name for a gunner under what is at the top right, if that is above it. It is an old panel, in every style.
    void MoveTurretOf(bool bModern)
    {
        float drop = 0.0f;
        if (bModern && (m_view & viewCommand))
            drop = std::max(0.0f, std::max(m_pbCommandMapOpen->GetValue() ? m_commandMap.ppanel->GetBottom() : 0.0f,
                std::max(m_ppanelLocation->GetBottom(), m_ppanelTarget->GetBottom())) + c_turretGap - c_turretTop);
        else if (bModern && (m_view & (viewFlight | viewLaunch | viewOutside)) && m_pbModernPlaces->GetValue()) {
            FlyingPanel* ppanelMap = GetNamedMap() ? m_flightMap.ppanel : m_ppanelMap;
            const float bottom = std::max(m_pbMapOpen->GetValue() ? ppanelMap->GetBottom() : 0.0f, m_ppanelLocation->GetBottom());
            drop = std::max(0.0f, bottom + c_turretGap - c_turretTop);
        }
        if (m_pnumberTurretOfDrop->GetValue() != drop)
            m_pnumberTurretOfDrop->SetValue(drop);
    }

    static void SetMove(ModifiableNumber* pnumber, float pixels)
    {
        if (pnumber->GetValue() != pixels)
            pnumber->SetValue(pixels);
    }

    static int CountTexts(const Changeable<ZString>* ppstr, int count)
    {
        return (int)std::count_if(ppstr, ppstr + count, [](const Changeable<ZString>& pstr) { return !pstr->GetValue().IsEmpty(); });
    }

    // Where the parts of an older look are that the player has inside this style (oldparts.h). They are in dialog.mdl, so no panel of ours draws them.
    OldPartAreas ReadOldPartAreas() const
    {
        if (!GetWindow()->IsModernHUD() || m_view == viewOther)
            return {};
        OldParts parts;
        parts.bChat = m_ppanelChat->ShowsOlder(m_view);
        parts.chatLines = m_pfChatLines->GetValue();
        parts.chatLineHeight = m_pfChatLineHeight->GetValue();
        parts.chatDrop = m_pnumberChatDrop->GetValue();
        parts.bTyping = m_ppanelTyping->ShowsOlder(m_view) && m_pbNewTypingShows->GetValue();
        parts.typingRise = m_pnumberTypingRise->GetValue();
        if (m_ppanelNews->ShowsOlder(m_view)) {
            parts.cNews = CountTexts(m_vpstrNews, c_cNews);
            parts.bVote = m_pbHasVote->GetValue();
            parts.messagesDrop = m_pnumberMessagesDrop->GetValue();
        }
        if (m_ppanelTips->ShowsOlder(m_view)) {
            parts.cTips = CountTexts(m_vpstrTips, c_cTips);
            parts.tipsRise = m_pnumberTipsRise->GetValue();
        }
        parts.bMap = m_ppanelMap->ShowsOlder(m_view) && m_pbMapOpen->GetValue();
        if (m_ppanelWeapons->ShowsOlder(m_view) && m_pbWeaponsOpen->GetValue() && m_view != viewLost) {    // no ship to read then
            const ShipRows rows = ReadWeaponRows();
            parts.cWeaponRows = (int)(rows.weapons.size() + rows.cargo.size());
            parts.weaponsRise = m_pnumberWeaponsRise->GetValue();
        }
        if (m_ppanelTarget->ShowsOlder(m_view) && m_pbHasTarget->GetValue()) {
            parts.target = GetWindow()->GetPartStyle(HudStylePart::Target);
            parts.targetDrop = m_pnumberTargetDrop->GetValue();
        }
        if (m_ppanelGauges->ShowsOlder(m_view) && !(m_ppanelStatus && m_ppanelStatus->ReplacesGauges())) {   // not if the player turned them off
            parts.bars = GetWindow()->GetPartStyle(HudStylePart::Center);
            parts.barsSize = GetHudMiddleSize(HudMiddle::RoundBars);
        }
        parts.bTeleport = (GetWindow()->GetOverlayFlags() & ofTeleportPane) != 0;
        const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
        return GetOldPartAreas(parts, (float)size.X(), (float)size.Y());
    }

    // The old waiting-room text goes under the old chat, wherever both of them show: in the older styles, and in the older hangar with any style. In the
    // older styles big news and a vote go under it.
    void MoveOldRoom(bool bModern, float chatDrop, float& messagesDrop)
    {
        float top = c_oldRoomTop;
        if (m_ppanelRoom->ShowsOld() && m_ppanelChat->ShowsOld()) {
            const float height = GetOldWaitingRoomHeight(GetWaitingRoomLines());
            if (height > 0.0f) {
                const float windowHeight = (float)GetEngine()->GetResolutionSizeModifiable()->GetValue().Y();
                const float lines = m_pnumberChatLines->GetValue();
                const float lineHeight = (float)TrekResources::GetFont(GetWindow()->GetChatTextSize(), true)->GetHeight();
                top = floorf(GetOldRoomTop(chatDrop + GetOldChatBottom(lines, lineHeight), height, windowHeight));
                if (!bModern)
                    messagesDrop = floorf(GetOldMessagesDrop(top + height, lines, windowHeight));
            }
        }
        SetMove(m_pnumberOldRoomTop, top);
    }

    // Keeps the old panels that the player chose for parts of this style clear of the new ones around them. The new panels keep clear of the
    // old ones by themselves (places.lua). An old panel has the same size in pixels in every window, and the new ones grow with it.
    void MoveOldPanels(bool bModern)
    {
        float chatDrop = 0.0f, messagesDrop = 0.0f, tipsRise = 0.0f, typingRise = 0.0f, targetDrop = 0.0f, weaponsRise = 0.0f, targetBottom = 0.0f;
        int cChatLinesMost = c_cChatLinesOldMax;
        bool bAnyOlder = false;
        for (FlyingPanel* ppanel : { (FlyingPanel*)m_ppanelChat, (FlyingPanel*)m_ppanelNews, (FlyingPanel*)m_ppanelTips, (FlyingPanel*)m_ppanelTyping, (FlyingPanel*)m_ppanelTarget, (FlyingPanel*)m_ppanelWeapons })
            bAnyOlder = bAnyOlder || ppanel->ShowsOlder(m_view);
        if (bAnyOlder && bModern && m_view != viewOther) {
            const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
            const float width = (float)size.X();
            const float height = (float)size.Y();
            Rect rect;

            // The chat goes under what is over it at the very top: that a sector has no radar, and a warning about our ship
            float topEnd = 0.0f;
            for (FlyingPanel* ppanel : { (FlyingPanel*)m_ppanelNoRadar, (FlyingPanel*)m_ppanelLook }) {
                if (ppanel->GetShownRect(rect))
                    topEnd = std::max(topEnd, floorf(rect.YMax()));
            }
            if (m_ppanelChat->ShowsOlder(m_view) && topEnd > 0.0f)
                chatDrop = topEnd + c_oldGap;

            // It gives way to the messages under it, as the new one does. room.lua tells how high it may be
            PointerPlace place;
            if (m_ppanelChat->ShowsOlder(m_view) && m_ppanelRoom->GetPointerPlace("Old chat", place))
                cChatLinesMost = GetOldChatLinesIn(place.yBend, (float)TrekResources::GetFont(GetWindow()->GetChatTextSize(), true)->GetHeight(), c_cChatLinesOldMax);

            // Big news and a vote go under the chat, or to the top if that is somewhere else
            if (m_ppanelNews->ShowsOlder(m_view)) {
                const float newsTop = m_pfChatLines->GetValue() * 12.0f + c_oldNewsTop;
                const float chatBottom = m_pbNewChatShows->GetValue() ? m_pfNewChatBottom->GetValue()
                    : chatDrop + GetOldChatBottom(m_pfChatLines->GetValue(), m_pfChatLineHeight->GetValue());
                messagesDrop = std::max(floorf(chatBottom), topEnd) + c_oldGap - newsTop;
            }

            // The tips go over the target, old or new
            const bool bOldTips = m_ppanelTips->ShowsOlder(m_view);
            const bool bOldTarget = m_pbOldTargetShows->GetValue() && !(m_view & viewCommand);
            float bottomEnd = bOldTarget ? c_oldTargetTop + c_oldGap : 0.0f;    // what is at the bottom middle goes up to here
            if (m_ppanelTarget->GetShownRect(rect) && rect.YMax() > height - c_oldTypingBottom
                && rect.XMin() < (width + c_oldTipsWidth) / 2 && rect.XMax() > (width - c_oldTipsWidth) / 2)
                bottomEnd = height - rect.YMin() + c_oldGap;
            if (bOldTips) {
                tipsRise = bottomEnd;
                bottomEnd += c_oldTipsTop + c_oldGap;
            }
            else if (m_ppanelTips->GetShownRect(rect) && rect.YMax() > height / 2)
                bottomEnd = std::max(bottomEnd, height - rect.YMin() + c_oldGap);

            // The line being typed goes over both
            if (m_ppanelTyping->ShowsOlder(m_view))
                typingRise = std::max(0.0f, bottomEnd - c_oldTypingBottom);

            // One style has the target at the top right, where the location and the map can be, and the pilot's name for a gunner
            if (m_ppanelTarget->ShowsOlder(m_view) && GetWindow()->GetPartStyle(HudStylePart::Target) == hudGlass) {
                float cornerBottom = 0.0f;
                FlyingPanel* ppanelMap = GetNamedMap() ? m_flightMap.ppanel : m_ppanelMap;
                for (FlyingPanel* ppanel : { (FlyingPanel*)m_ppanelLocation, (FlyingPanel*)m_ppanelTurretOf, ppanelMap }) {
                    if (ppanel->GetShownRect(rect) && rect.XMax() > width - c_glassTargetLeft && rect.YMin() < height / 3)
                        cornerBottom = std::max(cornerBottom, rect.YMax());
                }
                targetDrop = std::max(0.0f, floorf(cornerBottom) + c_oldGap - c_glassTargetTop);
                if (m_pbHasTarget->GetValue())
                    targetBottom = c_glassTargetTop + targetDrop + c_glassTargetHeight;
            }

            // The version line of the command view is under the weapons
            if (m_ppanelWeapons->ShowsOlder(m_view) && m_ppanelVersion->GetShownRect(rect) && rect.XMax() > width - c_oldWeaponsLeft)
                weaponsRise = std::max(0.0f, height - rect.YMin() + c_oldGap - c_oldWeaponsBottom);
        }
        GetWindow()->LimitOldChat(cChatLinesMost);
        MoveOldRoom(bModern, chatDrop, messagesDrop);
        SetMove(m_pnumberChatDrop, chatDrop);
        SetMove(m_pnumberMessagesDrop, messagesDrop);
        SetMove(m_pnumberTipsRise, tipsRise);
        SetMove(m_pnumberTypingRise, typingRise);
        SetMove(m_pnumberTargetDrop, targetDrop);
        SetMove(m_pnumberWeaponsRise, weaponsRise);
        SetIfChanged<float>(m_pfChatDrop, chatDrop);
        SetIfChanged<float>(m_pfMessagesDrop, messagesDrop);
        SetIfChanged<float>(m_pfOldTargetBottom, targetBottom);
    }

    void ReadSurroundings(const FlyingValues& values)
    {
        SetIfChanged<float>(m_pfChatLines, m_pnumberChatLines->GetValue());
        SetIfChanged<float>(m_pfChatRows, (float)GetWindow()->GetChatLines());
        SetIfChanged<float>(m_pfChatLineHeight, (float)TrekResources::GetFont(GetWindow()->GetChatTextSize(), true)->GetHeight());

        const PanelLook lookTyping = m_ppanelTyping->GetModernLook(m_view);
        // An older one that the player chose goes over the tips as the new one does (MoveOldPanels). If the script failed, the tips go over it.
        const bool bOverTips = lookTyping == PanelLook::New || m_ppanelTyping->ShowsOlder(m_view);
        SetIfChanged<bool>(m_pbNewTypingShows, values.bTyping && bOverTips);
        SetIfChanged<bool>(m_pbOldTypingShows, values.bTyping && lookTyping == PanelLook::Old && !bOverTips);
        SetIfChanged<bool>(m_pbOldTipsShow, m_ppanelTips->ShowsOlder(m_view));

        const bool bTarget = m_pbHasTarget->GetValue();
        const PanelLook lookTarget = m_ppanelTarget->GetModernLook(m_view);
        SetIfChanged<bool>(m_pbNewTargetShows, bTarget && lookTarget == PanelLook::New && !m_ppanelTarget->IsOff());
        SetIfChanged<bool>(m_pbOldTargetShows, bTarget && lookTarget == PanelLook::Old
            && GetWindow()->GetPartStyle(HudStylePart::Target) != hudGlass);     // that one isn't at the bottom
        SetIfChanged<bool>(m_pbOldNewsShows, m_ppanelNews->GetModernLook(m_view) == PanelLook::Old);
        SetIfChanged<bool>(m_pbOldVoteShows, m_ppanelVote->GetModernLook(m_view) == PanelLook::Old);

        const PanelLook lookOrders = m_ppanelOrders->GetModernLook(m_view);
        SetIfChanged<bool>(m_pbNewOrdersShow, lookOrders == PanelLook::New && !m_ppanelOrders->IsOff());
        SetIfChanged<bool>(m_pbOldOrdersShow, lookOrders == PanelLook::Old);
        SetIfChanged<bool>(m_pbOldPillsShow, (values.bLives || values.bKills) && m_ppanelLives->GetModernLook(m_view) == PanelLook::Old);
        SetIfChanged<bool>(m_pbNewShipShows, m_ppanelShip->GetModernLook(m_view) == PanelLook::New);
        SetIfChanged<bool>(m_pbNewBarShows, m_ppanelBar->GetModernLook(m_view) == PanelLook::New);
    }

    // Which screen's places count, and whether the bars show. The mouse gets nothing of them while it flies the ship, because there is no pointer then
    void ReadParts(bool bModern)
    {
        bool bPointer = false;
        bool bLoose = false;
        for (const auto& ppart : m_parts) {
            if (m_view != viewOther) {
                ppart->SetScreen((m_view & viewCommand) ? HudScreen::Command : HudScreen::Flight);
                ppart->SetOlder(HasOlderLook(ppart));
            }
            // the large window with the live sector lies over them
            ppart->SetPointer(bModern && m_view != viewOther && !m_plook->IsSectorLarge());
            bPointer = bPointer || ppart->ShowsPointer();
            bLoose = bLoose || (!ppart->IsOff() && ppart->IsLoose());
        }
        SetIfChanged<bool>(m_pbPointer, bPointer);
        SetIfChanged<bool>(m_pbEmptyShows, ShowsEmptyParts(bPointer, bLoose, IsHudSettingsOpen()));
    }

    // True if the player has an older look of it, or of one of the panels in it
    bool HasOlderLook(HudPart* ppart) const
    {
        return std::any_of(m_panels.begin(), m_panels.end(), [&](const TRef<FlyingPanel>& ppanel) { return ppanel->HasPart(ppart) && ppanel->ShowsOlder(m_view); });
    }

    void UpdatePart(HudPart* ppart)
    {
        HudPart::BoxRef pbox;
        if (!HasOlderLook(ppart)) {     // the waiting-room text is new even then, but it's part of the news
            for (const auto& ppanel : m_panels) {
                if (pbox = ppanel->GetBox(ppart))
                    break;
            }
        }
        ppart->Update(pbox);
    }

    // True if a new panel shows
    bool PickAll(bool bModern, OverlayMask om)
    {
        bool bAny = false;
        for (const auto& ppanel : m_panels) {
            // The bars are the last ones, so all of the others know their places by now
            if (ppanel == m_ppanelFirstBar) {
                for (const auto& ppart : m_parts) {
                    if (ppart != m_ppartStatus && ppart != m_ppartChat && ppart != m_ppartOrders && ppart != m_ppartTarget && ppart != m_ppartInvest && ppart != m_ppartScores)
                        UpdatePart(ppart);
                }
            }
            if (c_bFlightChatBox && ppanel == m_ppanelChat) {
                const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
                const int first = GetChatBox(size.X(), size.Y(), m_view == viewFlight).y;
                const int gap = FitFlightBox({0, 0, 4, 4}, size.X(), size.Y()).height;
                const int end = c_bFlightStatus ? (int)m_pfStatusEnd->GetValue() : 0;
                SetIfChanged<float>(m_pfChatStart, (float)GetChatStart(first, end, gap, 0));
            }
            if (ppanel->Pick(*m_puiEngine, bModern, m_view, om))
                bAny = true;
            if (ppanel == m_ppanelEye && ppanel->HasFailed())
                HideEye();
            if (ppanel == m_ppanelGauges && m_ppanelEye && m_view == viewFlight && ppanel->ShowsOld())
                HideEye();
            if (ppanel == m_ppanelStatus) {
                UpdatePart(m_ppartStatus);
                const bool standing = ppanel->ShowsStatus() && !m_ppartStatus->IsMoved();
                const int height = standing ? (int)ppanel->GetBox(m_ppartStatus)->pheight->GetValue() : 0;
                SetIfChanged<float>(m_pfStatusEnd, (float)GetStatusEnd((int)m_ppartStatus->GetTop(), height, standing));
            }
            if (ppanel == m_ppanelChat)
                UpdatePart(m_ppartChat);
            if (ppanel == m_ppanelInvest && m_ppartInvest)
                UpdatePart(m_ppartInvest);
            if (ppanel == m_ppanelScores && m_ppartScores)
                UpdatePart(m_ppartScores);
            if (ppanel == m_ppanelOrders && m_ppartOrders)
                UpdatePart(m_ppartOrders);
            if (ppanel == m_ppanelTarget && m_ppartTarget) {
                UpdatePart(m_ppartTarget);
                const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
                const int gap = FitFlightBox({0, 0, 6, 6}, size.X(), size.Y()).height;
                const bool overTarget = m_view == viewFlight && m_pbHasTarget->GetValue() && ppanel->ShowsNew() && !m_ppartTarget->IsMoved();
                SetIfChanged<float>(m_pfTargetClearance, (float)GetTipsBottom(size.Y(), (int)m_ppartTarget->GetTop(), gap, overTarget));
            }
            // The chat comes before the messages under it, so they get its height in the same frame
            if (ppanel == m_ppanelChat && bModern && m_view != viewOther) {
                SetIfChanged<bool>(m_pbNewChatShows, ppanel->ShowsNew());
                SetIfChanged<float>(m_pfNewChatBottom, m_ppartChat->GetEnd());
            }
        }
        m_pwrap->SetImage(bAny ? (Image*)m_pgroup : Image::GetEmpty());
        SetIfChanged<bool>(m_pbNewsInFront, (m_ppanelVote->ShowsNew() && m_pbHasVote->GetValue())
            || (m_ppanelNews->ShowsNew() && CountTexts(m_vpstrNews, c_cNews) > 0));
        ArrangeMoved();
        FinishMap();
        FinishNamedMap(m_commandMap);
        FinishNamedMap(m_flightMap);
        FinishBar();
        m_plarge->Finish();
        MoveTurretOf(bModern);
        MoveOldPanels(bModern);
        ShipViewClick click;
        if (m_plook->TakeClick(click))
            GetWindow()->OnShipViewClick(click);
        FinishScores();
        FinishSidePanels();
        return bAny;
    }

    // One script per frame. Together they take about half a second, which would be a pause at the launch or at the first F3.
    void PreloadNext()
    {
        for (const auto& ppanel : m_panels) {
            if ((ppanel == m_commandMap.ppanel && !m_commandMap.pbHas->GetValue()) || (ppanel == m_flightMap.ppanel && !m_flightMap.pbHas->GetValue()))
                continue;
            if ((ppanel == m_ppanelLook || ppanel == m_ppanelWindowGauges) && !GetWindow()->HasLooks())
                continue;
            if (ppanel->Preload(*m_puiEngine))
                return;
        }
    }

    // Before a frame is counted, so that every one of them has been drawn too
    void WriteCost(Time now)
    {
        if (!m_bTiming || now - m_timeCostStart < c_secondsPerCostLine)
            return;
        ZString strLine;
        for (const auto& ppanel : m_panels)
            ppanel->TakeCost(strLine);
        if (!strLine.IsEmpty())
            debugf("Flying panels, average per frame: %s\n", (const char*)strLine);
        m_bTiming = false;
    }

public:
    FlyingPanelsImpl(UiEngine& uiEngine) :
        m_puiEngine(&uiEngine),
        m_pgroup(new GroupImage()),
        m_pgroupMouse(new GroupImage()),
        m_pgroupTop(new GroupImage()),
        m_pbOverOld(new SimpleModifiableValue<bool>(false)),
        m_pbNewsInFront(new SimpleModifiableValue<bool>(false)),
        m_pbPointer(new SimpleModifiableValue<bool>(false)),
        m_pbEmptyShows(new SimpleModifiableValue<bool>(false)),
        m_pwrap(new WrapImage(Image::GetEmpty())),
        m_pfRingDiameter(new SimpleModifiableValue<float>(0.0f)),
        m_pfTargetClearance(new SimpleModifiableValue<float>(0.0f)),
        m_pbHasTarget(new SimpleModifiableValue<bool>(false)),
        m_pbTargetIsShip(new SimpleModifiableValue<bool>(false)),
        m_pbTargetHasArmor(new SimpleModifiableValue<bool>(false)),
        m_pbTargetHasShield(new SimpleModifiableValue<bool>(false)),
        m_pbTargetInRange(new SimpleModifiableValue<bool>(false)),
        m_pstrTargetName(new SimpleModifiableValue<ZString>("")),
        m_pstrTargetBonus(new SimpleModifiableValue<ZString>("")),
        m_pstrTargetRange(new SimpleModifiableValue<ZString>("")),
        m_pstrTargetSpeed(new SimpleModifiableValue<ZString>("")),
        m_pstrTargetIntercept(new SimpleModifiableValue<ZString>("")),
        m_pstrTargetKind(new SimpleModifiableValue<ZString>("")),
        m_pfTargetArmor(new SimpleModifiableValue<float>(0.0f)),
        m_pfTargetShield(new SimpleModifiableValue<float>(0.0f)),
        m_pfTargetRed(new SimpleModifiableValue<float>(1.0f)),
        m_pfTargetGreen(new SimpleModifiableValue<float>(1.0f)),
        m_pfTargetBlue(new SimpleModifiableValue<float>(1.0f)),
        m_plistTargetSide(new ContainerList({})),
        m_plistTargetIcon(new ContainerList({})),
        m_pbHasVote(new SimpleModifiableValue<bool>(false)),
        m_pstrVoteQuestion(new SimpleModifiableValue<ZString>("")),
        m_pstrVoteKeys(new SimpleModifiableValue<ZString>("")),
        m_pnumberChatLines(Number::Cast((Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember("NumChatLines"))),
        m_pfChatLines(new SimpleModifiableValue<float>(0.0f)),
        m_pfChatRows(new SimpleModifiableValue<float>((float)c_cChatLinesStart)),
        m_pfChatLineHeight(new SimpleModifiableValue<float>(0.0f)),
        m_pbNewChatShows(new SimpleModifiableValue<bool>(false)),
        m_pfNewChatBottom(new SimpleModifiableValue<float>(0.0f)),
        m_pbNewTypingShows(new SimpleModifiableValue<bool>(false)),
        m_pbOldTypingShows(new SimpleModifiableValue<bool>(false)),
        m_pbOldTipsShow(new SimpleModifiableValue<bool>(false)),
        m_pbNewTargetShows(new SimpleModifiableValue<bool>(false)),
        m_pbOldTargetShows(new SimpleModifiableValue<bool>(false)),
        m_pbOldNewsShows(new SimpleModifiableValue<bool>(false)),
        m_pbOldVoteShows(new SimpleModifiableValue<bool>(false)),
        m_pfOldRoomBottom(new SimpleModifiableValue<float>(0.0f)),
        m_pbNewOrdersShow(new SimpleModifiableValue<bool>(false)),
        m_pbOldOrdersShow(new SimpleModifiableValue<bool>(false)),
        m_pbOldPillsShow(new SimpleModifiableValue<bool>(false)),
        m_pbModernPlaces(new SimpleModifiableValue<bool>(false)),
        m_pbInCommand(new SimpleModifiableValue<bool>(false)),
        m_pbInBase(new SimpleModifiableValue<bool>(false)),
        m_pbLooking(new SimpleModifiableValue<bool>(false)),
        m_pstrLooking(new SimpleModifiableValue<ZString>("")),
        m_pstrNoRadar(new SimpleModifiableValue<ZString>("")),
        m_pbNoRadar(new SimpleModifiableValue<bool>(false)),
        m_pbProbeAsked(new SimpleModifiableValue<bool>(false)),
        m_pbViewButtons(new SimpleModifiableValue<bool>(false)),
        m_pfNamesLevel(new SimpleModifiableValue<float>(-1)),
        m_pstrNamesKey(new SimpleModifiableValue<ZString>(GetPlayerKeyName(TK_CycleRadar).c_str())),
        m_pbNamesStrip(new SimpleModifiableValue<bool>(false)),
        m_pbCanFollow(new SimpleModifiableValue<bool>(false)),
        m_pbFollows(new SimpleModifiableValue<bool>(false)),
        m_pbFreeCamera(new SimpleModifiableValue<bool>(false)),
        m_pstrRoomTitle(new SimpleModifiableValue<ZString>("")),
        m_pstrRoomCountdown(new SimpleModifiableValue<ZString>("")),
        m_pbShowLastOrders(new SimpleModifiableValue<bool>(true)),
        m_pstrQueuedOrder(new SimpleModifiableValue<ZString>("")),
        m_pstrAcceptedOrder(new SimpleModifiableValue<ZString>("")),
        m_pbHasLives(new SimpleModifiableValue<bool>(false)),
        m_pbHasClock(new SimpleModifiableValue<bool>(false)),
        m_pstrClock(new SimpleModifiableValue<ZString>("")),
        m_pbHasKills(new SimpleModifiableValue<bool>(false)),
        m_pstrLives(new SimpleModifiableValue<ZString>("")),
        m_pstrKills(new SimpleModifiableValue<ZString>("")),
        m_pnumberThrottle(Number::Cast((Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember("playerThrottle"))),
        m_pnumberFlash(Number::Cast((Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember("Flash"))),
        m_pfThrust(new SimpleModifiableValue<float>(0.0f)),
        m_pfFuel(new SimpleModifiableValue<float>(0.0f)),
        m_pfAmmo(new SimpleModifiableValue<float>(0.0f)),
        m_pfEnergy(new SimpleModifiableValue<float>(0.0f)),
        m_pfArmor(new SimpleModifiableValue<float>(0.0f)),
        m_pfShield(new SimpleModifiableValue<float>(0.0f)),
        m_pbFlash(new SimpleModifiableValue<bool>(false)),
        m_pstrSpeed(new SimpleModifiableValue<ZString>("")),
        m_pstrSignature(new SimpleModifiableValue<ZString>("")),
        m_pstrBonus(new SimpleModifiableValue<ZString>("")),
        m_pbAutopilot(new SimpleModifiableValue<bool>(false)),
        m_pbArtifact(new SimpleModifiableValue<bool>(false)),
        m_pbCloaked(new SimpleModifiableValue<bool>(false)),
        m_pbVectorLock(new SimpleModifiableValue<bool>(false)),
        m_pbFlag(new SimpleModifiableValue<bool>(false)),
        m_pbSeen(new SimpleModifiableValue<bool>(false)),
        m_pbNewShipShows(new SimpleModifiableValue<bool>(false)),
        m_pstrShipLine(new SimpleModifiableValue<ZString>("")),
        m_pstrShipBonus(new SimpleModifiableValue<ZString>("")),
        m_pstrShipSignature(new SimpleModifiableValue<ZString>("")),
        m_pbIsPod(new SimpleModifiableValue<bool>(false)),
        m_pfEndurance(new SimpleModifiableValue<float>(0.0f)),
        m_pbHasStation(new SimpleModifiableValue<bool>(false)),
        m_pstrStation(new SimpleModifiableValue<ZString>("")),
        m_pfStationArmor(new SimpleModifiableValue<float>(0.0f)),
        m_pfStationShield(new SimpleModifiableValue<float>(0.0f)),
        m_pfStationRed(new SimpleModifiableValue<float>(1.0f)),
        m_pfStationGreen(new SimpleModifiableValue<float>(1.0f)),
        m_pfStationBlue(new SimpleModifiableValue<float>(1.0f)),
        m_pstrVersion(new SimpleModifiableValue<ZString>("")),
        m_pbNewBarShows(new SimpleModifiableValue<bool>(false)),
        m_plook(new LookPanel()),
        m_pfRecipient(new SimpleModifiableValue<float>(0.0f)),
        m_pfVerb(new SimpleModifiableValue<float>(-1.0f)),
        m_pstrRecipient(new SimpleModifiableValue<ZString>("")),
        m_pstrRockHint(new SimpleModifiableValue<ZString>("")),
        m_pbWingsOpen(new SimpleModifiableValue<bool>(false)),
        m_pbWeaponsOpen(new SimpleModifiableValue<bool>(false)),
        m_pstrShipType(new SimpleModifiableValue<ZString>("")),
        m_pfState(new SimpleModifiableValue<float>(0.0f)),
        m_pbStateBox(new SimpleModifiableValue<bool>(false)),
        m_pstrState(new SimpleModifiableValue<ZString>("")),
        m_pbHasTurretOf(new SimpleModifiableValue<bool>(false)),
        m_pstrTurretOf(new SimpleModifiableValue<ZString>("")),
        m_plistScoreLines(new ContainerList({})),
        m_pfScoreInHangar(new SimpleModifiableValue<float>(1.0f)),
        m_pfScoreGaps(new SimpleModifiableValue<float>(0.0f)),
        m_pstrGameTime(new SimpleModifiableValue<ZString>("")),
        m_pinvest(new InvestPanel(InvestPanelInfo(), [this](InvestAction action, int id, bool bOn) {
            if (action == InvestAction::Point)
                m_investReader.Do(action, id, bOn);
            else {
                m_investAction = action;
                m_idInvest = id;
            }
        })),
        m_pteams(new TeamsPanel(TeamsPanelInfo(), [this](int id, bool bMenu) {
            m_idTeamsRow = id;
            m_bTeamsMenu = bMenu;
        })),
        m_pbTeamsSmall(new SimpleModifiableValue<bool>(false)),
        m_pstrMoney(new SimpleModifiableValue<ZString>("")),
        m_pchat(new ChatPanel(ChatPanelInfo())),
        m_mapReader(true),
        m_pmap(new SectorMapPanel(SectorMapInfo(), [this](SectorMapAction action, int idSector, bool bCanDrag) {
            if (RunsAtOnce(action))
                m_mapReader.Do(action, idSector, bCanDrag);
            else {
                m_mapAction = action;
                m_idMapSector = idSector;
            }
        }, true)),
        m_pfMapPlotMinimum(new SimpleModifiableValue<float>(0.0f)),
        m_pbMapOpen(new SimpleModifiableValue<bool>(false)),
        m_pbCommandMapOpen(new SimpleModifiableValue<bool>(false)),
        m_plarge(new LargeMap()),
        m_pbLargeOpen(new SimpleModifiableValue<bool>(false)),
        m_pbLargeLow(new SimpleModifiableValue<bool>(false)),
        m_pstrLocation(new SimpleModifiableValue<ZString>("")),
        m_pbInTurret(new SimpleModifiableValue<bool>(false)),
        m_pfChatDrop(new SimpleModifiableValue<float>(0.0f)),
        m_pfMessagesDrop(new SimpleModifiableValue<float>(0.0f)),
        m_pfOldTargetBottom(new SimpleModifiableValue<float>(0.0f))
    {
        INameSpace* pnsGamePanes = GetModeler()->GetNameSpace("gamepanes");
        CastTo(m_pnumberTurretOfDrop, (Value*)pnsGamePanes->FindMember("TurretOfDrop"));
        CastTo(m_pnumberChatDrop, (Value*)pnsGamePanes->FindMember("ChatDrop"));
        CastTo(m_pnumberMessagesDrop, (Value*)pnsGamePanes->FindMember("MessagesDrop"));
        CastTo(m_pnumberTipsRise, (Value*)pnsGamePanes->FindMember("TipsRise"));
        CastTo(m_pnumberTypingRise, (Value*)pnsGamePanes->FindMember("TypingRise"));
        CastTo(m_pnumberTargetDrop, (Value*)pnsGamePanes->FindMember("TargetDrop"));
        CastTo(m_pnumberWeaponsRise, (Value*)pnsGamePanes->FindMember("WeaponsRise"));
        CastTo(m_pnumberOldRoomTop, (Value*)pnsGamePanes->FindMember("OldRoomTop"));

        for (auto& pstr : m_vpstrTips)
            pstr = new SimpleModifiableValue<ZString>("");
        for (auto& pstr : m_vpstrNews)
            pstr = new SimpleModifiableValue<ZString>("");
        for (auto& pstr : m_vpstrRoomLines)
            pstr = new SimpleModifiableValue<ZString>("");
        for (auto& pf : m_vpfRoomKinds)
            pf = new SimpleModifiableValue<float>(0.0f);
        for (auto& pb : m_vpbVerbOn)
            pb = new SimpleModifiableValue<bool>(false);

        SetTargetColor(Color::White());
        m_pimage = CreateUndetectableImage(m_pwrap);
        for (int layer = (int)FlyingPanel::Layer::Moved; layer < (int)FlyingPanel::Layer::Count; ++layer) {
            m_layers[layer] = new GroupImage();
            m_pgroupTop->AddImageToTop(m_layers[layer]);
        }
        m_pimageTop = new OneOfTwoPlaces(m_pgroupTop, m_pbOverOld, false);
        m_pimageFront = new OneOfTwoPlaces(m_pgroupTop, m_pbOverOld, true);

        // The parts that the player can move. The scripts around one know whether it was, so that they don't keep its place free
        m_ppartChat = AddPart("chat", "Chat", HudPart::Corner::Lines);
        HudPart* ppartMap = AddPart("map", "Map", c_bFlightMapBox ? HudPart::Corner::Both : HudPart::Corner::All);
        const auto listCorner = c_bFlightLists ? HudPart::Corner::Both : HudPart::Corner::All;
        m_ppartWeapons = AddPart("weapons", "Weapons", listCorner);
        m_ppartCargo = AddPart("cargo", "Cargo", listCorner);
        const auto bottomCorner = c_bFlightTarget ? HudPart::Corner::Both : HudPart::Corner::All;
        HudPart* ppartTarget = AddPart("target", "Target", bottomCorner);
        if (c_bFlightTarget)
            m_ppartTarget = ppartTarget;
        HudPart* ppartNews = AddPart("news", "News and votes", c_bFlightChatBox ? HudPart::Corner::Both : HudPart::Corner::All);
        HudPart* ppartTips = AddPart("tips", "Messages", bottomCorner);

        // For places.lua: what shows under the chat. The chat needs it too, because it gives way to it.
        FlyingPanel::Values valuesMessages = {
            { "Has vote", Expose<bool>(m_pbHasVote) },
            { "Vote question", Expose<ZString>(m_pstrVoteQuestion) },
            { "Vote keys", Expose<ZString>(m_pstrVoteKeys) },
            { "Old news shows", Expose<bool>(m_pbOldNewsShows) },
            { "Old vote shows", Expose<bool>(m_pbOldVoteShows) },
            { "Old room bottom", Expose<float>(m_pfOldRoomBottom) },
            { "Room title", Expose<ZString>(m_pstrRoomTitle) },
            { "Room countdown", Expose<ZString>(m_pstrRoomCountdown) },
        };
        for (int i = 0; i < c_cRoomLines; ++i) {
            valuesMessages["Room line " + std::to_string(i + 1)] = Expose<ZString>(m_vpstrRoomLines[i]);
            valuesMessages["Room kind " + std::to_string(i + 1)] = Expose<float>(m_vpfRoomKinds[i]);
        }
        for (int i = 0; i < c_cNews; ++i)
            valuesMessages["News " + std::to_string(i + 1)] = Expose<ZString>(m_vpstrNews[i]);
        ppartNews->AddModeTo(valuesMessages);

        FlyingPanel::Values valuesTop = valuesMessages;
        valuesTop.insert({
            { "Chat lines", Expose<float>(m_pfChatLines) },
            { "Chat line height", Expose<float>(m_pfChatLineHeight) },
            { "New chat shows", Expose<bool>(m_pbNewChatShows) },
            { "New chat bottom", Expose<float>(m_pfNewChatBottom) },
            { "Old chat drop", Expose<float>(m_pfChatDrop) },
            { "Messages drop", Expose<float>(m_pfMessagesDrop) },
        });

        // Pick the eye first so the other panels can keep their signs if it fails.
        if (c_bFlightEye) {
            m_pbEyeSeen = new SimpleModifiableValue<bool>(false);
            m_pfEyeReplacesSeen = new SimpleModifiableValue<float>(0.0f);
            m_pfKeepLookWords = new SimpleModifiableValue<float>(1.0f);
            FlyingPanel::Values valuesEye;
            AddBoxNumbers(valuesEye, "First eye", m_eyeBox);
            valuesEye["Eye seen"] = Expose<bool>(m_pbEyeSeen);
            FlyingPanel::Options optionsEye;
            optionsEye.viewsNew = viewFlight | viewCommandInFlight;
            optionsEye.bOldInOther = false;
            optionsEye.ppart = AddPart("eye", "Eye", HudPart::Corner::Both);
            m_ppanelEye = AddPanel("eye", "flying/eye.lua", nullptr, valuesEye, optionsEye);
        }

        const FlyingPanel::Values valuesGauges = {
            { "Thrust", Expose<float>(m_pfThrust) },
            { "Fuel", Expose<float>(m_pfFuel) },
            { "Ammo", Expose<float>(m_pfAmmo) },
            { "Energy", Expose<float>(m_pfEnergy) },
            { "Armor", Expose<float>(m_pfArmor) },
            { "Shield", Expose<float>(m_pfShield) },
            { "Flash", Expose<bool>(m_pbFlash) },
            { "Bar width", Expose<float>(new SimpleModifiableValue<float>(GetBarWidth(GetConfiguration()->GetIntValue("BarWidth", c_barWidthPercent)))) },
            { "Speed", Expose<ZString>(m_pstrSpeed) },
            { "Signature", Expose<ZString>(m_pstrSignature) },
            { "Bonus", Expose<ZString>(m_pstrBonus) },
            { "Autopilot", Expose<bool>(m_pbAutopilot) },
            { "Artifact", Expose<bool>(m_pbArtifact) },
            { "Cloaked", Expose<bool>(m_pbCloaked) },
            { "Vector lock", Expose<bool>(m_pbVectorLock) },
            { "Flag", Expose<bool>(m_pbFlag) },
            { "Seen", Expose<bool>(m_pbSeen) },
            { "Part scale", Expose<float>(GetHudMiddleSizeValue(HudMiddle::RoundBars)) },      // for the texts too
        };

        if (c_bFlightStatus) {
            m_pboolStatus = new ModifiableBoolean(false);
            m_pfStatusEnd = new SimpleModifiableValue<float>(0.0f);
            m_ppartStatus = AddPart("status", "Software status bar", HudPart::Corner::Both);
            FlyingPanel::Options optionsStatus;
            optionsStatus.viewsNew = viewFlight;
            optionsStatus.pboolInMenu = m_pboolStatus;
            optionsStatus.bOldInOther = false;
            optionsStatus.ppart = m_ppartStatus;
            FlyingPanel::Values valuesStatus = valuesGauges;
            AddFlightBox(valuesStatus, "First status", GetCockpitStatusBox);
            AddFlightBox(valuesStatus, "First native status", GetStatusBox);
            m_ppanelStatus = AddPanel("status", "flying/status.lua", nullptr, valuesStatus, optionsStatus);
            valuesTop["Status end"] = Expose<float>(m_pfStatusEnd);
        }

        FlyingPanel::Values valuesChat;
        m_pchat->AddTo(valuesChat);
        FlyingPanel::Values valuesTyping = valuesChat;
        m_ppartChat->AddBoxTo(valuesTyping);
        if (c_bFlightStatus)
            valuesChat["Status end"] = Expose<float>(m_pfStatusEnd);
        if (c_bFlightChatBox) {
            AddFlightBox(valuesChat, "First chat", GetChatBox);
            m_pfChatStart = new SimpleModifiableValue<float>(0.0f);
            valuesChat["Chat start"] = Expose<float>(m_pfChatStart);
        }
        valuesChat["Chat rows"] = Expose<float>(m_pfChatRows);
        valuesChat.insert(valuesMessages.begin(), valuesMessages.end());
        FlyingPanel::Options optionsChat;
        optionsChat.ppart = m_ppartChat;
        optionsChat.stylePart = HudStylePart::Chat;
        optionsChat.bMouse = true;              // on lines that name a sector, in the command view
        m_ppanelChat = AddPanel("chat", "flying/chat.lua", "ShowOldChat", valuesChat, optionsChat);

        TRef<Boolean> pboolTargetInMenu = Boolean::Cast((Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember("ShowTargetHUD"));
        FlyingPanel::Options optionsTarget;
        optionsTarget.pboolInMenu = pboolTargetInMenu;
        optionsTarget.stylePart = HudStylePart::Target;
        optionsTarget.viewsOlder = viewAll & ~viewCommand;  // there the older styles only have a few lines of text, all the same
        optionsTarget.viewsAlways = viewCommand;    // the old text there is not in the menu either
        optionsTarget.viewsNew = viewAll & ~viewOutside;    // where the old one shows
        optionsTarget.bOldInOther = false;
        optionsTarget.ppart = ppartTarget;
        FlyingPanel::Values valuesTarget = {
            { "Has target", Expose<bool>(m_pbHasTarget) },
            { "Target is ship", Expose<bool>(m_pbTargetIsShip) },
            { "Target has armor", Expose<bool>(m_pbTargetHasArmor) },
            { "Target has shield", Expose<bool>(m_pbTargetHasShield) },
            { "Target in range", Expose<bool>(m_pbTargetInRange) },
            { "Target name", Expose<ZString>(m_pstrTargetName) },
            { "Target bonus", Expose<ZString>(m_pstrTargetBonus) },
            { "Target range", Expose<ZString>(m_pstrTargetRange) },
            { "Target speed", Expose<ZString>(m_pstrTargetSpeed) },
            { "Target intercept", Expose<ZString>(m_pstrTargetIntercept) },
            { "Target kind", Expose<ZString>(m_pstrTargetKind) },
            { "Target armor", Expose<float>(m_pfTargetArmor) },
            { "Target shield", Expose<float>(m_pfTargetShield) },
            { "Target red", Expose<float>(m_pfTargetRed) },
            { "Target green", Expose<float>(m_pfTargetGreen) },
            { "Target blue", Expose<float>(m_pfTargetBlue) },
            { "Target side", TypeExposer<TRef<ContainerList>>::Create(m_plistTargetSide) },
            { "Target icon", TypeExposer<TRef<ContainerList>>::Create(m_plistTargetIcon) },
            { "In turret", Expose<bool>(m_pbInTurret) },
        };
        if (c_bFlightTarget)
            AddFlightBox(valuesTarget, "First target", GetTargetBox);
        if (c_bPodLayout)
            valuesTarget["Pod room"] = Expose<float>(m_pfPodRoom);
        m_ppanelTarget = AddPanel("target", "flying/target.lua", "ShowOldTarget", valuesTarget, optionsTarget);

        // For places.lua: what shows at the bottom
        FlyingPanel::Values valuesBottom = {
            { "New target shows", Expose<bool>(m_pbNewTargetShows) },
            { "Old target shows", Expose<bool>(m_pbOldTargetShows) },
            { "New typing shows", Expose<bool>(m_pbNewTypingShows) },
            { "Old typing shows", Expose<bool>(m_pbOldTypingShows) },
            { "Old tips show", Expose<bool>(m_pbOldTipsShow) },
            { "New bar shows", Expose<bool>(m_pbNewBarShows) },
            { "State box shows", Expose<bool>(m_pbStateBox) },
        };
        if (c_bFlightTarget) {
            AddFlightBox(valuesBottom, "First target", GetTargetBox);
            AddFlightBox(valuesBottom, "First tips", GetTipsBox);
            valuesBottom["Target clearance"] = Expose<float>(m_pfTargetClearance);
        }
        ppartTarget->AddModeTo(valuesBottom);
        ppartTips->AddModeTo(valuesBottom);
        FlyingPanel::Values valuesTips = valuesBottom;
        for (int i = 0; i < c_cTips; ++i)
            valuesTips["Tip " + std::to_string(i + 1)] = Expose<ZString>(m_vpstrTips[i]);
        if (c_bPodLayout)
            valuesTips["Pod room"] = Expose<float>(m_pfPodRoom);
        FlyingPanel::Options optionsTips;
        optionsTips.ppart = ppartTips;
        optionsTips.stylePart = HudStylePart::Messages;
        m_ppanelTips = AddPanel("tips", "flying/tips.lua", "ShowOldTips", valuesTips, optionsTips);

        // The line being typed goes above the tips, so it needs their values too
        valuesTyping.insert(valuesTips.begin(), valuesTips.end());
        FlyingPanel::Options optionsTyping;
        optionsTyping.stylePart = HudStylePart::Chat;
        optionsTyping.viewsOlder = viewAll & ~viewCommand;  // there it is a row of the order buttons
        optionsTyping.layer = FlyingPanel::Layer::Window;
        m_ppanelTyping = AddPanel("typing", "flying/typing.lua", "ShowOldTyping", valuesTyping, optionsTyping);

        // These three are one part for the player. News is a warning and a vote wants an answer, so they lie over the large map too.
        FlyingPanel::Options optionsNews;
        optionsNews.layer = FlyingPanel::Layer::Message;
        optionsNews.ppart = ppartNews;
        FlyingPanel::Options optionsRoom = optionsNews;
        optionsNews.stylePart = HudStylePart::Messages;
        m_ppanelNews = AddPanel("news", "flying/news.lua", "ShowOldNews", valuesTop, optionsNews);
        m_ppanelVote = AddPanel("vote", "flying/vote.lua", "ShowOldVote", valuesTop, optionsNews);
        optionsRoom.layer = FlyingPanel::Layer::Panel;  // it stays for minutes, on the first line of the large map
        optionsRoom.omOldInOther = 0;   // not in dialog.mdl (CreateWaitingRoomImage)
        m_ppanelRoom = AddPanel("waiting room", "flying/room.lua", "ShowOldWaitingRoom", valuesTop, optionsRoom);

        FlyingPanel::Options optionsOrders;
        optionsOrders.pboolInMenu = m_pbShowLastOrders;
        FlyingPanel::Values valuesOrders = {
            { "Queued order", Expose<ZString>(m_pstrQueuedOrder) },
            { "Accepted order", Expose<ZString>(m_pstrAcceptedOrder) },
            { "Old pills show", Expose<bool>(m_pbOldPillsShow) },
        };
        if (c_bFlightOrders) {
            m_ppartOrders = AddPart("orders", "Your orders", HudPart::Corner::Both);
            optionsOrders.ppart = m_ppartOrders;
            AddFlightBox(valuesOrders, "First orders", GetOrderBox);
        }
        m_ppanelOrders = AddPanel("orders", "flying/orders.lua", "ShowOldOrders", valuesOrders, optionsOrders);

        // For places.lua: what shows at the left, under the orders
        FlyingPanel::Values valuesLeft = {
            { "Has lives", Expose<bool>(m_pbHasLives) },
            { "Has kills", Expose<bool>(m_pbHasKills) },
            { "Has clock", Expose<bool>(m_pbHasClock) },
            { "New orders show", Expose<bool>(m_pbNewOrdersShow) },
            { "Old orders show", Expose<bool>(m_pbOldOrdersShow) },
            { "New ship shows", Expose<bool>(m_pbNewShipShows) },
            { "Is pod", Expose<bool>(m_pbIsPod) },
        };

        if (m_ppartOrders) {
            m_ppartOrders->AddBoxTo(valuesLeft);
            m_ppartOrders->AddModeTo(valuesLeft);
        }
        FlyingPanel::Values valuesLives = valuesLeft;
        valuesLives["Lives"] = Expose<ZString>(m_pstrLives);
        valuesLives["Kills"] = Expose<ZString>(m_pstrKills);
        valuesLives["Clock"] = Expose<ZString>(m_pstrClock);
        FlyingPanel::Options optionsLives;
        optionsLives.viewsNew = viewAll & ~viewLost;    // the old ones need a ship in space
        optionsLives.bOldInOther = false;
        m_ppanelLives = AddPanel("lives and kills", "flying/lives.lua", "ShowOldLives", valuesLives, optionsLives);

        // The old texts of the command view are in the hangar too, but not in the cockpit
        FlyingPanel::Options optionsCommand;
        optionsCommand.viewsNew = viewCommand;
        FlyingPanel::Values valuesShip = {
            { "Ship line", Expose<ZString>(m_pstrShipLine) },
            { "Ship bonus", Expose<ZString>(m_pstrShipBonus) },
            { "Ship signature", Expose<ZString>(m_pstrShipSignature) },
            { "Speed", Expose<ZString>(m_pstrSpeed) },
            { "Armor", Expose<float>(m_pfArmor) },
            { "Shield", Expose<float>(m_pfShield) },
            { "Energy", Expose<float>(m_pfEnergy) },
            { "Ammo", Expose<float>(m_pfAmmo) },
            { "Fuel", Expose<float>(m_pfFuel) },
            { "Thrust", Expose<float>(m_pfThrust) },
            { "Endurance", Expose<float>(m_pfEndurance) },
            { "Autopilot", Expose<bool>(m_pbAutopilot) },
            { "Cloaked", Expose<bool>(m_pbCloaked) },
            { "Vector lock", Expose<bool>(m_pbVectorLock) },
            { "Seen", Expose<bool>(m_pbSeen) },
            { "Has station", Expose<bool>(m_pbHasStation) },
            { "Station", Expose<ZString>(m_pstrStation) },
            { "Station armor", Expose<float>(m_pfStationArmor) },
            { "Station shield", Expose<float>(m_pfStationShield) },
            { "Station red", Expose<float>(m_pfStationRed) },
            { "Station green", Expose<float>(m_pfStationGreen) },
            { "Station blue", Expose<float>(m_pfStationBlue) },
        };
        valuesShip.insert(valuesLeft.begin(), valuesLeft.end());
        m_ppanelShip = AddPanel("ship", "flying/ship.lua", "ShowOldShip", valuesShip, optionsCommand);

        FlyingPanel::Options optionsBar;
        optionsBar.viewsNew = viewCommand;
        optionsBar.bOldInOther = false;
        optionsBar.bMouse = true;
        FlyingPanel::Values valuesBar = {
            { "Recipient", Expose<float>(m_pfRecipient) },
            { "Recipient name", Expose<ZString>(m_pstrRecipient) },
            { "Verb", Expose<float>(m_pfVerb) },
            { "Rock hint", Expose<ZString>(m_pstrRockHint) },
            { "New typing shows", Expose<bool>(m_pbNewTypingShows) },
            { "Wings open", Expose<bool>(m_pbWingsOpen) },
            { "Press wings", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
                m_pbWingsOpen->SetValue(!m_pbWingsOpen->GetValue());
                return true;
            })) },
        };
        for (int i = 0; i < c_cRecipientButtons; ++i) {
            valuesBar["Press recipient " + std::to_string(i + 1)] = CreateButton([i](ConsoleData* pconsole) { pconsole->OnRecipientButton(i); });
        }
        for (int i = 0; i < c_widMax; ++i) {
            const std::string strNumber = std::to_string(i + 1);
            valuesBar["Wing " + strNumber] = StringExposer::CreateStatic(ZString(c_pszWingName[i]));
            valuesBar["Press wing " + strNumber] =
                CreateButton([i](ConsoleData* pconsole) { pconsole->OnRecipientButton(c_cRecipientButtons + i); });
        }
        for (int i = 0; i < c_cVerbs; ++i) {
            const std::string strNumber = std::to_string(i + 1);
            TRef<Surface> picture = GetSymbolPicture(GetOrderFile(i + 1));
            if (picture && IsForScript(picture))
                valuesBar["Order icon " + strNumber] = TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(picture, "order icon"));
            valuesBar["Verb on " + strNumber] = Expose<bool>(m_vpbVerbOn[i]);
            valuesBar["Press verb " + strNumber] = CreateButton([i](ConsoleData* pconsole) { pconsole->OnVerbButton(i); });
        }
        m_ppanelBar = AddPanel("order buttons", "flying/bar.lua", "ShowOldBar", valuesBar, optionsBar);

        FlyingPanel::Options optionsBack = optionsBar;
        optionsBack.viewsNew = viewCommand;     // in flight only while the player looks at another sector
        m_ppanelBack = AddPanel("back button", "flying/back.lua", "ShowOldBack", {
            { "Map open", Expose<bool>(m_pbMapOpen) },
            { "Looking", Expose<ZString>(m_pstrLooking) },
            { "Press back", CreateButton([](ConsoleData* pconsole) { pconsole->OnBackButton(); }) },
        }, optionsBack);

        m_ppanelNoRadar = AddPanel("no radar", "flying/no_radar.lua", NULL, {
            { "No radar", Expose<ZString>(m_pstrNoRadar) },
            { "Probe asked", Expose<bool>(m_pbProbeAsked) },
            { "Press probe", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([]() {
                AskForProbeInScene();
                return true;
            })) },
        }, optionsBack);

        const auto fnViewButton = [](void (TrekWindow::*pfn)()) {
            return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pfn]() {
                (GetWindow()->*pfn)();
                return true;
            }));
        };
        FlyingPanel::Values valuesView = {
            { "Names level", Expose<float>(m_pfNamesLevel) },
            { "Names key", Expose<ZString>(m_pstrNamesKey) },
            { "Map open", Expose<bool>(m_pbMapOpen) },
            { "Can follow", Expose<bool>(m_pbCanFollow) },
            { "Follows", Expose<bool>(m_pbFollows) },
            { "Free camera", Expose<bool>(m_pbFreeCamera) },
            { "Press whole", fnViewButton(&TrekWindow::ShowWholeSector) },
            { "Press follow", fnViewButton(&TrekWindow::ToggleFollow) },
            { "Press free", fnViewButton(&TrekWindow::ToggleFreeCamera) },
        };
        for (int button = 0; button < 4; button++) {
            valuesView["Press names " + std::to_string(button)] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([button]() {
                const int level = GetWindow()->GetRadarMode();
                if (ShowsNameStrip(level, true))
                    GetWindow()->SetCommandNames(PressNameStrip(button, level));
                return true;
            }));
        }
        AddPanel("view buttons", "flying/view_buttons.lua", NULL, valuesView, optionsBack);

        m_ppanelVersion = AddPanel("version", "flying/version.lua", "ShowOldVersion", { { "Version", Expose<ZString>(m_pstrVersion) } }, optionsCommand);

        m_pboolCenterInMenu = Boolean::Cast((Value*)GetModeler()->GetNameSpace("gamepanes")->FindMember("ShowCenterHUD"));
        FlyingPanel::Options optionsGauges;
        optionsGauges.viewsNew = viewFlight;
        optionsGauges.bOldInOther = false;
        optionsGauges.pboolInMenu = m_pboolCenterInMenu;
        optionsGauges.ppanelStatus = m_ppanelStatus;
        optionsGauges.stylePart = HudStylePart::Center;
        optionsGauges.keepNamesOff = PanelAreas::Keep::Words;   // the rings are around the middle, where the player aims
        FlyingPanel::Values valuesMainGauges = valuesGauges;
        if (c_bSharpCargoIcons) {
            for (const char* name : { "gauge-fuel", "gauge-ammo" }) {
                TRef<Surface> picture = GetSymbolPicture(name);
                if (picture && IsForScript(picture))
                    valuesMainGauges[name] = TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(picture, name));
            }
        }
        if (c_bFlightRings) {
            m_ppartRings = AddPart("rings", "Round bars", HudPart::Corner::Both);
            optionsGauges.ppart = m_ppartRings;
            AddFlightBox(valuesMainGauges, "First rings", GetRingBox);
            valuesMainGauges["Ring diameter"] = Expose<float>(m_pfRingDiameter);
        }
        m_ppanelGauges = AddPanel("gauges", "flying/gauges.lua", "ShowOldGauges", valuesMainGauges, optionsGauges);

        FlyingPanel::Options optionsWindowGauges;
        optionsWindowGauges.viewsNew = viewCommandInFlight;
        optionsWindowGauges.bOldInOther = false;
        optionsWindowGauges.pboolInMenu = m_plook->GetGauges();
        FlyingPanel::Values valuesWindowGauges = valuesGauges;
        m_plook->AddGaugesTo(valuesWindowGauges);
        // the size that the player gave to the round bars is for the large ones, and these have to fit in the window
        valuesWindowGauges.erase("Part scale");
        valuesWindowGauges["Round bars size"] = Expose<float>(new SimpleModifiableValue<float>(1.0f));
        m_ppanelWindowGauges = AddPanel("window gauges", "flying/gauges.lua", nullptr, valuesWindowGauges, optionsWindowGauges);

        FlyingPanel::Options optionsLook;
        optionsLook.viewsNew = viewCommandInFlight | viewFlight;
        optionsLook.bOldInOther = false;
        optionsLook.bMouse = true;
        optionsLook.pboolInMenu = m_plook->GetLooking();
        optionsLook.keepNamesOff = PanelAreas::Keep::EachPart;  // the window, the words and the warning are in different corners
        FlyingPanel::Values valuesLook = valuesLeft;
        valuesLook["Map open"] = Expose<bool>(m_pbMapOpen);
        valuesLook["Looking"] = Expose<ZString>(m_pstrLooking);
        m_plook->AddTo(valuesLook);
        m_ppanelLook = AddPanel("look", "flying/look.lua", nullptr, valuesLook, optionsLook);

        // For places.lua: what shows at the top right, above the weapons
        const FlyingPanel::Values valuesCorner = {
            { "Map open", Expose<bool>(m_pbMapOpen) },
            { "In turret", Expose<bool>(m_pbInTurret) },
            { "New target shows", Expose<bool>(m_pbNewTargetShows) },
            { "Old target bottom", Expose<float>(m_pfOldTargetBottom) },
        };

        FlyingPanel::Values valuesWeapons = {
            { "Weapons open", Expose<bool>(m_pbWeaponsOpen) },
            { "Ship type", Expose<ZString>(m_pstrShipType) },
            { "Weapon rows", TypeExposer<TRef<ContainerList>>::Create(m_weapons.plist) },
            { "Cargo rows", TypeExposer<TRef<ContainerList>>::Create(m_cargo.plist) },
        };
        if (c_bFlightLists) {
            AddFlightBox(valuesWeapons, "First weapons", GetWeaponsBox);
            AddFlightBox(valuesWeapons, "First cargo", GetCargoBox);
            m_pfWeaponsMinimum = new SimpleModifiableValue<float>((float)GetListHeight(0, 38, 24, 0));
            m_pfCargoMinimum = new SimpleModifiableValue<float>((float)GetListHeight(0, 36, 24, 0));
            valuesWeapons["Weapons minimum"] = Expose<float>(m_pfWeaponsMinimum);
            valuesWeapons["Cargo minimum"] = Expose<float>(m_pfCargoMinimum);
        }
        m_ppartWeapons->AddModeTo(valuesWeapons);
        m_ppartCargo->AddModeTo(valuesWeapons);
        // What usually stands above them on F3 leaves them its room when it was moved
        ppartTarget->AddModeTo(valuesWeapons);
        ppartMap->AddModeTo(valuesWeapons);
        valuesWeapons.insert(valuesCorner.begin(), valuesCorner.end());
        // The pictures of the old rows, in the order of WeaponRowIcon and without its None. A row can do without one.
        static const char* const c_vszWeaponIcons[] = {
            "invweaponiconbmp", "misslebmp", "invequipmenticonbmp", "invturreticonbmp", "invcargoiconbmp"
        };
        static const char* const c_vszNewWeaponIcons[] = { "part-weapon", "part-missile", "part-equipment", "part-turret", "part-cargo" };
        static_assert(_countof(c_vszNewWeaponIcons) == _countof(c_vszWeaponIcons), "each row has both");
        for (int i = 0; i < _countof(c_vszWeaponIcons); ++i) {
            const std::string strNumber = std::to_string(i + 1);
            TRef<Surface> psurface = GetSymbolPicture(c_vszNewWeaponIcons[i]);
            if (!psurface)
                psurface = GetModeler()->LoadSurface(c_vszWeaponIcons[i], true, false);
            const bool bHasIcon = IsForScript(psurface);
            valuesWeapons["Has weapon icon " + strNumber] = TypeExposer<bool>::Create(bHasIcon);
            if (bHasIcon) {
                valuesWeapons["Weapon icon " + strNumber] =
                    TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(psurface, c_vszWeaponIcons[i]));
            }
        }
        FlyingPanel::Options optionsWeapons;
        // in a base the old one is empty (OnLoadoutChanged in inventoryimage.cpp)
        optionsWeapons.viewsNew = viewAll & ~(viewCommandInBase | viewLost);
        optionsWeapons.omOldInOther = ofInventory;
        optionsWeapons.stylePart = HudStylePart::Weapons;
        optionsWeapons.ppart = m_ppartWeapons;
        m_ppanelWeapons = AddPanel("weapons", "flying/weapons.lua", "ShowOldWeapons", valuesWeapons, optionsWeapons);
        FlyingPanel::Options optionsCargo = optionsWeapons;
        optionsCargo.bOldInOther = false;
        optionsCargo.ppart = m_ppartCargo;
        m_ppanelCargo = AddPanel("cargo", "flying/cargo.lua", nullptr, valuesWeapons, optionsCargo);

        FlyingPanel::Options optionsState;
        optionsState.omOldInOther = 0;      // the old ones have flags of their own
        AddPanel("state", "flying/state.lua", "ShowOldState", {
            { "State", Expose<float>(m_pfState) },
            { "State text", Expose<ZString>(m_pstrState) },
            { "Endurance", Expose<float>(m_pfEndurance) },
        }, optionsState);

        FlyingPanel::Values valuesTurretOf = valuesCorner;
        valuesTurretOf["Has turret of"] = Expose<bool>(m_pbHasTurretOf);
        valuesTurretOf["Turret of"] = Expose<ZString>(m_pstrTurretOf);
        FlyingPanel::Options optionsTurretOf;
        optionsTurretOf.viewsNew = viewAll & ~viewOutside;      // where the old one shows
        optionsTurretOf.omOldInOther = ofInHangar;
        m_ppanelTurretOf = AddPanel("turret of", "flying/turret_of.lua", "ShowOldTurretOf", valuesTurretOf, optionsTurretOf);

        FlyingPanel::Values valuesScores = valuesLeft;
        m_ppartChat->AddBoxTo(valuesScores);
        ppartMap->AddBoxTo(valuesScores);
        valuesScores.insert({
            { "State box shows", Expose<bool>(m_pbStateBox) },
            { "Score lines", TypeExposer<TRef<ContainerList>>::Create(m_plistScoreLines) },
            { "Score gaps", Expose<float>(m_pfScoreGaps) },
            { "Game time", Expose<ZString>(m_pstrGameTime) },
            { "Press close scores", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
                m_bCloseScores = true;
                return true;
            })) },
        });
        FlyingPanel::Options optionsScores;
        optionsScores.bMouse = true;
        optionsScores.layer = FlyingPanel::Layer::Window;
        optionsScores.omOldInOther = ofGameState;
        optionsScores.bInHangar = true;
        auto addScores = [&]() {
            m_ppanelScores = AddPanel("scores", "flying/scores.lua", "ShowOldScores", valuesScores, optionsScores);
        };
        if (!c_bFlightTeam)
            addScores();

        // Before the maps, which the mouse finds first. Without a ship of ours there is nothing to do in them.
        FlyingPanel::Values valuesInvest = valuesLeft;
        m_pinvest->AddTo(valuesInvest);
        valuesInvest["Money"] = Expose<ZString>(m_pstrMoney);
        valuesInvest["Map open"] = Expose<bool>(m_pbMapOpen);
        FlyingPanel::Options optionsInvest;
        optionsInvest.bMouse = true;
        optionsInvest.layer = FlyingPanel::Layer::Window;
        optionsInvest.viewsNew = viewAll & ~viewLost;
        optionsInvest.omOldInOther = ofInvestment;
        if (c_bFlightInvest) {
            optionsInvest.ppart = AddPart("investments", "Investments", HudPart::Corner::Both);
            AddFlightBox(valuesInvest, "First investments", GetCockpitInvestBox);
        }
        AddActions(optionsInvest, InvestPanel::GetActionNames());
        m_ppanelInvest = AddPanel("investments", "flying/investments.lua", "ShowOldInvestments", valuesInvest, optionsInvest);

        // Score needs the bottom of Investments in this frame.
        if (c_bFlightTeam) {
            m_ppartInvest = optionsInvest.ppart;
            if (m_ppartInvest) {
                m_ppartInvest->AddBoxTo(valuesScores);
                m_ppartInvest->AddModeTo(valuesScores);
            }
            optionsScores.ppart = AddPart("scores", "Score", HudPart::Corner::Both);
            AddFlightBox(valuesScores, "First scores", GetScoreBox);
            if (c_bFlightMapBox) {
                AddFlightBox(valuesScores, "First map", GetSectorBox);
                valuesScores["Map plot minimum"] = Expose<float>(m_pfMapPlotMinimum);
            }
            valuesScores["Score in hangar"] = Expose<float>(m_pfScoreInHangar);
            m_ppartScores = optionsScores.ppart;
            addScores();
        }

        FlyingPanel::Values valuesTeams = valuesLeft;
        ppartMap->AddBoxTo(valuesTeams);
        if (m_ppartInvest)
            m_ppartInvest->AddBoxTo(valuesTeams);
        if (m_ppartScores) {
            m_ppartScores->AddBoxTo(valuesTeams);
            m_ppartScores->AddModeTo(valuesTeams);
        }
        m_pteams->AddTo(valuesTeams);
        valuesTeams["Teams small"] = Expose<bool>(m_pbTeamsSmall);
        valuesTeams["Map open"] = Expose<bool>(m_pbMapOpen);
        FlyingPanel::Options optionsTeams = optionsInvest;
        optionsTeams.ppart = nullptr;
        if (c_bFlightTeam) {
            optionsTeams.ppart = AddPart("teams", "Team", HudPart::Corner::Both);
            AddFlightBox(valuesTeams, "First teams", GetCockpitTeamBox);
            AddFlightBox(valuesTeams, "First short team", GetCockpitShortTeamBox);
        }
        optionsTeams.viewsNew = viewAll;    // a player who waits for a ship can still look who is there
        optionsTeams.omOldInOther = ofTeam | ofExpandedTeam;
        optionsTeams.actions.clear();
        AddActions(optionsTeams, TeamsPanel::GetActionNames());
        m_ppanelTeams = AddPanel("teams", "flying/teams.lua", "ShowOldTeams", valuesTeams, optionsTeams);

        auto addMapBox = [this](FlyingPanel::Values& values) {
            if (c_bFlightMapBox) {
                AddFlightBox(values, "First map", GetSectorBox);
                values["Map plot minimum"] = Expose<float>(m_pfMapPlotMinimum);
            }
        };
        FlyingPanel::Values valuesMap;
        m_pmap->AddTo(valuesMap);
        addMapBox(valuesMap);
        valuesMap["Location"] = Expose<ZString>(m_pstrLocation);
        FlyingPanel::Options optionsMap;
        optionsMap.bMouse = true;
        optionsMap.stylePart = HudStylePart::Map;
        optionsMap.viewsNew = viewAll & ~viewLost;      // it starts from the sector of our ship
        optionsMap.omOldInOther = ofSectorPane | ofInvestment | ofTeleportPane | ofMapInNewBase;    // SectorMapFlags in dialog.mdl
        optionsMap.ppart = ppartMap;
        m_ppanelMap = AddPanel("map", "flying/map.lua", "ShowOldMap", valuesMap, optionsMap);

        FlyingPanel::Values valuesCommandMap;
        m_commandMap.pmap->AddTo(valuesCommandMap);
        addMapBox(valuesCommandMap);
        FlyingPanel::Options optionsCommandMap;
        optionsCommandMap.bMouse = true;
        optionsCommandMap.stylePart = HudStylePart::Map;
        optionsCommandMap.viewsNew = viewCommand;
        optionsCommandMap.bOldInOther = false;
        optionsCommandMap.pboolInMenu = m_commandMap.pbHas;
        optionsCommandMap.ppart = ppartMap;
        m_commandMap.ppanel = AddPanel("command map", "flying/command_map.lua", nullptr, valuesCommandMap, optionsCommandMap);

        FlyingPanel::Values valuesFlightMap;
        m_flightMap.pmap->AddTo(valuesFlightMap);
        addMapBox(valuesFlightMap);
        FlyingPanel::Options optionsFlightMap = optionsCommandMap;
        optionsFlightMap.viewsNew = optionsMap.viewsNew;
        optionsFlightMap.pboolInMenu = m_flightMap.pbHas;
        ppartMap->AddModeTo(valuesFlightMap);
        m_flightMap.ppanel = AddPanel("flight map", "flying/flight_map.lua", nullptr, valuesFlightMap, optionsFlightMap);

        FlyingPanel::Values valuesLarge;
        m_plarge->AddTo(valuesLarge);
        valuesLarge["Large map low"] = Expose<bool>(m_pbLargeLow);
        FlyingPanel::Options optionsLarge;
        optionsLarge.bMouse = true;
        optionsLarge.layer = FlyingPanel::Layer::LargeMap;
        optionsLarge.bInAnyHangar = true;
        optionsLarge.viewsNew = viewAll & ~(viewLaunch | viewLost);
        optionsLarge.bOldInOther = false;
        optionsLarge.pboolInMenu = m_pbLargeOpen;   // its script doesn't run while it is closed
        m_ppanelLarge = AddPanel("large map", "flying/large_map.lua", nullptr, valuesLarge, optionsLarge);

        FlyingPanel::Values valuesLocation = valuesCorner;
        valuesLocation["Location"] = Expose<ZString>(m_pstrLocation);
        FlyingPanel::Options optionsLocation;
        optionsLocation.viewsNew = viewAll & ~viewLost;
        optionsLocation.bOldInOther = false;    // the old hangar has another one
        m_ppanelLocation = AddPanel("location", "flying/location.lua", "ShowOldLocation", valuesLocation, optionsLocation);
        if (c_bPodLayout)
            AddPodFrame();

        // The last ones, because the parts have to say first where they are. Each has its own, so that it lies as high as its part.
        for (const auto& ppart : m_parts) {
            FlyingPanel::Values valuesBar;
            ppart->AddHandlesTo(valuesBar);
            valuesBar["Bar of"] = TypeExposer<std::string>::Create(ppart->GetName());
            FlyingPanel::Options optionsBar;
            optionsBar.bMouse = true;
            optionsBar.ppartOfBar = ppart;
            if (m_windowPairs.count(ppart))
                optionsBar.layer = FlyingPanel::Layer::Window;
            if (ppart == ppartNews)
                optionsBar.pboolBarInFront = m_pbNewsInFront;   // or the corner would be under a vote as wide as the part
            optionsBar.bOldInOther = false;
            optionsBar.pboolInMenu = m_pbPointer;
            optionsBar.keepNamesOff = PanelAreas::Keep::EachPart;   // the bar and the corner are far from each other
            const TRef<FlyingPanel> ppanel = AddPanel(ppart->GetName() + " bar", "flying/handles.lua", nullptr, valuesBar, optionsBar);
            if (!m_ppanelFirstBar)
                m_ppanelFirstBar = ppanel;
        }
    }

    Image* GetImage() override
    {
        return m_pimage;
    }

    Image* GetTopImage() override
    {
        return m_pimageTop;
    }

    Image* GetFrontImage() override
    {
        return m_pimageFront;
    }

    Image* GetMouseImage() override
    {
        return m_pgroupMouse;
    }

    void SetOverlayFlags(OverlayMask om) override
    {
        const PanelView view = GetView(om);
        if (view == viewOther) {
            m_view = view;
            if (c_bFlightTeam) {
                ReadFlightBoxes();
                if (GetWindow()->IsShowingLiveBase()) {
                    SetIfChanged<bool>(m_pbInCommand, true);
                    SetIfChanged<bool>(m_pbInBase, true);
                }
            }
            if (m_ppanelEye)
                HideEye();
            PickAll(GetWindow()->IsModernHUD(), om);
        }
    }

    void Update(Time now, OverlayMask om, const FlyingValues& values) override
    {
        WriteCost(now);

        // In any view, so that a player who comes back sees the newest line
        if (m_bChatPaged && Time::Now() - m_timeChatPaged > c_secondsPaged) {
            m_bChatPaged = false;
            m_pchat->ShowNewest();
        }

        const bool bModern = GetWindow()->IsModernHUD();
        SetIfChanged<bool>(m_commandMap.pbHas, GetWindow()->IsLiveBaseMapInCommand());
        SetIfChanged<bool>(m_flightMap.pbHas, GetWindow()->IsLiveBaseMapInFlight());
        m_view = GetView(om);
        if (c_bFlightStatus) {
            const bool status = UseFlightStatus(bModern, m_view == viewFlight,
                GetWindow()->GetPartStyle(HudStylePart::Center) == hudRaveen, m_pboolCenterInMenu->GetValue());
            if (m_pboolStatus->GetValue() != status)
                m_pboolStatus->SetValue(status);
        }
        // Read this view's switches before the panels make room for one another.
        ReadParts(bModern);
        ReadFlightBoxes();
        ReadLargeMap();
        if (m_ppanelEye && (!bModern || m_view == viewOther))
            HideEye();
        if (bModern && m_view != viewOther) {
            ReadLook(values);
            ReadTarget(values);
            ReadMessages(values);
            ReadWaitingRoom();
            ReadOrders(values);
            ReadState(values);
            if (c_bPodLayout)
                ReadPod();
            if (m_view != viewCommandInBase && m_view != viewLost) {
                ReadCenter(values);
                ReadWeapons(om, values);
            }
            if (m_view & viewCommand) {
                ReadShip(values);
                ReadBar(values);
            }
            ReadChat();
            if (m_view != viewLost) {
                ReadMap();
                if (m_ppanelMap->OffIn(m_view)) {
                    SetIfChanged<bool>(m_pbMapOpen, false);
                    SetIfChanged<bool>(m_pbCommandMapOpen, false);
                }
            }
            ReadLocation(values);
            ReadScores(now, om);
            ReadSidePanels();
            ReadPlaces();
            ReadSurroundings(values);
        }
        else if (bModern) {
            if (GetWindow()->IsShowingLiveBase()) {
                // The scores go over the Launch button there, as over the order buttons in the command view
                SetIfChanged<bool>(m_pbInCommand, true);
                SetIfChanged<bool>(m_pbInBase, true);
                ReadScores(now, om);
            }
            PreloadNext();
        }

        if (PickAll(bModern, om) && !m_bTiming) {
            m_bTiming = true;
            m_timeCostStart = now;
        }
    }

    bool PageChat(bool bUp) override
    {
        if (!m_ppanelChat->ShowsNew())
            return false;
        if (bUp || m_bChatPaged) {      // otherwise the newest line shows already
            m_bChatPaged = true;
            m_timeChatPaged = Time::Now();
            ReadChat();
            m_pchat->Page(bUp);
        }
        return true;
    }

    bool HasOpenList() override { return m_ppanelBar->ShowsNew() && m_pbWingsOpen->GetValue(); }
    void CloseList() override { SetIfChanged<bool>(m_pbWingsOpen, false); }

    bool GetPointerPlace(const char* szPart, PointerPlace& place) override
    {
        return std::any_of(m_panels.begin(), m_panels.end(), [&](const TRef<FlyingPanel>& ppanel) { return ppanel->GetPointerPlace(szPart, place); });
    }
};

TRef<FlyingPanels> FlyingPanels::Create(UiEngine& uiEngine)
{
    return new FlyingPanelsImpl(uiEngine);
}
