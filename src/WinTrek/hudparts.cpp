#include "pch.h"
#include "scriptvalue.h"
#include "valuetransform.h"
#include "hudparts.h"
#include <hudrows.h>
#include "largemap.h"
#include "flighttarget.h"
#include "flightmapbox.h"
#include "flightlists.h"

namespace {
    // Counts how often everything was put back, so that the parts on the screen read their places again
    int g_version = 0;
    HudCardHost* g_phost = nullptr;
    std::vector<HudPart*> g_parts;
    unsigned g_boxId = 0;

    // The parts and screens that are always known. PutAllBack also reaches the ones that don't exist at the moment
    const char* const c_vszParts[] = { "chat", "map", "weapons", "cargo", "target", "news", "tips" };
    const char* const c_vszScreens[c_cHudScreens] = { "Flight", "Command", "Hangar" };

    std::string GetPartKey(std::string strName)
    {
        for (char& ch : strName) {
            if (ch == ' ')
                ch = '_';
        }
        return strName;
    }

    std::string GetSetting(const std::string& strPart, int screen)
    {
        return std::string("HudPlace") + c_vszScreens[screen] + "_" + strPart;
    }

    bool HasSeparateSizes(const std::string& key)
    {
        return (c_bFlightChatBox && key == "news")
            || (c_bFlightTarget && (key == "target" || key == "tips"))
            || (c_bFlightMapBox && key == "map")
            || (c_bFlightLists && (key == "weapons" || key == "cargo"));
    }

    bool HasSizeMarker(const std::string& key, HudScreen screen)
    {
        return HasSeparateSizes(key) || (c_bFlightChatBox && key == "chat" && screen == HudScreen::Flight);
    }

    std::vector<std::string> GetParts()
    {
        std::vector<std::string> parts(std::begin(c_vszParts), std::end(c_vszParts));
        std::istringstream names(GetConfiguration()->GetStringValue("HudPlaces_names", ""));
        for (std::string name; names >> name;) {
            if (std::find(parts.begin(), parts.end(), name) == parts.end())
                parts.push_back(name);
        }
        return parts;
    }

    // The names of the parts of a screen from the bottom to the top. It is kept beside their places
    std::vector<std::string>& GetOrderOf(HudScreen screen)
    {
        static struct { int version = -1; std::vector<std::string> names; } s_orders[c_cHudScreens];
        auto& order = s_orders[(int)screen];
        if (order.version != g_version) {
            order.version = g_version;
            order.names = ReadHudOrder(GetConfiguration()->GetStringValue(GetSetting("order", (int)screen), ""), GetParts());
        }
        return order.names;
    }

    void RememberPart(const std::string& name)
    {
        if (std::find(std::begin(c_vszParts), std::end(c_vszParts), name) != std::end(c_vszParts))
            return;
        std::string names = GetConfiguration()->GetStringValue("HudPlaces_names", "");
        std::istringstream words(names);
        for (std::string word; words >> word;) {
            if (word == name)
                return;
        }
        // A new part starts below the others, also in an order already in use.
        for (int screen = 0; screen < c_cHudScreens; ++screen) {
            auto& order = GetOrderOf((HudScreen)screen);
            order.insert(order.begin(), name);
        }
        GetConfiguration()->SetStringValue("HudPlaces_names", names.empty() ? name : names + " " + name);
    }

    struct MiddleSize
    {
        const char* szSetting;
        int percentMin, percentMax;
        TRef<SimpleModifiableValue<float>> pf;
    };

    MiddleSize& GetMiddle(HudMiddle part)
    {
        static MiddleSize s_vsizes[] = {
            { "HudSizeRoundBars", c_hudBarsMin, c_hudBarsMax },
            { "HudSizeAimingMark", c_hudAimMin, c_hudAimMax },
        };
        MiddleSize& size = s_vsizes[(int)part];
        if (!size.pf) {
            const int percent = GetConfiguration()->GetIntValue(size.szSetting, 100);
            size.pf = new SimpleModifiableValue<float>(std::min(std::max(percent, size.percentMin), size.percentMax) / 100.0f);
        }
        return size;
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// HudPart
//
//////////////////////////////////////////////////////////////////////////////

HudCardHost::HudCardHost(std::function<void(HudPart*)> fn) : fnOpen(fn)
{
    g_phost = this;
}

HudCardHost::~HudCardHost()
{
    if (g_phost == this)
        g_phost = nullptr;
}

HudPart::HudPart(const char* szName, const char* szTitle, HudScreen screen, Corner corner) :
    m_strName(szName),
    m_strKey(GetPartKey(szName)),
    m_strTitle(szTitle),
    m_corner(corner),
    m_screen(screen),
    m_pfMode(new SimpleModifiableValue<float>(0.0f)),
    m_pfX(new SimpleModifiableValue<float>(0.0f)),
    m_pfY(new SimpleModifiableValue<float>(0.0f)),
    m_pfHeldX(new SimpleModifiableValue<float>(0.0f)),
    m_pfHeldY(new SimpleModifiableValue<float>(0.0f)),
    m_pfSize(new SimpleModifiableValue<float>(1.0f)),
    m_pfHigh(new SimpleModifiableValue<float>(1.0f)),
    m_pfOldSize(new SimpleModifiableValue<float>(0.0f)),
    m_pfSolid(new SimpleModifiableValue<float>(0.0f)),
    m_pbLoose(new SimpleModifiableValue<bool>(false)),
    m_pbPointer(new SimpleModifiableValue<bool>(false)),
    m_pbShown(new SimpleModifiableValue<bool>(false)),
    m_pfFade(new SimpleModifiableValue<float>(1.0f)),
    m_pbOff(new SimpleModifiableValue<bool>(false)),
    m_pfBoxX(new SimpleModifiableValue<float>(0.0f)),
    m_pfBoxY(new SimpleModifiableValue<float>(0.0f)),
    m_pfBoxWidth(new SimpleModifiableValue<float>(0.0f)),
    m_pfBoxHeight(new SimpleModifiableValue<float>(0.0f))
{
    RememberPart(m_strKey);
    Load();
    if (c_bPartCard || c_bHudOnOff)
        g_parts.push_back(this);
}

HudPart::~HudPart()
{
    if (c_bPartCard || c_bHudOnOff)
        g_parts.erase(std::find(g_parts.begin(), g_parts.end(), this));
}

bool HudPart::InView() const
{
    const auto view = GetWindow()->GetViewMode();
    return m_screen == HudScreen::Hangar ? view == TrekWindow::vmHangar :
        m_screen == HudScreen::Command ? view == TrekWindow::vmCommand : view == TrekWindow::vmCombat;
}

bool HudPart::CanAdjust() const
{
    return c_bPartCard && (InView() || (m_strName == "large map" && IsLargeMapOpen()))
        && !m_bOlder && m_drag == Drag::None && IsThere();
}

std::vector<TRef<HudPart>> HudPart::CardParts(bool includeEmpty)
{
    std::vector<TRef<HudPart>> parts;
    for (HudPart* ppart : g_parts)
        if (ppart->CanAdjust() || (includeEmpty && ppart->InView() && !ppart->m_bOlder && ppart->CardBoxId()))
            parts.push_back(ppart);
    return parts;
}

std::vector<TRef<HudPart>> HudPart::ScreenParts(HudScreen screen)
{
    std::vector<TRef<HudPart>> parts;
    for (HudPart* ppart : g_parts)
        if (ppart->m_screen == screen)
            parts.push_back(ppart);
    return parts;
}

std::vector<TRef<HudPart>> HudPart::ViewParts()
{
    switch (GetWindow()->GetViewMode()) {
        case TrekWindow::vmCombat:  return ScreenParts(HudScreen::Flight);
        case TrekWindow::vmCommand: return ScreenParts(HudScreen::Command);
        case TrekWindow::vmHangar:  return ScreenParts(HudScreen::Hangar);
        default: return {};
    }
}

void HudPart::OpenCard()
{
    if (g_phost && CanAdjust() && GetWindow()->GetPopupContainer()->IsEmpty() && (!IsLargeMapOpen() || m_strName == "large map"))
        g_phost->fnOpen(this);
}

CardBox HudPart::PartBox() const
{
    if (!CanAdjust())
        return {};
    const Rect rect = ReadBox();
    return { rect.XMin(), rect.YMin(), rect.XSize(), rect.YSize() };
}

bool HudPart::IsPartOff(const std::string& key, HudScreen screen)
{
    return HasPlace(key, (int)screen) && GetConfiguration()->GetIntValue(OffKey(GetSetting(key, (int)screen)), 0) != 0;
}

void HudPart::SetPartOff(const std::string& key, HudScreen screen, bool off)
{
    if (!HasPlace(key, (int)screen))
        return;
    RememberPart(key);
    GetConfiguration()->SetIntValue(OffKey(GetSetting(key, (int)screen)), off ? 1 : 0);
    for (HudPart* part : g_parts)
        if (part->m_strKey == key && (part->m_screen == screen || key == "eye"))
            SetIfChanged<bool>(part->m_pbOff, off);
}

void HudPart::SetOff(bool off)
{
    SetPartOff(m_strKey, m_strKey == "eye" ? HudScreen::Flight : m_screen, off);
}

int HudPart::CardPercent() const
{
    return (int)floorf(m_place.size * 100 + 0.5f);
}

void HudPart::SetCardPercent(int percent)
{
    if (CanAdjust())
        WantSize(percent, percent);
}

WantedSize HudPart::KeptSize() const
{
    if (m_wanted.wide)
        return m_wanted;
    const int high = (int)floorf(m_place.high * 100 + 0.5f);
    return { CardPercent(), HasHeight() ? high : CardPercent() };
}

void HudPart::ClearWanted()
{
    if (m_wanted.wide) {
        m_wanted = {};
        GetConfiguration()->SetStringValue(GetSetting(m_strKey, (int)m_screen) + "_want", "");
    }
}

void HudPart::WantSize(int wide, int high)
{
    if (!ValidMineSize(wide) || !ValidMineSize(high))
        return;
    if (!CanAdjust()) {
        m_wanted = { wide, HasHeight() ? high : wide };
        GetConfiguration()->SetStringValue(GetSetting(m_strKey, (int)m_screen) + "_want", WriteWantedSize(m_wanted));
        return;
    }
    ClearWanted();
    if (!m_place.bMoved) {
        const Rect rect = ReadBox();
        const Point room = GetRoom();
        m_place.x = GetHudShare(rect.XMin(), room.X(), rect.XSize());
        m_place.y = GetHudShare(rect.YMin(), room.Y(), rect.YSize());
        m_place.bMoved = true;
    }
    m_place.size = wide / 100.0f;
    if (m_corner == Corner::Both)
        m_place.high = high / 100.0f;
    m_bOldSize = false;
    BringToTop();
    GetConfiguration()->SetStringValue(GetSetting("order", (int)m_screen), GetHudOrderText(GetOrderOf(m_screen)));
    Keep();
}

void HudPart::FlipPin()
{
    m_place.bPinned = !m_place.bPinned;
    Keep();
}

void HudPart::SetFade(bool bFade)
{
    if (!c_bCardFade || m_bFade == bFade)
        return;
    m_bFade = bFade;
    m_awaySince = {};
    GetConfiguration()->SetIntValue(GetSetting(m_strKey, (int)m_screen) + "_fade", bFade ? 1 : 0);
}

void HudPart::PutBack()
{
    ClearWanted();
    SetFade(false);
    m_place = HudPlace();
    m_bOldSize = false;
    Keep();
}

float HudPart::Read(Number* pnumber)
{
    pnumber->Update();
    return pnumber->GetValue();
}

Rect HudPart::ReadBox() const
{
    const float x = Read(m_pbox->px);
    const float y = Read(m_pbox->py);
    return Rect(x, y, x + Read(m_pbox->pwidth), y + Read(m_pbox->pheight));
}

// The size of the window, as Screen.GetResolution gives it to a script
Point HudPart::GetRoom()
{
    const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
    return Point((float)size.X(), (float)size.Y());
}

void HudPart::KeepPlace(bool swap)
{
    const std::string setting = GetSetting(m_strKey, (int)m_screen);
    const std::string key = KeptPlaceKey((int)m_screen, m_strKey, false);
    if (key.empty())
        return;
    auto keep = [swap](const std::string& name, const std::string& before) {
        const std::string now = GetConfiguration()->GetStringValue(name, "");
        if (swap)
            GetConfiguration()->SetStringValue(name, GetConfiguration()->GetStringValue(before, ""));
        GetConfiguration()->SetStringValue(before, now);
    };
    keep(setting, key);
    keep(setting + "_new", KeptPlaceKey((int)m_screen, m_strKey, true));
    // Closed parts may still be waiting for their new size.
    keep(setting + "_want", key + "_want");
    if (swap)
        Load();
}

void HudPart::Load()
{
    m_version = g_version;
    const std::string setting = GetSetting(m_strKey, (int)m_screen);
    const std::string text = GetConfiguration()->GetStringValue(setting, "");
    m_place = ReadHudPlaceText(text);
    // The eye in the ship window follows the cockpit switch.
    SetIfChanged<bool>(m_pbOff, IsPartOff(m_strKey, m_strKey == "eye" ? HudScreen::Flight : m_screen));
    m_wanted = {};
    if (c_bHudMine && c_bPartCard)
        ReadWantedSize(GetConfiguration()->GetStringValue(setting + "_want", ""), m_wanted);
    m_bFade = c_bCardFade && GetConfiguration()->GetIntValue(setting + "_fade", 0) != 0;
    m_awaySince = {};
    m_bOldSize = HasSizeMarker(m_strKey, m_screen) && m_place.bMoved && GetConfiguration()->GetStringValue(setting + "_new", "") != "1";
    if (m_bOldSize && HasSeparateSizes(m_strKey)) {
        std::istringstream numbers(text);
        int value, count = 0;
        while (numbers >> value)
            ++count;
        m_place.high = GetKeptHeight(m_place.size, m_place.high, count == 5, m_bOldSize);
    }
    m_drag = Drag::None;
    Show();
}

void HudPart::Show()
{
    SetIfChanged<float>(m_pfX, m_place.x);
    SetIfChanged<float>(m_pfY, m_place.y);
    SetIfChanged<float>(m_pfSize, m_bOlder ? 1.0f : m_place.size);
    SetIfChanged<float>(m_pfHigh, m_bOlder ? 1.0f : m_place.high);
    SetIfChanged<float>(m_pfOldSize, m_bOldSize ? 1.0f : 0.0f);
    SetIfChanged<bool>(m_pbLoose, IsLoose());
    SetIfChanged<float>(m_pfMode, m_place.bMoved && !m_bOlder ? 1.0f : 0.0f);
}

HudPart::BoxRef HudPart::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Part off"] = Expose<bool>(m_pbOff);
    map["Part name"] = TypeExposer<std::string>::Create(m_strName);
    map["Part mode"] = Expose<float>(m_pfMode);
    map["Part x"] = Expose<float>(m_pfX);
    map["Part y"] = Expose<float>(m_pfY);
    map["Part held x"] = Expose<float>(m_pfHeldX);
    map["Part held y"] = Expose<float>(m_pfHeldY);
    map["Part size"] = Expose<float>(m_pfSize);
    map["Part high"] = Expose<float>(m_pfHigh);
    if (HasSizeMarker(m_strKey, m_screen))
        map["Part old size"] = Expose<float>(m_pfOldSize);
    if (m_corner == Corner::All)
        map["Part scale"] = Expose<float>(m_pfSize);
    else if (HasSeparateSizes(m_strKey)) {
        // Old sizes scale the whole drawing. Don't apply them a second time to the box.
        TRef<Number> one = new Number(1.0f);
        TRef<Number> scale = NumberTransform::Add(one, NumberTransform::Multiply(m_pfOldSize, NumberTransform::Subtract(m_pfSize, one)));
        map["Part scale"] = TypeExposer<TRef<Number>>::Create(scale);
        map["Part size"] = TypeExposer<TRef<Number>>::Create(NumberTransform::Divide(m_pfSize, scale));
        map["Part high"] = TypeExposer<TRef<Number>>::Create(NumberTransform::Divide(m_pfHigh, scale));
    }
    map["Part solid"] = Expose<float>(m_pfSolid);
    map["Part loose"] = Expose<bool>(m_pbLoose);
    map["Part pointer"] = Expose<bool>(m_pbPointer);

    const BoxRef pbox = std::make_shared<Box>();
    typedef std::function<void(sol::this_state, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>, TRef<Number>)> BoxFunction;
    map["Part box"] = TypeExposer<BoxFunction>::Create(BoxFunction(
        [pbox](sol::this_state state, TRef<Number> px, TRef<Number> py, TRef<Number> pwidth, TRef<Number> pheight, TRef<Number> pshown, TRef<Number> pline, TRef<Number> pend) {
            if (!px || !py || !pwidth || !pheight || !pshown || !pline || !pend)
                throw std::runtime_error("Part box needs a place, a size, whether it shows, the height of a line and where the messages start");
            *pbox = { px, py, pwidth, pheight, pshown, pline, pend, ++g_boxId };
            // not if another script gave a new one since, as after a change of colors
            AtScriptClose(state, [pbox, px]() {
                if ((Number*)pbox->px == (Number*)px)
                    *pbox = Box();
            });
        }
    ));
    return pbox;
}

void HudPart::AddModeTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map[m_strName + " bar mode"] = Expose<float>(m_pfMode);
}

// Each value starts with the name of the part, because one script can have those of several
void HudPart::AddBoxTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    const std::string strStart = m_strName + " bar ";
    map[strStart + "x"] = Expose<float>(m_pfBoxX);
    map[strStart + "y"] = Expose<float>(m_pfBoxY);
    map[strStart + "width"] = Expose<float>(m_pfBoxWidth);
    map[strStart + "height"] = Expose<float>(m_pfBoxHeight);
}

void HudPart::AddHandlesTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    const std::string strStart = m_strName + " bar ";
    AddBoxTo(map);
    map[strStart + "title"] = TypeExposer<std::string>::Create(m_strTitle);
    map[strStart + "shown"] = Expose<bool>(m_pbShown);
    if (c_bCardFade)
        map[strStart + "fade"] = Expose<float>(m_pfFade);
    map[strStart + "loose"] = Expose<bool>(m_pbLoose);

    TRef<HudPart> pthis = this;
    auto fnAdd = [&map, &strStart](const char* szName, std::function<void(const Point&)> fn) {
        map[strStart + szName] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([fn](Point point) {
            fn(point);
            return true;
        }));
    };
    fnAdd("press", [pthis](const Point&) { pthis->Press(Drag::Bar); });
    fnAdd("corner press", [pthis](const Point&) { pthis->Press(Drag::Corner); });
    fnAdd("drag", [pthis](const Point& point) { pthis->Move(point); });
    fnAdd("release", [pthis](const Point&) { pthis->m_bLetGo = true; });
    map[strStart + "pin"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
        pthis->FlipPin();
        return true;
    }));
    if (c_bHudGear && m_fnGear) {
        map[strStart + "gear"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fn = m_fnGear]() {
            fn();
            return true;
        }));
    }
    else if (c_bPartCard) {
        map[strStart + "gear"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
            if (pthis->m_pbShown->GetValue() && pthis->CanAdjust())
                pthis->m_pendingCard = pthis->CardBoxId();
            return true;
        }));
    }
}

void HudPart::SetScreen(HudScreen screen)
{
    if (screen == m_screen)
        return;
    EndDrag();
    m_pendingCard = 0;
    m_screen = screen;
    Load();
}

void HudPart::SetOlder(bool bOlder)
{
    if (bOlder == m_bOlder)
        return;
    EndDrag();
    m_pendingCard = 0;
    m_bOlder = bOlder;
    Show();
}

void HudPart::SetPointer(bool bCanShow)
{
    if (m_version != g_version)
        Load();
    // The pointer hides after a while when it rests, but not the bar that it holds. A menu opens over them all, and so does the large map.
    const bool bHeld = m_drag != Drag::None && !m_bLetGo;
    SetIfChanged<bool>(m_pbPointer, bCanShow && GetWindow()->IsCursorWanted() && (bHeld || EngineWindow::IsCursorShown())
        && GetWindow()->GetPopupContainer()->IsEmpty() && (!IsLargeMapOpen() || m_strName == "large map"));
}

void HudPart::Press(Drag drag)
{
    EndDrag();      // if the release never came
    m_bLetGo = false;
    if (m_place.bPinned || !IsThere())
        return;
    m_drag = drag;
    m_bMoved = false;
    m_pointDrag = Point(0, 0);
    m_rectPress = ReadBox();
    m_sizePress = m_pfSize->GetValue();
    m_highPress = m_pfHigh->GetValue();
    m_cLinesPress = GetWindow()->GetChatLines();
}

// The distance since the last time
void HudPart::Move(const Point& point)
{
    if (m_drag == Drag::None || (point.X() == 0 && point.Y() == 0))
        return;
    m_pointDrag = m_pointDrag + point;
    const Point room = GetRoom();
    const float width = m_rectPress.XSize();
    const float height = m_rectPress.YSize();
    float x = m_rectPress.XMin();
    float y = m_rectPress.YMin();

    if (m_drag == Drag::Bar) {
        x = KeepHudInside(x + m_pointDrag.X(), room.X(), width);
        y = KeepHudInside(y + m_pointDrag.Y(), room.Y(), height);
    }
    else if (m_corner == Corner::All)
        SetIfChanged<float>(m_pfSize, GetHudSize(m_sizePress, width, height, m_pointDrag.X(), m_pointDrag.Y(), room.X() - x, room.Y() - y));
    else {
        if (m_bOldSize && HasSeparateSizes(m_strKey)) {
            m_bOldSize = false;
            SetIfChanged<float>(m_pfOldSize, 0.0f);
        }
        SetIfChanged<float>(m_pfSize, GetHudWidth(m_sizePress, width, m_pointDrag.X(), room.X() - x));
        if (m_corner == Corner::Both)
            SetIfChanged<float>(m_pfHigh, GetHudHeight(m_highPress, height, m_pointDrag.Y(), room.Y() - y));
        else {
            const int cLines = GetHudLines(m_cLinesPress, height, m_pointDrag.Y(), Read(m_pbox->pline), room.Y() - y);
            if (cLines != GetWindow()->GetChatLines())
                GetWindow()->ShowChatLines(cLines, false);
        }
    }
    if (!m_bMoved)
        BringToTop();
    SetIfChanged<float>(m_pfHeldX, x);
    SetIfChanged<float>(m_pfHeldY, y);
    SetIfChanged<float>(m_pfMode, 2.0f);
    m_bMoved = true;
}

void HudPart::BringToTop()
{
    std::vector<std::string>& order = GetOrderOf(m_screen);
    const auto found = std::find(order.begin(), order.end(), m_strKey);
    if (found != order.end())
        std::rotate(found, found + 1, order.end());
}

int HudPart::GetOrder() const
{
    if (m_pfMode->GetValue() < 0.5f)
        return 0;
    const std::vector<std::string>& order = GetOrderOf(m_screen);
    return 1 + (int)(std::find(order.begin(), order.end(), m_strKey) - order.begin());
}

bool HudPart::Covers(const std::vector<NameArea>& areas) const
{
    const float touch = 2;      // two that only touch each other lie side by side
    const float x = m_pfBoxX->GetValue();
    const float y = m_pfBoxY->GetValue();
    const NameArea box = { x + touch, y + touch, x + m_pfBoxWidth->GetValue() - touch, y + m_pfBoxHeight->GetValue() - touch };
    if (box.xMin >= box.xMax || box.yMin >= box.yMax)
        return false;
    return std::any_of(areas.begin(), areas.end(), [&box](const NameArea& area) {
        return box.xMin < area.xMax && area.xMin < box.xMax && box.yMin < area.yMax && area.yMin < box.yMax;
    });
}

bool HudPart::HidesFromMouse(const Point& point, const std::vector<NameArea>& drawn) const
{
    const float x = point.X();
    const float y = GetRoom().Y() - point.Y();
    return m_pfSolid->GetValue() > 0.5f && GetWindow()->IsCursorWanted() && std::any_of(drawn.begin(), drawn.end(), [x, y](const NameArea& area) {
        return x >= area.xMin && x < area.xMax && y >= area.yMin && y < area.yMax;
    });
}

void HudPart::Keep()
{
    const std::string setting = GetSetting(m_strKey, (int)m_screen);
    std::string text = GetHudPlaceText(m_place);
    if (HasSizeMarker(m_strKey, m_screen) && m_place.bMoved) {
        if (HasSeparateSizes(m_strKey) && m_place.high == 1.0f && m_place.size != 1.0f)
            text += " 1000";
        if (!m_bOldSize)
            GetConfiguration()->SetStringValue(setting + "_new", "1");
    }
    GetConfiguration()->SetStringValue(setting, text);
    Show();
}

bool HudPart::IsThere() const
{
    return !IsOff() && m_pbox && m_pbox->px && Read(m_pbox->pshown) > 0.5f;
}

void HudPart::EndDrag()
{
    // a press that went nowhere leaves everything as it was
    if (m_drag != Drag::None && m_bMoved && m_pbox && m_pbox->px) {
        const Rect rect = ReadBox();
        const Point room = GetRoom();
        m_place.bMoved = true;
        m_place.x = GetHudShare(rect.XMin(), room.X(), rect.XSize());
        m_place.y = GetHudShare(rect.YMin(), room.Y(), rect.YSize());
        m_place.size = m_pfSize->GetValue();
        m_place.high = m_pfHigh->GetValue();
        if (m_drag == Drag::Corner) {
            ClearWanted();
            // A script can stop shrinking before the corner does.
            if (m_rectPress.XSize() > 0)
                m_place.size = std::max(m_place.size, std::min(c_hudSizeMax, m_sizePress * rect.XSize() / m_rectPress.XSize()));
            if (HasHeight() && m_rectPress.YSize() > 0)
                m_place.high = std::max(m_place.high, std::min(c_hudSizeMax, m_highPress * rect.YSize() / m_rectPress.YSize()));
        }
        GetConfiguration()->SetStringValue(GetSetting("order", (int)m_screen), GetHudOrderText(GetOrderOf(m_screen)));
        if (m_drag == Drag::Corner && m_corner == Corner::Lines)
            GetWindow()->ShowChatLines(GetWindow()->GetChatLines(), true);
        Keep();
    }
    m_drag = Drag::None;
}

void HudPart::Update(const BoxRef& pbox)
{
    const unsigned pending = m_pendingCard;
    m_pendingCard = 0;
    const bool bOpen = pending && pbox == m_pbox && pending == CardBoxId() &&
        CanOpenHudCard(m_pbShown->GetValue(), m_bOlder, m_drag != Drag::None,
            !GetWindow()->GetPopupContainer()->IsEmpty() || (IsLargeMapOpen() && m_strName != "large map"));
    if (pbox != m_pbox)
        EndDrag();      // with the box that the mouse held
    m_pbox = pbox;
    const bool bThere = IsThere();
    const bool bShown = bThere && m_pbPointer->GetValue();
    if (m_bLetGo || !bShown)
        EndDrag();
    m_bLetGo = false;

    if (m_wanted.wide && CanAdjust())
        WantSize(m_wanted.wide, m_wanted.high);

    Rect rect = bThere ? ReadBox() : Rect(0, 0, 0, 0);
    if (bThere && m_corner == Corner::All && m_place.bMoved && m_drag == Drag::None) {
        // What the player chose stays in the settings, and comes back with a window that has the room for it
        const Point room = GetRoom();
        const bool bNewRoom = room.X() != m_room.X() || room.Y() != m_room.Y();
        m_room = room;
        if (bNewRoom && m_pfSize->GetValue() != m_place.size) {
            m_pfSize->SetValue(m_place.size);
            rect = ReadBox();
        }
        const float size = GetHudSizeThatFits(m_pfSize->GetValue(), rect.XSize(), rect.YSize(), room.X(), room.Y());
        if (size < m_pfSize->GetValue()) {
            m_pfSize->SetValue(size);
            rect = ReadBox();
        }
    }
    if (bThere && m_corner == Corner::Both && m_drag == Drag::None) {
        const Point room = GetRoom();
        if (room.X() != m_room.X() || room.Y() != m_room.Y()) {
            m_room = room;
            SetIfChanged<float>(m_pfSize, m_place.size);
            SetIfChanged<float>(m_pfHigh, m_place.high);
            rect = ReadBox();
        }
        // Fit each side on its own. The other side counts as one pixel in one pixel of room.
        const float size = GetHudSizeThatFits(m_pfSize->GetValue(), rect.XSize(), 1, room.X(), 1);
        const float high = GetHudSizeThatFits(m_pfHigh->GetValue(), 1, rect.YSize(), 1, room.Y());
        if (size < m_pfSize->GetValue() || high < m_pfHigh->GetValue()) {
            SetIfChanged<float>(m_pfSize, size);
            SetIfChanged<float>(m_pfHigh, high);
            rect = ReadBox();
        }
    }
    SetIfChanged<float>(m_pfBoxX, rect.XMin());
    SetIfChanged<float>(m_pfBoxY, rect.YMin());
    SetIfChanged<float>(m_pfBoxWidth, rect.XSize());
    SetIfChanged<float>(m_pfBoxHeight, rect.YSize());
    float alpha = 1.0f;
    if (c_bCardFade) {
        using Clock = std::chrono::steady_clock;
        const bool held = m_drag != Drag::None;
        bool nearPart = false;
        if (m_bFade && bShown && !held && rect.XSize() > 0 && rect.YSize() > 0) {
            const Point room = GetRoom();
            const Point mouse = GetWindow()->GetMousePosition();
            const float y = room.Y() - mouse.Y();
            const float scale = std::max(1.0f, std::min(room.X() / 1920, room.Y() / 1080));
            // The bar of a narrow part can reach farther left at the right edge.
            const float width = std::max(rect.XSize(), 200 * scale);
            const float left = std::max(0.0f, std::min(rect.XMin(), room.X() - width));
            nearPart = NearHudPart(mouse.X(), y, rect.XMin(), rect.YMin(), rect.XSize(), rect.YSize(), scale)
                || NearHudPart(mouse.X(), y, left, rect.YMin(), width, rect.YSize(), scale);
        }
        int awayMs = 0;
        if (!m_bFade || !bShown || held || nearPart)
            m_awaySince = {};
        else {
            const auto now = Clock::now();
            if (m_awaySince == Clock::time_point())
                m_awaySince = now;
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_awaySince);
            awayMs = (int)std::min(elapsed, std::chrono::milliseconds(c_cardFadeMs)).count();
        }
        alpha = HudHandleAlpha(m_pbPointer->GetValue(), nearPart, held, m_bFade, awayMs);
        SetIfChanged<float>(m_pfFade, alpha);
    }
    SetIfChanged<bool>(m_pbShown, bShown && alpha > 0);
    if (bOpen && bShown)
        OpenCard();
}

float HudPart::GetEnd() const
{
    return IsThere() ? Read(m_pbox->pend) : 0.0f;
}

void HudPart::PutAllBack()
{
    std::vector<std::string> parts = GetParts();
    parts.push_back("order");
    for (const std::string& strPart : parts) {
        for (int screen = 0; screen < c_cHudScreens; ++screen) {
            const std::string strSetting = GetSetting(strPart, screen);
            if (IsPartOff(strPart, (HudScreen)screen))
                SetPartOff(strPart, (HudScreen)screen, false);
            if (strPart != "order" && !GetConfiguration()->GetStringValue(strSetting + "_want", "").empty())
                GetConfiguration()->SetStringValue(strSetting + "_want", "");
            if (c_bCardFade && strPart != "order" && GetConfiguration()->GetIntValue(strSetting + "_fade", 0) != 0)
                GetConfiguration()->SetIntValue(strSetting + "_fade", 0);
            if (!GetConfiguration()->GetStringValue(strSetting, "").empty())
                GetConfiguration()->SetStringValue(strSetting, "");
            if (HasSizeMarker(strPart, (HudScreen)screen) && !GetConfiguration()->GetStringValue(strSetting + "_new", "").empty())
                GetConfiguration()->SetStringValue(strSetting + "_new", "");
        }
    }
    GetWindow()->ShowChatLines(c_cChatLinesStart, true);
    SetHudMiddleSize(HudMiddle::RoundBars, 1.0f);
    SetHudMiddleSize(HudMiddle::AimingMark, 1.0f);
    ++g_version;
}

//////////////////////////////////////////////////////////////////////////////
//
// The sizes of what stays in the middle
//
//////////////////////////////////////////////////////////////////////////////

float GetHudMiddleSize(HudMiddle part)
{
    return GetMiddle(part).pf->GetValue();
}

SimpleModifiableValue<float>* GetHudMiddleSizeValue(HudMiddle part)
{
    return GetMiddle(part).pf;
}

void SetHudMiddleSize(HudMiddle part, float size)
{
    MiddleSize& middle = GetMiddle(part);
    if (middle.pf->GetValue() == size)
        return;
    GetConfiguration()->SetIntValue(middle.szSetting, (int)floorf(size * 100.0f + 0.5f));
    middle.pf->SetValue(size);
}

GameOption MakeHudSizeOption(HudMiddle part, const char* szSection, const char* szName, const char* szDescription)
{
    const MiddleSize& middle = GetMiddle(part);
    const int percentMin = middle.percentMin, percentMax = middle.percentMax;
    auto fnPercent = [part]() { return (int)floorf(GetHudMiddleSize(part) * 100.0f + 0.5f); };
    GameOption option = MakeSlider(szSection, szName, szDescription,
        [=]() { return GetHudSlider(fnPercent(), percentMin, percentMax); },
        [=](float value) { SetHudMiddleSize(part, GetHudPercent(value, percentMin, percentMax) / 100.0f); });
    option.fnText = [fnPercent]() { return std::to_string(fnPercent()) + "%"; };
    return option;
}
