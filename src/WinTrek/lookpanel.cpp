#include "pch.h"
#include "gamecontrols.h"
#include "scriptvalue.h"
#include "lookpanel.h"
#include "livesnap.h"
#include "flightlists.h"
#include "viewhold.h"
#include "viewpictures.h"
#include "viewscan.h"
#include "sectorsight.h"

static std::weak_ptr<HudPart::Box> s_pboxLive;
static TRef<SimpleModifiableValue<bool>> s_pbScanZones;
static TRef<SimpleModifiableValue<bool>> s_pbScanShadows;

static const char* const c_vszLookNumbers[] = {
    "Sector large", "Sector button width", "Sector button height",
    "Look view", "Look edge", "Look warning", "Look title height",
    "Look first x", "Look first y", "Look first width", "Look first height",
    "Look frame x", "Look frame y", "Look frame width", "Look frame height",
    "Look second x", "Look second y", "Look second width", "Look second height",
    "Look large x", "Look large y", "Look large width", "Look large height",
    "Look fly x", "Look fly y", "Look fly width", "Look fly height", "Look edge size",
    "Look row x", "Look row y", "Look row width", "Look row height",
    "Look show x", "Look show y", "Look show width", "Look show height",
    "Look scan x", "Look scan y", "Look scan width", "Look scan height",
    "Look shadow x", "Look shadow y", "Look shadow width", "Look shadow height",
};
static const char* const c_vszLookGauges[] = { "Gauges x", "Gauges y", "Gauges scale" };
static const char* const c_vszLookPlaces[] = { "Corner taken", "Corner left", "Top taken", "Row taken", "Row warning", "Live taken" };
static const char* const c_vszLookTexts[] = { "Look title", "Look sector", "Look map", "Look line", "Look way back", "Look hint", "Look keys", "Look hold" };

static ZString GetKeyText(const std::string& strText, int command)
{
    const std::string strKey = GetPlayerKeyName(command);
    const size_t at = strText.find("%s");
    return at == std::string::npos ? ZString(strText.c_str())
        : ZString((strText.substr(0, at) + (strKey.empty() ? "a key from Controls" : strKey) + strText.substr(at + 2)).c_str());
}

LookPanel::LookPanel() :
    m_pbLooking(new SimpleModifiableValue<bool>(false)),
    m_pbGauges(new SimpleModifiableValue<bool>(false))
{
    if (c_bLiveFrame)
        m_ppartLive = new HudPart("live_ship", "Your ship, live", HudScreen::Command, HudPart::Corner::All);
    if (c_bViewScan && !s_pbScanZones) {
        s_pbScanZones = new SimpleModifiableValue<bool>(ShowsScanZones());
        s_pbScanShadows = new SimpleModifiableValue<bool>(ShowsScanShadows());
    }
    for (const char* szName : c_vszLookNumbers)
        if ((c_bLiveFrame || strncmp(szName, "Look first ", 11) != 0) && (c_bSmallSize || strncmp(szName, "Sector ", 7) != 0))
            m_numbers[szName] = new SimpleModifiableValue<float>(0.0f);
    for (const char* szName : c_vszLookGauges)
        m_numbers[szName] = new SimpleModifiableValue<float>(0.0f);
    for (const char* szName : c_vszLookPlaces)
        m_numbers[szName] = new SimpleModifiableValue<float>(0.0f);
    for (const char* szName : c_vszLookTexts)
        m_texts[szName] = new SimpleModifiableValue<ZString>("");
}

std::shared_ptr<Exposer> LookPanel::CreateButton(ShipViewClick click)
{
    return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, click]() {
        m_bClick = true;
        m_click = click;
        return true;
    }));
}

Image* LookPanel::ForLiveMap(Image* shipControls)
{
    if (!c_bSmallSize)
        return shipControls;
    if (!m_pwrapControls) {
        m_pshipControls = shipControls;
        m_psectorPick = CreateSectorPick();
        m_pwrapControls = new WrapImage(shipControls);
        if (m_info.bSectorLarge)
            m_pwrapControls->SetImage(m_psectorPick);
    }
    return m_pwrapControls;
}

struct SectorTitle
{
    TRef<Number> end;
    unsigned id = 0, tapId = 0;
    SectorTap down;
    Point moved = Point(0, 0);

    bool Inside(const LookPanelInfo& info, const Point& point)
    {
        // The script gives its points with down as larger, like the frame
        const ViewArea& frame = info.layout.frame;
        return end && point.X() >= frame.left && point.X() < end->GetValue()
            && point.Y() >= frame.top && point.Y() < frame.top + info.layout.title;
    }

    void Cancel()
    {
        down = {};
        LookPanelInfo info;
        GetWindow()->GetLookPanelInfo(info);
        if (info.tap)
            info.tap({});
    }

    void Press(Point point)
    {
        LookPanelInfo info;
        GetWindow()->GetLookPanelInfo(info);
        if (!info.tap || !Inside(info, point) || GetWindow()->IsPullReady()) {
            Cancel();
            return;
        }
        down = { SectorPart::Title, info.sector->GetObjectID(), point.X(), point.Y(), Time::Now().clock() };
        tapId = info.tapId;
        moved = Point(0, 0);
    }

    void Drag(Point delta)
    {
        if (down.part != SectorPart::Title)
            return;
        moved = moved + delta;
        if (moved.X() * moved.X() + moved.Y() * moved.Y() >= c_pullStart * c_pullStart)
            Cancel();
    }

    void Release(Point point)
    {
        if (down.part != SectorPart::Title)
            return;
        LookPanelInfo info;
        GetWindow()->GetLookPanelInfo(info);
        const float dx = point.X() - down.x, dy = point.Y() - down.y;
        const SectorTap tap = down;
        down = {};
        if (info.tap)
            info.tap(info.tapId == tapId && info.sector->GetObjectID() == tap.sector && Inside(info, point)
                && dx * dx + dy * dy < c_pullStart * c_pullStart ? tap : SectorTap{});
    }
};

void LookPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& values)
{
    if (m_ppartLive) {
        m_pboxLive = m_ppartLive->AddTo(values);
        values.erase("Part scale");
        m_ppartLive->AddHandlesTo(values);
        s_pboxLive = m_pboxLive;
        if (c_bLiveSnap) {
            m_snap = std::make_shared<LiveSnap>();
            typedef std::function<void(sol::this_state, TRef<Number>)> MovingFunction;
            values["Live moving"] = TypeExposer<MovingFunction>::Create(MovingFunction(
                [snap = m_snap, raw = m_pboxLive, part = m_ppartLive](sol::this_state state, TRef<Number> mode) {
                    if (!mode || !raw->id)
                        return;
                    snap->mode = mode;
                    snap->id = raw->id;
                    snap->size = part->GetWidthFactor();
                    snap->resized = false;
                    AtScriptClose(state, [snap, part, id = raw->id]() {
                        // The same mode can belong to a newer script after a color change.
                        if (snap->box->id == id) {
                            if (part->CardBoxId() == id)
                                part->Update(nullptr);
                            *snap->box = HudPart::Box();
                        }
                        if (snap->id == id) {
                            snap->mode = nullptr;
                            snap->id = 0;
                        }
                    });
                }
            ));
        }
    }
    for (const char* szName : c_vszLookNumbers)
        if (m_numbers.count(szName))
            values[szName] = Expose<float>(m_numbers[szName]);
    for (const char* szName : c_vszLookTexts)
        values[szName] = Expose<ZString>(m_texts[szName]);
    if (c_bSmallSize) {
        std::weak_ptr<bool> displayed = m_sectorLarge;
        values["Press sector size"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([displayed]() {
            if (auto large = displayed.lock()) {
                LookPanelInfo info;
                GetWindow()->GetLookPanelInfo(info);
                if (info.requestSize && info.bSectorLarge == *large)
                    info.requestSize(*large ? SizeRequest::Shrink : SizeRequest::Open);
            }
            return true;
        }));
    }
    if (c_bSectorTaps) {
        auto title = std::make_shared<SectorTitle>();
        auto bind = [&values, title](const char* name, void (SectorTitle::*fn)(Point)) {
            values[name] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([title, fn](Point point) {
                ((*title).*fn)(point);
                return true;
            }));
        };
        bind("Sector title down", &SectorTitle::Press);
        bind("Sector title drag", &SectorTitle::Drag);
        bind("Sector title up", &SectorTitle::Release);
        values["Sector title cancel"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([title]() {
            title->Cancel();
            return true;
        }));
        typedef std::function<void(sol::this_state, TRef<Number>)> EndFunction;
        values["Sector title end"] = TypeExposer<EndFunction>::Create(EndFunction(
            [title](sol::this_state state, TRef<Number> end) {
                title->end = end;
                title->down = {};
                const unsigned id = ++title->id;
                AtScriptClose(state, [title, id]() {
                    if (title->id == id) {
                        title->end = nullptr;
                        title->down = {};
                    }
                });
            }
        ));
    }
    values["Press look close"] = CreateButton(ShipViewClick::Close);
    values["Press look bars"] = CreateButton(ShipViewClick::Bars);
    if (c_bViewScan) {
        values["Scan zones"] = Expose<bool>(s_pbScanZones);
        values["Scan shadows"] = Expose<bool>(s_pbScanShadows);
        values["Press scan zones"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([]() {
            ToggleScanZones();
            return true;
        }));
        values["Press scan shadows"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([]() {
            ToggleScanShadows();
            return true;
        }));
    }
    if (c_bViewButtons) {
        for (int slot = 0; slot < c_cShipViews; ++slot) {
            const std::string number = std::to_string(slot);
            values["View name " + number] = Expose<ZString>(new SimpleModifiableValue<ZString>(ViewButtonName(slot)));
            values["View id " + number] = Expose<float>(new SimpleModifiableValue<float>((float)ViewAtButton(slot)));
            values["Press view " + number] = CreateButton((ShipViewClick)((int)ShipViewClick::PickMap + slot));
        }
    }
}

void LookPanel::AddGaugesTo(std::map<std::string, std::shared_ptr<Exposer>>& values)
{
    for (const char* szName : c_vszLookGauges)
        values[szName] = Expose<float>(m_numbers[szName]);
}

void LookPanel::AddPlacesTo(std::map<std::string, std::shared_ptr<Exposer>>& values)
{
    for (const char* szName : c_vszLookPlaces)
        values[szName] = Expose<float>(m_numbers[szName]);
}

void LookPanel::SetArea(const std::string& strName, const ViewArea& area)
{
    SetIfChanged<float>(m_numbers[strName + " x"], area.left);
    SetIfChanged<float>(m_numbers[strName + " y"], area.top);
    SetIfChanged<float>(m_numbers[strName + " width"], area.Width());
    SetIfChanged<float>(m_numbers[strName + " height"], area.Height());
}

const LookPanelInfo& LookPanel::Read()
{
    LookPanelInfo info;
    GetWindow()->GetLookPanelInfo(info);
    const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
    auto setBox = [this](const char* name, FlightBox box) {
        SetArea(name, { (float)box.x, (float)box.y, (float)(box.x + box.width), (float)(box.y + box.height) });
    };
    if (c_bLiveFrame)
        setBox("Look first", FirstLiveBox(size.X(), size.Y()));
    setBox("Look row", ViewButtonRow(size.X(), size.Y()));
    setBox("Look fly", FlyPrompt(size.X(), size.Y()));
    const int edge = FitFlightBox({ 0, 0, 5, 5 }, size.X(), size.Y()).width;
    SetIfChanged<float>(m_numbers["Look edge size"], c_bViewClick ? (float)std::max(1, edge) : 0.0f);
    if (c_bViewScan) {
        SetIfChanged<bool>(s_pbScanZones, ShowsScanZones());
        SetIfChanged<bool>(s_pbScanShadows, ShowsScanShadows());
        const int view = info.bLooking && info.bViews ? info.view : c_cShipViews;
        setBox("Look show", GetShowRow(view, size.X(), size.Y()));
        setBox("Look scan", GetScanButton(view, size.X(), size.Y()));
        setBox("Look shadow", GetShadowButton(view, size.X(), size.Y()));
    }
    if (c_bSmallSize) {
        const FlightBox button = SectorButton(size.X(), size.Y(), info.bSectorLarge);
        SetIfChanged<float>(m_numbers["Sector large"], info.bSectorLarge ? 1.0f : 0.0f);
        SetIfChanged<float>(m_numbers["Sector button width"], (float)button.width);
        SetIfChanged<float>(m_numbers["Sector button height"], (float)button.height);
        *m_sectorLarge = info.bSectorLarge;
        if (m_pwrapControls && info.bSectorLarge != m_info.bSectorLarge)
            m_pwrapControls->SetImage(info.bSectorLarge ? m_psectorPick : m_pshipControls);
    }
    // What the row with the views and the live ship window leave for the other parts. The player can move that window anywhere
    float rowEnd = 0, warningTop = 0, liveEnd = 0;
    if (info.bLooking && info.bViews) {
        const auto addRow = [&rowEnd](const FlightBox& box) { rowEnd = std::max(rowEnd, box.height > 0 ? float(box.y + box.height) : 0.0f); };
        const FlightBox row = ViewButtonRow(size.X(), size.Y());
        addRow(row);
        if (c_bViewScan)
            addRow(GetShowRow(info.view, size.X(), size.Y()));
        if (info.view == shipViewSideBySide)
            addRow(FlyPrompt(size.X(), size.Y()));
        warningTop = std::round(85.0f * row.height / 34);
        const ViewArea& frame = info.layout.frame;
        if (c_bLiveFrame && info.view == shipViewWindow)
            liveEnd = GetLiveShipTaken(frame.left, frame.top, frame.right, frame.bottom, (int)size.X(), (int)size.Y());
    }
    SetIfChanged<float>(m_numbers["Row taken"], rowEnd);
    SetIfChanged<float>(m_numbers["Row warning"], warningTop);
    SetIfChanged<float>(m_numbers["Live taken"], liveEnd);

    if (info == m_info)
        return m_info;
    if (c_bViewPictures && info.bViews != m_info.bViews)
        m_szHint = NULL;
    m_info = info;
    const ShipViewLayout& layout = m_info.layout;
    const bool bSwapped = m_info.bLooking && m_info.view == shipViewSwapped;
    SetIfChanged<bool>(m_pbLooking, m_info.bLooking);
    const bool hold = c_bViewHold && c_bViewClick && m_info.bLooking && m_info.bViews && HasSecondPicture(m_info.view);
    SetIfChanged<ZString>(m_texts["Look hold"], hold ? ZString("Hold left Alt to point") : ZString());
    SetIfChanged<bool>(m_pbGauges, m_info.bLooking && layout.gauges > 0.0f && !layout.second.IsEmpty());
    const ViewArea corner = m_info.bSectorLarge ? SectorLayout(size.X(), size.Y(), false).frame : layout.frame;
    SetIfChanged<float>(m_numbers["Corner taken"], bSwapped ? corner.bottom : 0.0f);
    SetIfChanged<float>(m_numbers["Corner left"], bSwapped ? corner.left : 0.0f);

    // Over a picture of the ship, the first warning is in the title. The bars have none
    const bool bLine = m_info.bLooking
        && (m_info.warning == ShipWarning::Hit || (m_info.warning == ShipWarning::Seen && m_info.view == shipViewBars));
    SetIfChanged<float>(m_numbers["Top taken"], bLine ? 1.0f : 0.0f);
    if (!m_info.bLooking) {
        m_szHint = NULL;    // the player can have given it another key when the next look begins
        return m_info;
    }

    SetIfChanged<float>(m_numbers["Look view"], m_info.bViews ? (float)m_info.view : (float)c_cShipViews);
    SetIfChanged<float>(m_numbers["Look edge"], (float)m_info.edge);
    SetIfChanged<float>(m_numbers["Look warning"], (float)(int)m_info.warning);
    SetIfChanged<float>(m_numbers["Look title height"], layout.title);
    SetArea("Look frame", layout.frame);
    SetArea("Look second", layout.second);
    SetArea("Look large", layout.large);
    SetIfChanged<float>(m_numbers["Gauges x"], floorf((layout.second.left + layout.second.right) / 2.0f));
    SetIfChanged<float>(m_numbers["Gauges y"], floorf((layout.second.top + layout.second.bottom) / 2.0f));
    SetIfChanged<float>(m_numbers["Gauges scale"], layout.gauges);

    SetIfChanged<ZString>(m_texts["Look title"], ZString(GetWarningTitle(m_info.warning).c_str()));
    SetIfChanged<ZString>(m_texts["Look sector"], m_info.strShipSector);
    SetIfChanged<ZString>(m_texts["Look map"], m_info.strMapSector);
    SetIfChanged<ZString>(m_texts["Look line"], bLine ? ZString(GetWarningLine(m_info.warning, (PCC)m_info.strShipSector).c_str()) : ZString());
    if (m_szHint != m_info.szHint) {
        m_szHint = m_info.szHint;
        SetIfChanged<ZString>(m_texts["Look hint"], GetKeyText(m_szHint, TK_LookHandOver));
        SetIfChanged<ZString>(m_texts["Look way back"], GetKeyText("%s takes you back", TK_ConModeCommand));
        ZString keys = m_info.bViews ? GetKeyText("%s: next view of your ship", TK_NextShipView) : ZString();
        if (c_bViewPictures && m_info.bViews)
            keys += "   Hold Menu for views";
        SetIfChanged<ZString>(m_texts["Look keys"], keys);
    }
    return m_info;
}

static FlightBox ReadLiveBox(const HudPart::BoxRef& box)
{
    if (!box || !box->pshown || !box->px || !box->py || !box->pwidth || !box->pheight)
        return {};
    box->pshown->Update();
    if (!(box->pshown->GetValue() > 0.5f))
        return {};

    FlightBox result;
    auto pixel = [](Number* number, int& value) {
        number->Update();
        const double rounded = std::round((double)number->GetValue());
        if (!std::isfinite(rounded) || rounded < INT_MIN || rounded > INT_MAX)
            return false;
        value = (int)rounded;
        return true;
    };
    if (!pixel(box->px, result.x) || !pixel(box->py, result.y)
        || !pixel(box->pwidth, result.width) || !pixel(box->pheight, result.height)
        || result.width <= 0 || result.height <= 0)
        return {};
    return result;
}

void LookPanel::UpdateLive(bool shown)
{
    if (!m_ppartLive)
        return;
    m_ppartLive->SetPointer(shown);
    if (!m_snap || !m_snap->mode || m_snap->id != m_pboxLive->id) {
        s_pboxLive = m_pboxLive;
        m_ppartLive->Update(shown ? m_pboxLive : nullptr);
        if (m_snap)
            *m_snap->box = HudPart::Box();
        return;
    }

    LiveSnap& snap = *m_snap;
    s_pboxLive = snap.box;
    const FlightBox raw = shown && !m_ppartLive->IsOff() ? ReadLiveBox(m_pboxLive) : FlightBox{};
    if (!raw.width) {
        // EndDrag reads the last good place before we let go of it.
        m_ppartLive->Update(nullptr);
        *snap.box = HudPart::Box();
        snap.size = m_ppartLive->GetWidthFactor();
        snap.resized = false;
        return;
    }

    snap.mode->Update();
    const bool moving = snap.mode->GetValue() == 2.0f;
    // A corner uses the same mode as the bar. Keep its anchor even if it returns to the old size.
    if (moving && m_ppartLive->GetWidthFactor() != snap.size)
        snap.resized = true;
    const WinPoint room = GetEngine()->GetResolutionSizeModifiable()->GetValue();
    const FlightBox box = SnapLiveBox(raw, room.X(), room.Y(), moving && !snap.resized && m_ppartLive->IsLoose());
    SetIfChanged<float>(snap.x, (float)box.x);
    SetIfChanged<float>(snap.y, (float)box.y);
    if (snap.box->id != m_pboxLive->id) {
        *snap.box = *m_pboxLive;
        snap.box->px = snap.x;
        snap.box->py = snap.y;
    }
    m_ppartLive->Update(snap.box);

    // Update can finish the drag on this sample.
    snap.mode->Update();
    if (snap.mode->GetValue() != 2.0f) {
        snap.size = m_ppartLive->GetWidthFactor();
        snap.resized = false;
    }
}

FlightBox LookPanel::LiveBox()
{
    return ReadLiveBox(s_pboxLive.lock());
}

bool LookPanel::TakeClick(ShipViewClick& click)
{
    if (!m_bClick)
        return false;
    m_bClick = false;
    click = m_click;
    return true;
}
