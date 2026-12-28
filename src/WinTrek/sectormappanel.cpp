#include "pch.h"
#include "console.h"
#include "gamecontrols.h"
#include "teamcolor.h"
#include "largemap.h"
#include "scriptvalue.h"
#include "sectormappanel.h"
#include "sectorpick.h"
#include "sectorsight.h"
#include "symbolpictures.h"
#include "teleportpane.h"
#include <baselook.h>
#include <chartdetails.h>
#include <mapclick.h>
#include <sectorbuttons.h>
#include <sectoricons.h>

//////////////////////////////////////////////////////////////////////////////
//
// SectorMapPanel
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // In the units of the design, like the shapes in sectormap.lua
    const float c_edgeX = 24.0f;            // keeps the sectors inside the map with all that is around them
    const float c_edgeTop = 20.0f;
    const float c_edgeBottom = 33.0f;
    const float c_disc = 10.5f;             // half the size of a sector
    const float c_ring = 15.5f;             // and of the ring around it
    const float c_order = 18.5f;            // and of the corners around that
    const float c_shown = 21.5f;            // and of the ring around the sector that the player looks at
    const float c_lookHere = 23.0f;         // and of the rings of a "look here" from a player and from the commander. Its arrows may touch a name
    const float c_lookHereCommander = 26.5f;
    const float c_badge = 23.0f;            // how far the warning mark goes to the left and up
    const float c_nameGap = 15.0f;          // from the middle of a sector to its name above or below
    const float c_nameEdge = 3.0f;          // beside a name
    const float c_shipsX = 18.0f;           // from the middle of a sector to its ships
    const float c_shipsPitch = 5.6f;
    const float c_linePitch = 6.0f;
    const float c_reach = 12.0f;            // how close the mouse has to be to a sector's ring or name
    const float c_maxNameWidth = 110.0f;
    const float c_lineWidth = 1.2f;

    // Without names, and with marks above and below the sectors. The script gives this map a smaller scale.
    const float c_smallEdge = 25.0f;
    const float c_smallReach = 21.0f;       // 15 pixels in a window of 1024x768, as on the old map

    const float c_maxStretch = 2.5f;        // makes room for the names where the map is much wider than high
    const int   c_maxShips = 7;             // as many as the old map shows

    template <typename T>
    TRef<SimpleModifiableValue<T>> NewValue(const T& value)
    {
        return new SimpleModifiableValue<T>(value);
    }

    float Whole(float f)
    {
        return floorf(f + 0.5f);
    }

    // Also while it flashes
    bool HasRing(const MapSector& sector)
    {
        return sector.bRing || sector.ripcord != RipcordMark::None;
    }

    // How far the marks around a sector go from its middle, without the warning
    float GetMarksReach(const MapSector& sector)
    {
        float reach = HasRing(sector) || sector.highlight != c_chNone ? c_ring : c_disc;
        if (sector.bOrder || sector.bQueuedOrder)
            reach = std::max(reach, c_order);
        if (sector.bShown)
            reach = std::max(reach, c_shown);
        if (sector.lookHere != LookHereKind::None)
            reach = std::max(reach, sector.lookHere == LookHereKind::Commander ? c_lookHereCommander : c_lookHere);
        return reach;
    }
}

bool MapSide::operator==(const MapSide& other) const
{
    return kind == other.kind && color == other.color;
}

bool SectorMapPanel::Link::operator==(const Link& other) const
{
    return iFrom == other.iFrom && iTo == other.iTo && size == other.size;
}

SectorMapPanel::SectorMapPanel(const SectorMapInfo& info, const Handler& fnHandler, bool bSmall) :
    m_fnHandler(fnHandler),
    m_bSmall(bSmall),
    m_plistSectors(new ContainerList({})),
    m_plistLinks(new ContainerList({})),
    m_pbModern(NewValue(info.bModern)),
    m_pbOpen(NewValue(info.bOpen)),
    m_pbClassicOpen(NewValue(info.bClassicOpen)),
    m_pbFlash(NewValue(info.bFlash)),
    m_pbNoteIsWarning(NewValue(info.bNoteIsWarning)),
    m_pbHasLarge(NewValue(info.bHasLarge)),
    m_pstrHint(NewValue(info.strHint)),
    m_pstrName(NewValue(info.strName)),
    m_pstrNote(NewValue(info.strNote)),
    m_pstrAssets(NewValue(info.strAssets)),
    m_pstrRocks(NewValue(info.strRocks)),
    m_pstrMore(NewValue(ZString())),
    m_pfMoreX(NewValue(0.0f)),
    m_pstrHelium(NewValue(info.strHelium)),
    m_pbCountsOpen(NewValue(true)),
    m_pbInSpace(NewValue(info.bInSpace)),
    m_pbGivingOrders(NewValue(false))
{
    m_iconsAssets.plist = new ContainerList({});
    m_iconsRocks.plist = new ContainerList({});
}

static int RingBaseAt(const SectorMapInfo& info, int idSector)
{
    for (const MapSector& sector : info.sectors)
        if (sector.id == idSector)
            return sector.idRingBase;
    return -1;
}

void SectorMapPanel::CancelPress()
{
    m_idPressed = -1;
    if (m_fnHandler)
        m_fnHandler(SectorMapAction::Cancel, -1, false);
}

void SectorMapPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Map modern"] = Expose<bool>(m_pbModern);
    map["Map open"] = Expose<bool>(m_pbOpen);
    map["Map classic open"] = Expose<bool>(m_pbClassicOpen);
    map["Map flash"] = Expose<bool>(m_pbFlash);
    map["Sharp sectors"] = TypeExposer<float>::Create(c_bSharpSectorIcons ? 1.0f : 0.0f);
    map["Map hint"] = Expose<ZString>(m_pstrHint);
    map["Map name"] = Expose<ZString>(m_pstrName);
    map["Map note"] = Expose<ZString>(m_pstrNote);
    map["Map note is warning"] = Expose<bool>(m_pbNoteIsWarning);
    map["Map assets"] = Expose<ZString>(m_pstrAssets);
    map["Map rocks"] = Expose<ZString>(m_pstrRocks);
    map["Map sectors"] = TypeExposer<TRef<ContainerList>>::Create(m_plistSectors);
    map["Map links"] = TypeExposer<TRef<ContainerList>>::Create(m_plistLinks);

    TRef<SectorMapPanel> pthis = this;

    // The script says where it draws the map, because only it knows how much room there is.
    typedef std::function<void(sol::this_state, int, TRef<PointValue>, TRef<FontValue>, TRef<Number>)> PlaceFunction;
    map["Map place"] = TypeExposer<PlaceFunction>::Create(PlaceFunction(
        [pthis](sol::this_state state, int iPlace, TRef<PointValue> psize, TRef<FontValue> pfont, TRef<Number> pscale) {
            if (iPlace < 0 || iPlace >= c_cPlaces || !psize || !pfont || !pscale)
                throw std::runtime_error("Map place needs its number, a size, a font and a scale");
            pthis->m_empty = EmptyClicks();
            pthis->m_bSectorsReady = false;
            pthis->m_rgplace[iPlace] = { psize, pfont, pscale };
            // not if another script gave a new one since, as after a change of colors
            AtScriptClose(state, [pthis, iPlace, psize]() {
                if ((PointValue*)pthis->m_rgplace[iPlace].psize == (PointValue*)psize) {
                    pthis->m_rgplace[iPlace] = Place();
                    pthis->m_empty = EmptyClicks();
                    pthis->m_bSectorsReady = false;
                    pthis->m_pbGivingOrders->SetValue(false);
                }
            });
        }
    ));

    // The mouse, in pixels from the top left corner of the map
    auto fnAdd = [&map](const char* szName, std::function<void(const Point&)> fn) {
        map[szName] = TypeExposer<TRef<TEvent<Point>::Sink>>::Create(new CallbackValueSink<Point>([fn](Point point) {
            fn(point);
            return true;
        }));
    };
    fnAdd("Map move", [pthis](const Point& point) {
        const int id = pthis->FindSector(point);
        if (pthis->m_info.bPaired && pthis->m_idPressed != -1 && (id != pthis->m_idPressed || !pthis->IsInside(point)))
            pthis->CancelPress();
        pthis->PointAt(id);
    });
    fnAdd("Map press", [pthis](const Point& point) {
        pthis->m_idPressed = pthis->FindSector(point);
        if (pthis->m_info.bPaired) {
            if (pthis->m_idPressed == -1 || !pthis->IsInside(point))
                pthis->CancelPress();
            else
                pthis->m_idPressedBase = RingBaseAt(pthis->m_info, pthis->m_idPressed);
        }
        if (c_bLargeChart && pthis->m_bSectorsReady && pthis->m_info.bNearNames && pthis->m_info.bOpen
            && pthis->m_pbInSpace->GetValue() && pthis->m_idPressed == -1 && pthis->IsInside(point))
            pthis->PressEmpty(point);
        else
            pthis->m_empty = EmptyClicks();
        pthis->m_bDragging = pthis->m_idPressed == -1 && pthis->m_view.CanDrag();
    });
    fnAdd("Map drag", [pthis](const Point& point) {
        pthis->m_empty = EmptyClicks();
        if (pthis->m_info.bPaired && pthis->m_idPressed != -1)
            pthis->CancelPress();
        if (!pthis->m_bDragging)
            return;
        // the map follows the mouse. Down is larger here, and smaller on the map
        const Point size = pthis->m_view.GetSize();
        const Point room = pthis->GetRoom();
        pthis->m_view.Drag(Point(-point.X() * size.X() / room.X(), point.Y() * size.Y() / room.Y()));
        pthis->Layout(true);
    });
    // The click comes with the release, so that the mouse is let go of before anything else happens.
    fnAdd("Map release", [pthis](const Point& point) {
        const int idPressed = pthis->m_idPressed;
        pthis->m_idPressed = -1;
        pthis->m_bDragging = false;
        if (pthis->m_empty.down)
            pthis->ReleaseEmpty(point);
        else if (idPressed == -1 || pthis->FindSector(point) != idPressed || (pthis->m_info.bPaired && !pthis->IsInside(point))) {
            if (pthis->m_info.bPaired)
                pthis->CancelPress();
        }
        else if (pthis->m_fnHandler) {
            SectorMapAction action = SectorMapAction::Choose;
            if (pthis->m_bSectorsReady && pthis->m_pbInSpace->GetValue())
                action = pthis->m_pbGivingOrders->GetValue() ? SectorMapAction::Orders : SectorMapAction::Look;
            pthis->m_fnHandler(action, idPressed, false);
        }
    });
    fnAdd("Map right press", [pthis](const Point& point) {
        pthis->m_empty = EmptyClicks();
        const int idSector = pthis->FindSector(point);
        if (idSector != -1 && pthis->m_fnHandler)
            pthis->m_fnHandler((GetKeyState(VK_CONTROL) & 0x8000) ? SectorMapAction::Mark : SectorMapAction::Pick, idSector, false);
    });
    map["Map leave"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
        pthis->m_empty = EmptyClicks();
        if (pthis->m_info.bPaired && pthis->m_idPressed != -1)
            pthis->CancelPress();
        pthis->m_idPointed = -1;
        if (pthis->m_fnHandler)
            pthis->m_fnHandler(SectorMapAction::Point, -1, false);
        return true;
    }));

    // The map gets its new size in the next frame, because Layout reads it again every time
    map["Map counts open"] = Expose<bool>(m_pbCountsOpen);
    map["Map toggle counts"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
        pthis->m_pbCountsOpen->SetValue(!pthis->m_pbCountsOpen->GetValue());
        return true;
    }));

    // The button in the corner, which menubase/map_button.lua draws
    map["Map has large"] = Expose<bool>(m_pbHasLarge);
    map["Map toggle large"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
        if (pthis->m_fnHandler)
            pthis->m_fnHandler(SectorMapAction::Large, -1, false);
        return true;
    }));

    if (c_bLargeChart)
        map["Chart title"] = map["Map toggle large"];

    if (c_bSectorButtons) {
        map["Sectors in space"] = Expose<bool>(m_pbInSpace);
        map["Sectors giving orders"] = Expose<bool>(m_pbGivingOrders);
        map["Sectors look"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
            pthis->m_pbGivingOrders->SetValue(false);
            return true;
        }));
        map["Sectors orders"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pthis]() {
            pthis->m_pbGivingOrders->SetValue(true);
            return true;
        }));
        typedef std::function<void()> ReadyFunction;
        map["Sectors ready"] = TypeExposer<ReadyFunction>::Create(ReadyFunction([pthis]() {
            pthis->m_bSectorsReady = true;
        }));
    }

    if (!m_bSmall)
        return;
    map["Map asset icons"] = TypeExposer<TRef<ContainerList>>::Create(m_iconsAssets.plist);
    map["Map more"] = Expose<ZString>(m_pstrMore);
    map["Map more x"] = Expose<float>(m_pfMoreX);
    map["Map helium"] = Expose<ZString>(m_pstrHelium);
    map["Map rock icons"] = TypeExposer<TRef<ContainerList>>::Create(m_iconsRocks.plist);

    // Its width, the font of the counts, the width of an icon, and the gaps before a count and before the next icon
    typedef std::function<void(sol::this_state, TRef<Number>, TRef<FontValue>, TRef<Number>, TRef<Number>, TRef<Number>)> RowFunction;
    map["Map row"] = TypeExposer<RowFunction>::Create(RowFunction(
        [pthis](sol::this_state state, TRef<Number> pwidth, TRef<FontValue> pfont, TRef<Number> picon, TRef<Number> pcountGap, TRef<Number> pgap) {
            if (!pwidth || !pfont || !picon || !pcountGap || !pgap)
                throw std::runtime_error("Map row needs a width, a font, the size of an icon and two gaps");
            pthis->m_row = { pwidth, pfont, picon, pcountGap, pgap };
            AtScriptClose(state, [pthis, pwidth]() {
                if ((Number*)pthis->m_row.pwidth == (Number*)pwidth)
                    pthis->m_row = Row();
            });
        }
    ));
}

bool SectorMapPanel::NearFirstPress(const Point& point) const
{
    const Point delta = point - m_empty.first;
    return SameChartSpot(delta.X(), delta.Y(), ::GetSystemMetrics(SM_CXDOUBLECLK), ::GetSystemMetrics(SM_CYDOUBLECLK));
}

void SectorMapPanel::PressEmpty(const Point& point)
{
    if (m_empty.down || !NearFirstPress(point))
        m_empty = EmptyClicks();
    m_empty.second = m_empty.clicks.Click(0, ::GetTickCount(), ::GetDoubleClickTime());
    if (!m_empty.second)
        m_empty.first = point;
    m_empty.down = true;
}

void SectorMapPanel::ReleaseEmpty(const Point& point)
{
    m_empty.down = false;
    if (!IsInside(point) || !NearFirstPress(point) || FindSector(point) != -1)
        m_empty = EmptyClicks();
    else if (m_empty.second) {
        m_empty = EmptyClicks();
        if (m_fnHandler && CanOpenLargeMap() && !IsLargeMapOpen())
            m_fnHandler(SectorMapAction::Large, -1, false);
    }
}

int SectorMapPanel::FindSector(const Point& point) const
{
    if (!m_bSmall) {
        std::vector<MapSectorSpot> spots;
        for (size_t i = 0; i < m_points.size() && i < m_info.sectors.size(); ++i) {
            if (!IsInside(m_points[i]))
                continue;
            const MapSector& sector = m_info.sectors[i];
            const std::vector<MapNameLook>& looks = m_nameArranger.GetLooks();
            const NameArea name = i < looks.size() ? looks[i].place : NameArea();
            spots.push_back({ sector.id, m_points[i].X(), m_points[i].Y(), (HasRing(sector) ? c_ring : c_disc) * m_scale,
                name.xMax > name.xMin, name.xMin, name.yMin, name.xMax, name.yMax });
        }
        return FindMapSector(spots, point.X(), point.Y(), c_reach * m_scale);
    }

    float distanceMin = c_smallReach * m_scale;
    int idFound = -1;
    for (size_t i = 0; i < m_points.size() && i < m_info.sectors.size(); ++i) {
        const float distance = (point - m_points[i]).Length();
        if (distance < distanceMin && IsInside(m_points[i])) {
            distanceMin = distance;
            idFound = m_info.sectors[i].id;
        }
    }
    return idFound;
}

void SectorMapPanel::PointAt(int idSector)
{
    // also while it stays between the sectors, because it can have come from outside the map
    if (idSector == m_idPointed && idSector != -1)
        return;
    m_idPointed = idSector;
    if (m_fnHandler)
        m_fnHandler(SectorMapAction::Point, idSector, idSector == -1 && m_view.CanDrag());
}

bool SectorMapPanel::IsInside(const Point& point) const
{
    return point.X() >= 0 && point.X() <= m_pointSize.X() && point.Y() >= 0 && point.Y() <= m_pointSize.Y();
}

Point SectorMapPanel::GetEdge() const
{
    return m_bSmall ? Point(c_smallEdge * m_scale, c_smallEdge * m_scale) : Point(c_edgeX * m_scale, c_edgeTop * m_scale);
}

Point SectorMapPanel::GetRoom() const
{
    const Point edge = GetEdge();
    return Point(
        std::max(1.0f, m_pointSize.X() - 2 * edge.X()),
        std::max(1.0f, m_pointSize.Y() - edge.Y() - (m_bSmall ? c_smallEdge : c_edgeBottom) * m_scale)
    );
}

std::vector<ZString> SectorMapPanel::ShortenNames() const
{
    std::vector<ZString> names;
    for (const MapSector& sector : m_info.sectors) {
        ZString strName = sector.strName;
        for (int length = strName.GetLength() - 1; !m_bSmall && length > 0 && m_pfont->GetTextExtent(strName).X() > c_maxNameWidth * m_scale; --length)
            strName = sector.strName.Left(length) + "...";
        names.push_back(strName);
    }
    return names;
}

void SectorMapPanel::FillSectors()
{
    m_items.clear();
    m_plistSectors->RemoveAll();
    for (size_t i = 0; i < m_info.sectors.size(); ++i) {
        Item item;
        item.pfX = NewValue(0.0f);
        item.pfY = NewValue(0.0f);
        item.pfOwner = NewValue(0.0f);
        item.pfSecondOwner = NewValue(0.0f);
        item.pfHere = NewValue(0.0f);
        item.pfOrder = NewValue(0.0f);
        item.pfHighlight = NewValue(0.0f);
        item.pfWarning = NewValue(0.0f);
        item.pfRipcord = NewValue(0.0f);
        item.pfLookHere = NewValue(0.0f);
        item.pfNameX = NewValue(0.0f);
        item.pfNameY = NewValue(0.0f);
        item.pfNameStrength = NewValue(0.0f);
        item.pbShow = NewValue(false);
        item.pbPointed = NewValue(false);
        item.pbRing = NewValue(false);
        item.pbShown = NewValue(false);
        item.pbQuestion = NewValue(false);
        item.pbWarning = NewValue(false);
        item.pbShowName = NewValue(false);

        std::map<std::string, std::shared_ptr<Exposer>> map;
        map["Name"] = StringExposer::CreateStatic(m_names[i]);
        map["Show"] = Expose<bool>(item.pbShow);
        map["X"] = Expose<float>(item.pfX);
        map["Y"] = Expose<float>(item.pfY);
        map["Show name"] = Expose<bool>(item.pbShowName);
        map["Name x"] = Expose<float>(item.pfNameX);
        map["Name y"] = Expose<float>(item.pfNameY);
        map["Name strength"] = Expose<float>(item.pfNameStrength);
        map["Owner"] = Expose<float>(item.pfOwner);
        map["Second owner"] = Expose<float>(item.pfSecondOwner);
        map["Here"] = Expose<float>(item.pfHere);
        map["Order"] = Expose<float>(item.pfOrder);
        map["Highlight"] = Expose<float>(item.pfHighlight);
        map["Look here"] = Expose<float>(item.pfLookHere);
        map["Pointed"] = Expose<bool>(item.pbPointed);
        map["Ring"] = Expose<bool>(item.pbRing);
        map["Shown"] = Expose<bool>(item.pbShown);
        map["Question"] = Expose<bool>(item.pbQuestion);
        map["Warning"] = Expose<bool>(item.pbWarning);
        map["Warning kind"] = Expose<float>(item.pfWarning);
        map["Ripcord"] = Expose<float>(item.pfRipcord);

        map["Side count"] = TypeExposer<float>::Create((float)m_info.sides.size());
        for (size_t iSide = 0; iSide < m_info.sides.size(); ++iSide) {
            const MapSide& side = m_info.sides[iSide];
            const std::string strSide = "Side " + std::to_string(iSide + 1) + " ";
            item.rgpfShips[iSide] = NewValue(0.0f);
            item.rgpfShipsY[iSide] = NewValue(0.0f);
            map[strSide + "ships"] = Expose<float>(item.rgpfShips[iSide]);
            map[strSide + "ships y"] = Expose<float>(item.rgpfShipsY[iSide]);
            map[strSide + "kind"] = TypeExposer<float>::Create((float)side.kind);
            map[strSide + "red"] = TypeExposer<float>::Create(side.color.R());
            map[strSide + "green"] = TypeExposer<float>::Create(side.color.G());
            map[strSide + "blue"] = TypeExposer<float>::Create(side.color.B());
        }
        m_items.push_back(item);
        m_plistSectors->InsertAtEnd(new UiObjectContainer(map));
    }
}

void SectorMapPanel::FillLinks()
{
    m_plistLinks->RemoveAll();
    for (Link& link : m_links) {
        link.pfX = NewValue(0.0f);
        link.pfY = NewValue(0.0f);

        std::map<std::string, std::shared_ptr<Exposer>> map;
        map["X"] = Expose<float>(link.pfX);
        map["Y"] = Expose<float>(link.pfY);
        // plain numbers, because a drawing reads its points only once
        map["Width"] = TypeExposer<float>::Create(link.size.X());
        map["Height"] = TypeExposer<float>::Create(fabsf(link.size.Y()));
        map["Falls"] = TypeExposer<bool>::Create(link.size.Y() > 0);
        map["Line width"] = TypeExposer<float>::Create(std::max(1.0f, c_lineWidth * m_scale));
        m_plistLinks->InsertAtEnd(new UiObjectContainer(map));
    }
}

// The rules are in src/Inc/mapnames.h
void SectorMapPanel::PlaceNames(bool bAtOnce)
{
    std::vector<MapNameSector> sectors;
    for (size_t i = 0; i < m_info.sectors.size(); ++i) {
        const MapSector& sector = m_info.sectors[i];
        const float x = m_points[i].X(), y = m_points[i].Y();
        const auto fnAround = [&](float reachLeftAndUp, float reach) {
            return NameArea{ x - reachLeftAndUp * m_scale, y - reachLeftAndUp * m_scale, x + reach * m_scale, y + reach * m_scale };
        };
        const float reach = GetMarksReach(sector), reachShown = std::max(reach, c_shown);

        int cLines = 0, cShips = 0;
        for (int c : sector.rgcShips) {
            cLines += c > 0;
            cShips = std::max(cShips, std::min(c, c_maxShips));
        }
        const float xShips = x + c_shipsX * m_scale;
        const float halfLines = 0.5f * c_linePitch * cLines * m_scale;
        sectors.push_back({ sector.id, x, y, IsInside(m_points[i]), ceilf(m_pfont->GetTextExtent(m_names[i]).X()), fnAround(c_disc, c_disc),
            fnAround(sector.bWarning ? std::max(reach, c_badge) : reach, reach),
            fnAround(sector.bWarning ? std::max(reachShown, c_badge) : reachShown, reachShown),
            { xShips, y - halfLines, xShips + c_shipsPitch * cShips * m_scale, y + halfLines } });
    }
    m_nameArranger.Place(sectors, m_info.links, m_info.iHere, m_info.iPointed, m_info.bNearNames,
        { floorf(m_pointSize.X()), m_pointSize.Y(), (float)m_pfont->GetHeight(), c_nameGap * m_scale, c_nameEdge * m_scale }, bAtOnce);
    ShowNames();
}

void SectorMapPanel::ShowNames()
{
    const std::vector<MapNameLook>& looks = m_nameArranger.GetLooks();
    for (size_t i = 0; i < looks.size() && i < m_items.size(); ++i) {
        const Item& item = m_items[i];
        SetIfChanged<float>(item.pfNameX, looks[i].x);
        SetIfChanged<float>(item.pfNameY, looks[i].y);
        SetIfChanged<float>(item.pfNameStrength, looks[i].strength);
        SetIfChanged<bool>(item.pbShowName, looks[i].strength > 0.0f);
    }
}

void SectorMapPanel::Layout(bool bChanged)
{
    const Place& place = m_rgplace[m_iPlace];
    if (!place.psize || !m_info.bOpen)
        return; // the script hasn't drawn it yet

    place.psize->Update();
    place.pfont->Update();
    place.pscale->Update();
    const Point pointSize = place.psize->GetValue();
    const float scale = place.pscale->GetValue();
    const TRef<IEngineFont> pfont = place.pfont->GetValue();
    const bool bNewScale = scale != m_scale || pfont != m_pfont;
    const bool bNewSize = !(pointSize == m_pointSize);
    if (!bChanged && !bNewScale && !bNewSize)
        return;
    m_pointSize = pointSize;
    m_scale = scale;
    m_pfont = pfont;

    // where the sectors are
    const Point edge = GetEdge();
    const Point room = GetRoom();
    std::vector<Point> points;
    for (const MapSector& sector : m_info.sectors)
        points.push_back(sector.point);
    m_view.Fit(points, room.X() / room.Y(), c_maxStretch);
    if (m_bSmall && bNewSize) {
        // a dragged map may have less to hide now
        m_view.Drag(Point(0, 0));
        m_view.Fit(points, room.X() / room.Y(), c_maxStretch);
    }

    m_points.clear();
    for (const Point& point : points) {
        const Point fraction = m_view.GetFraction(point);
        m_points.push_back(Point(
            Whole(edge.X() + fraction.X() * room.X()),
            Whole(edge.Y() + (1 - fraction.Y()) * room.Y())
        ));
    }

    // only make the images again if something about them changed that isn't a changeable value
    const std::vector<ZString> names = ShortenNames();
    if (bNewScale || m_bNewSides || !(names == m_names) || m_items.size() != names.size()) {
        m_names = names;
        FillSectors();
    }
    m_bNewSides = false;

    std::vector<Link> links;
    for (const auto& pair : m_info.links) {
        Link link;
        const bool bLeftFirst = m_points[pair.first].X() <= m_points[pair.second].X();
        link.iFrom = bLeftFirst ? pair.first : pair.second;
        link.iTo = bLeftFirst ? pair.second : pair.first;
        link.size = m_points[link.iTo] - m_points[link.iFrom];
        links.push_back(link);
    }
    if (bNewScale || !(links == m_links)) {
        m_links = links;
        FillLinks();
    }
    for (Link& link : m_links) {
        SetIfChanged<float>(link.pfX, m_points[link.iFrom].X());
        SetIfChanged<float>(link.pfY, std::min(m_points[link.iFrom].Y(), m_points[link.iTo].Y()));
    }

    // what the sectors look like
    for (size_t i = 0; i < m_items.size(); ++i) {
        const MapSector& sector = m_info.sectors[i];
        Item& item = m_items[i];
        SetIfChanged<float>(item.pfX, m_points[i].X());
        SetIfChanged<float>(item.pfY, m_points[i].Y());
        SetIfChanged<bool>(item.pbShow, IsInside(m_points[i]));
        SetIfChanged<float>(item.pfOwner, (float)(sector.iOwner + 1));
        SetIfChanged<float>(item.pfSecondOwner, (float)(sector.iSecondOwner + 1));
        SetIfChanged<float>(item.pfHere, (int)i != m_info.iHere ? 0.0f : sector.iOwner == -1 ? 1.0f : 2.0f);
        SetIfChanged<float>(item.pfOrder, sector.bOrder ? 1.0f : sector.bQueuedOrder ? 2.0f : 0.0f);
        SetIfChanged<float>(item.pfHighlight, (float)sector.highlight);
        SetIfChanged<bool>(item.pbPointed, (int)i == m_info.iPointed);
        SetIfChanged<bool>(item.pbRing, sector.bRing);
        SetIfChanged<bool>(item.pbShown, sector.bShown);
        SetIfChanged<bool>(item.pbQuestion, sector.bQuestion);
        SetIfChanged<bool>(item.pbWarning, sector.bWarning);
        SetIfChanged<float>(item.pfWarning, (float)sector.warning);
        SetIfChanged<float>(item.pfRipcord, (float)sector.ripcord);
        SetIfChanged<float>(item.pfLookHere, (float)sector.lookHere);

        int cLines = 0;
        for (size_t iSide = 0; iSide < m_info.sides.size(); ++iSide)
            cLines += sector.rgcShips[iSide] > 0;
        int iLine = 0;
        for (size_t iSide = 0; iSide < m_info.sides.size(); ++iSide) {
            const int cShips = std::min(sector.rgcShips[iSide], c_maxShips);
            SetIfChanged<float>(item.rgpfShips[iSide], (float)cShips);
            if (cShips > 0)
                SetIfChanged<float>(item.rgpfShipsY[iSide], Whole((iLine++ - 0.5f * (cLines - 1)) * c_linePitch * scale));
        }
    }

    if (!m_bSmall)
        PlaceNames(m_bNamesAtOnce || bNewScale);
    m_bNamesAtOnce = false;
}

// Only another picture, or another number of them, makes images again
void SectorMapPanel::SetIcons(IconList& list, const std::vector<MapIcon>& icons)
{
    bool bSame = list.items.size() == icons.size();
    for (size_t i = 0; bSame && i < icons.size(); ++i)
        bSame = list.items[i].psurface == icons[i].psurface;

    if (!bSame) {
        list.items.clear();
        list.plist->RemoveAll();
        for (const MapIcon& icon : icons) {
            IconItem item;
            item.psurface = icon.psurface;
            item.pfRed = NewValue(1.0f);
            item.pfGreen = NewValue(1.0f);
            item.pfBlue = NewValue(1.0f);
            item.pfX = NewValue(0.0f);
            item.pstrCount = NewValue(ZString());
            list.items.push_back(item);

            const bool bHasPicture = IsForScript(icon.psurface);
            std::map<std::string, std::shared_ptr<Exposer>> map = {
                { "Has picture", TypeExposer<bool>::Create(bHasPicture) },
                { "Red", Expose<float>(item.pfRed) },
                { "Green", Expose<float>(item.pfGreen) },
                { "Blue", Expose<float>(item.pfBlue) },
                { "X", Expose<float>(item.pfX) },
                { "Count", Expose<ZString>(item.pstrCount) },
            };
            if (bHasPicture)
                map["Picture"] = TypeExposer<TRef<ConstantImage>>::Create(new ConstantImage(icon.psurface, "map icon"));
            list.plist->InsertAtEnd(new UiObjectContainer(map));
        }
    }

    for (size_t i = 0; i < icons.size(); ++i) {
        const IconItem& item = list.items[i];
        SetIfChanged<float>(item.pfRed, icons[i].color.R());
        SetIfChanged<float>(item.pfGreen, icons[i].color.G());
        SetIfChanged<float>(item.pfBlue, icons[i].color.B());
        SetIfChanged<ZString>(item.pstrCount, icons[i].strCount);
    }
}

void SectorMapPanel::LayoutIcons(bool bChanged)
{
    if (!m_row.pwidth || !m_info.bOpen)
        return; // the script hasn't drawn it yet, or this is the hangar

    const TRef<Number> rgpnumber[] = { m_row.pwidth, m_row.picon, m_row.pcountGap, m_row.pgap };
    bool bNewRow = false;
    for (int i = 0; i < 4; ++i) {
        rgpnumber[i]->Update();
        bNewRow = bNewRow || rgpnumber[i]->GetValue() != m_rgfRow[i];
        m_rgfRow[i] = rgpnumber[i]->GetValue();
    }
    m_row.pfont->Update();
    const TRef<IEngineFont> pfont = m_row.pfont->GetValue();
    if (!bChanged && !bNewRow && pfont == m_pfontRow)
        return;
    m_pfontRow = pfont;
    const float room = m_rgfRow[0], icon = m_rgfRow[1], countGap = m_rgfRow[2], gap = m_rgfRow[3];

    std::vector<float> widths;
    for (const MapIcon& asset : m_info.assets)
        widths.push_back(icon + (asset.strCount.IsEmpty() ? 0.0f : countGap + pfont->GetTextExtent(asset.strCount).X()));
    auto fnGetMore = [](int count) {
        return ZString("+") + ZString(count);
    };
    const size_t cShown = FitMapIcons(widths, gap, room, [&](int count) {
        return (float)pfont->GetTextExtent(fnGetMore(count)).X();
    });

    SetIcons(m_iconsAssets, std::vector<MapIcon>(m_info.assets.begin(), m_info.assets.begin() + cShown));
    float x = 0.0f;
    for (size_t i = 0; i < cShown; ++i) {
        SetIfChanged<float>(m_iconsAssets.items[i].pfX, x);
        x += widths[i] + gap;
    }
    SetIfChanged<float>(m_pfMoreX, x);
    SetIfChanged<ZString>(m_pstrMore, cShown < widths.size() ? fnGetMore((int)(widths.size() - cShown)) : ZString());

    SetIcons(m_iconsRocks, m_info.rocks);
}

void SectorMapPanel::SetInfo(const SectorMapInfo& info, int iPlace)
{
    if (m_idPressed != -1 && (m_info.bPaired != info.bPaired ||
        (info.bPaired && (!info.bOpen || iPlace != m_iPlace || RingBaseAt(info, m_idPressed) != m_idPressedBase))))
        CancelPress();
    const bool bChanged = info.version != m_info.version || info.bOpen != m_info.bOpen || iPlace != m_iPlace;
    m_bNamesAtOnce = m_bNamesAtOnce || !m_info.bOpen || iPlace != m_iPlace;
    if (bChanged || m_info.sectors.empty()) {
        m_bNewSides = m_bNewSides || !(m_info.sides == info.sides);
        m_info = info;
    }
    if (iPlace != m_iPlace || !info.bOpen || !info.bInSpace || !info.bNearNames || !info.bHasLarge)
        m_empty = EmptyClicks();
    if (iPlace != m_iPlace || !info.bOpen) {
        m_iPlace = iPlace;
        m_bDragging = false;
        m_idPressed = -1;
        m_idPointed = -1;
    }

    SetIfChanged<ZString>(m_pstrHint, info.strHint);
    SetIfChanged<ZString>(m_pstrName, info.strName);
    SetIfChanged<ZString>(m_pstrNote, info.strNote);
    SetIfChanged<bool>(m_pbNoteIsWarning, info.bNoteIsWarning);
    SetIfChanged<ZString>(m_pstrAssets, info.strAssets);
    SetIfChanged<ZString>(m_pstrRocks, info.strRocks);
    SetIfChanged<ZString>(m_pstrHelium, info.strHelium);
    SetIfChanged<bool>(m_pbFlash, info.bFlash);
    SetIfChanged<bool>(m_pbModern, info.bModern);
    SetIfChanged<bool>(m_pbOpen, info.bOpen && !info.bCovered);
    SetIfChanged<bool>(m_pbInSpace, info.bInSpace);
    if (!info.bOpen || !info.bInSpace)
        SetIfChanged<bool>(m_pbGivingOrders, false);
    SetIfChanged<bool>(m_pbHasLarge, info.bHasLarge);
    SetIfChanged<bool>(m_pbClassicOpen, info.bClassicOpen);
    Layout(bChanged);
    LayoutIcons(bChanged);

    const Time now = Time::Now();
    if (m_nameArranger.IsMoving()) {
        m_nameArranger.Step(std::max(std::min(float(now - m_timeNames), 1.0f), 0.0f));
        ShowNames();
    }
    m_timeNames = now;
}

//////////////////////////////////////////////////////////////////////////////
//
// SectorMapReader
//
//////////////////////////////////////////////////////////////////////////////

// "Garrison, 2 Outpost" for stations and "1 Bomber, 3 Scout" for ships
static ZString ListAssets(const std::vector<ClusterAsset>& assets, IsideIGC* pside, bool bStations)
{
    struct Entry {
        ZString strName;
        int     order;
        int     count;
    };
    std::vector<Entry> entries;
    for (const ClusterAsset& asset : assets) {
        if (asset.pside != pside || asset.bStation != bStations)
            continue;
        auto found = std::find_if(entries.begin(), entries.end(), [&asset](const Entry& entry) {
            return entry.strName == asset.strName;
        });
        if (found != entries.end())
            ++found->count;
        else
            entries.push_back({ asset.strName, asset.sortOrder, 1 });
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return a.order < b.order;
    });

    ZString str;
    for (const Entry& entry : entries) {
        if (!str.IsEmpty())
            str += ", ";
        if (entry.count > 1 || !bStations)
            str += ZString(entry.count) + " ";
        str += entry.strName;
    }
    return str;
}

static void Append(ZString& str, const ZString& strMore, const char* szBetween = " \xB7 ")
{
    if (strMore.IsEmpty())
        return;
    if (!str.IsEmpty())
        str += szBetween;
    str += strMore;
}

// "2,400"
static ZString FormatNumber(int number)
{
    std::string str = std::to_string(number);
    for (int i = (int)str.size() - 3; i > 0; i -= 3)
        str.insert(i, ",");
    return ZString(str.c_str());
}

static ZString ListRocks(IclusterIGC* pcluster)
{
    ZString str = ZString("He3 ") + FormatNumber((int)GetHeliumInCluster(pcluster));

    // the special ones, which some bases need
    std::map<AsteroidAbilityBitMask, int> counts;
    for (AsteroidLinkIGC* plink = pcluster->GetAsteroids()->first(); plink != NULL; plink = plink->next()) {
        const AsteroidAbilityBitMask aabm = plink->data()->GetCapabilities();
        if ((aabm & ~(c_aabmBuildable | c_aabmMineHe3 | c_aabmMineLotsHe3 | c_aabmMineGold)) != 0)
            ++counts[aabm];
    }
    for (const auto& count : counts) {
        std::string strType = IasteroidIGC::GetTypeName(count.first);
        for (char& ch : strType)
            ch = (char)tolower((unsigned char)ch);
        Append(str, ZString(count.second) + " " + ZString(strType.c_str()) + (count.second == 1 ? " rock" : " rocks"));
    }

    const int cProbes = GetProbesInCluster(pcluster);
    Append(str, ZString(cProbes) + (cProbes == 1 ? " probe" : " probes"));
    return str;
}

void SectorMapReader::SetCursor(const char* szCursor)
{
    // leave it alone if it isn't ours to change back
    const bool bDefault = strcmp(szCursor, AWF_CURSOR_DEFAULT) == 0;
    if (!bDefault || m_bCursorChanged)
        GetWindow()->SetCursor(szCursor);
    m_bCursorChanged = !bDefault;
}

SectorMapReader::SectorMapReader(bool bInFlight, bool bAsInHangar, bool bLooksOnly) :
    m_bInFlight(bInFlight),
    m_bAsInHangar(bAsInHangar || !bInFlight),
    m_bLooksOnly(bLooksOnly)
{
}

SectorMapReader::~SectorMapReader()
{
    if (m_bCursorChanged && GetWindow())
        SetCursor(AWF_CURSOR_DEFAULT);
}

// In flight, a gunner is where the ship they sit in is. F3 can show another sector.
IclusterIGC* GetShownCluster()
{
    if (GetWindow()->IsLooking())
        return trekClient.GetLookCluster();
    IshipIGC* pship = trekClient.GetShip()->GetSourceShip();
    if (IclusterIGC* pcluster = pship->GetCluster())
        return pcluster;
    if (IclusterIGC* pcluster = trekClient.GetViewCluster())
        return pcluster;
    IstationIGC* pstation = pship->GetStation();
    return pstation ? pstation->GetCluster() : NULL;
}

IclusterIGC* SectorMapReader::GetHere() const
{
    if (m_bInFlight)
        return GetShownCluster();
    IstationIGC* pstation = trekClient.GetShip()->GetStation();
    return pstation ? pstation->GetCluster() : NULL;
}

// The one that is marked as ours. The live base's map keeps it at our base while the command view shows another sector, which looks
// chosen then, as in the live base. In flight our ship is in it, or nothing is ours while it's destroyed.
IclusterIGC* SectorMapReader::GetHome() const
{
    IshipIGC* pship = trekClient.GetShip()->GetSourceShip();
    if (m_bInFlight && GetWindow()->IsLooking() && !pship->GetStation())
        return pship->GetCluster();
    IstationIGC* pstation = m_bInFlight && m_bAsInHangar && pship->GetCluster() == NULL ? pship->GetStation() : NULL;
    return pstation ? pstation->GetCluster() : GetHere();
}

// Our team can't be warned of a sector that it doesn't know
static ClusterWarning GetKnownWarning(IclusterIGC* pcluster)
{
    return IsClusterKnown(pcluster) ? GetClusterWarning(pcluster) : c_cwNoThreat;
}

void SectorMapReader::ReadSectors(SectorMapInfo& info)
{
    IsideIGC* psideMe = trekClient.GetSide();
    const SideListIGC* psides = trekClient.m_pCoreIGC->GetSides();

    info.sides.clear();
    for (SideLinkIGC* plink = psides->first(); plink != NULL; plink = plink->next()) {
        const SideID sideID = plink->data()->GetObjectID();
        if (sideID < 0 || sideID >= c_cSidesMax)
            continue;
        if ((int)info.sides.size() <= sideID)
            info.sides.resize(sideID + 1);
        // in flight every side keeps its color
        info.sides[sideID].kind = !m_bAsInHangar ? MapSide::Other : plink->data() == psideMe ? MapSide::Own : psides->n() == 2 ? MapSide::Enemy : MapSide::Other;
        info.sides[sideID].color = GetTeamColor(plink->data());
    }

    IclusterIGC* pclusterHere = GetHome();
    const bool bLook = GetWindow()->IsLooking();
    IclusterIGC* pclusterViewed = m_bInFlight && (m_bAsInHangar || bLook) ? GetHere() : NULL;
    const int idPicked = !m_bLooksOnly && pclusterViewed && pclusterViewed != pclusterHere ? pclusterViewed->GetObjectID() : m_idPicked;
    // The one that the player looks at, if it isn't our own. The large map keeps the details of any other, so it doesn't go by those
    int idShown = -1;
    if (GetWindow()->ShowsOtherSectors() && (bLook || GetWindow()->IsShowingLiveBase())) {
        IclusterIGC* pclusterLook = bLook ? trekClient.GetLookCluster() : trekClient.GetViewCluster();
        idShown = !m_bLooksOnly ? idPicked : pclusterLook && pclusterLook != pclusterHere ? pclusterLook->GetObjectID() : -1;
    }
    std::unique_ptr<RipcordMarks> pmarks;
    if (m_bInFlight && !m_bLooksOnly)
        pmarks = std::make_unique<RipcordMarks>();
    std::map<int, int> indices; // by id
    info.sectors.clear();
    info.iHere = -1;
    info.iPointed = -1;
    info.bPointed = false;
    std::vector<IclusterIGC*> clusters;
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL; plink = plink->next())
        if (IsClusterOnMaps(plink->data()))
            clusters.push_back(plink->data());
    // the names of those that our team knows get their places first
    std::stable_partition(clusters.begin(), clusters.end(), IsClusterKnown);
    for (IclusterIGC* pcluster : clusters) {
        MapSector sector;
        sector.id = pcluster->GetObjectID();
        sector.strName = pcluster->GetName();
        sector.point = Point(pcluster->GetScreenX(), pcluster->GetScreenY());
        SideID sideOwner, sideSecondOwner;
        GetClusterOwners(pcluster, sideOwner, sideSecondOwner);
        sector.iOwner = sideOwner == NA ? -1 : sideOwner;
        sector.iSecondOwner = sideSecondOwner == NA ? -1 : sideSecondOwner;
        for (SideLinkIGC* plinkSide = psides->first(); plinkSide != NULL; plinkSide = plinkSide->next()) {
            const SideID sideID = plinkSide->data()->GetObjectID();
            if (sideID >= 0 && sideID < c_cSidesMax)
                sector.rgcShips[sideID] = GetClusterPopulation(pcluster, plinkSide->data());
        }
        if (pmarks) {
            sector.ripcord = pmarks->Get(pcluster);
            // the live base's map only has a ring for these, and it flashes around the goal
            const bool bGoal = sector.ripcord == RipcordMark::ToShip || sector.ripcord == RipcordMark::ToBase;
            sector.bRing = m_bAsInHangar && sector.ripcord != RipcordMark::None && (!bGoal || info.bFlash);
        }
        else if (!m_bLooksOnly) // a ring means that a click does something
            sector.bRing = IsClusterPickable(pcluster);
        sector.bShown = sector.id == (c_bLargeChart && m_bLooksOnly ? m_idPicked : idShown);
        sector.bQuestion = HasQuestionMark(pcluster);
        const ClusterWarning cw = GetKnownWarning(pcluster);
        sector.bWarning = IsClusterWarningMarked(cw);
        sector.warning = GetWarningMark(cw);
        sector.bOrder = HasCommandTarget(pcluster, c_cmdAccepted);
        sector.bQueuedOrder = HasCommandTarget(pcluster, c_cmdQueued);
        sector.highlight = pcluster->GetHighlight(trekClient.GetSideID());
        sector.lookHere = GetLookHereKind(pcluster);

        const int i = (int)info.sectors.size();
        indices[sector.id] = i;
        if (pcluster == pclusterHere)
            info.iHere = i;
        if (sector.id == (m_idPointed != -1 ? m_idPointed : idPicked))
            info.iPointed = i;
        info.bPointed = info.bPointed || sector.id == m_idPointed;
        info.sectors.push_back(sector);
    }

    if (c_bLargeChart && m_bLooksOnly && !indices.count(m_idPicked))
        m_idPicked = -1;

    // This list has the wormholes that our team found, so there is no line to a sector that the team doesn't know
    info.links.clear();
    for (WarpLinkIGC* plink = trekClient.m_pCoreIGC->GetWarps()->first(); plink != NULL; plink = plink->next()) {
        IwarpIGC* pwarp = plink->data();
        IwarpIGC* pwarpTo = pwarp->GetDestination();
        if (pwarpTo == NULL || pwarp->GetObjectID() <= pwarpTo->GetObjectID() || !pwarp->GetCluster() || !pwarpTo->GetCluster())
            continue;
        const auto from = indices.find(pwarp->GetCluster()->GetObjectID());
        const auto to = indices.find(pwarpTo->GetCluster()->GetObjectID());
        if (from != indices.end() && to != indices.end())
            info.links.push_back({ from->second, to->second });
    }
}

// The same as SectorInfoPane in sectormap.cpp shows, in the order of picture 6 in the mockups of release-5-hud
void SectorMapReader::ReadIcons(SectorMapInfo& info, IclusterIGC* pcluster)
{
    for (const ClusterIcon& icon : GetClusterIcons(pcluster, true))
        info.assets.push_back({ GetSymbolPictureFor(icon.picture), GetTeamColor(icon.side), icon.count > 1 ? ZString(icon.count) : ZString() });

    info.strHelium = "He3: " + ZString((int)GetHeliumInCluster(pcluster));

    for (const SpecialAsteroids& asteroids : GetSpecialAsteroids(pcluster)) {
        Surface* psurface = GetThingPicture(asteroids.psurfaceIcon, { asteroids.bHelium ? RadarSymbol::Helium : RadarSymbol::SpecialRock });
        info.rocks.push_back({ psurface ? psurface : asteroids.psurfaceIcon, Color::White(), ZString(asteroids.count) });
    }
    if (!m_psurfaceProbe) {
        m_psurfaceProbe = GetSymbolPicture({ RadarSymbol::Probe });
        if (!m_psurfaceProbe)
            m_psurfaceProbe = (Surface*)trekClient.LoadRadarIcon("probe");
    }
    info.rocks.push_back({ m_psurfaceProbe, GetTeamColor(trekClient.GetSide()), ZString(GetProbesInCluster(pcluster)) });
}

void SectorMapReader::ReadDetails(SectorMapInfo& info)
{
    IshipIGC* pship = trekClient.GetShip();
    IclusterIGC* pclusterPointed = m_idPointed != -1 ? trekClient.m_pCoreIGC->GetCluster(m_idPointed) : NULL;
    IstationIGC* pstationThere = pclusterPointed ? GetClickedBase(pclusterPointed) : NULL;
    const bool bLosesShip = pstationThere && pship->GetBaseHullType() && !CanKeepCurrentShip(pstationThere);
    info.strHint = GetHangarMapHint(m_idPicked != -1 && (m_idPointed == -1 || m_idPointed == m_idPicked), pstationThere != NULL,
        bLosesShip ? pship->GetBaseHullType()->GetName() : "", pship->GetParentShip() != NULL).c_str();
    IstationIGC* pstation = pship->GetStation();
    const bool bBaseLook = c_bBaseLooks && pstation && m_bAsInHangar && !m_bLooksOnly;
    const FlightMapFacts factsFlight = GetFlightMapFacts(pclusterPointed);
    if (m_bLooksOnly) {
        const int cKnown = (int)std::count_if(info.sectors.begin(), info.sectors.end(), [](const MapSector& sector) {
            IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(sector.id);
            return pcluster && !HasFoundNothing(pcluster);
        });
        info.strHint = GetLargeMapHint((int)info.sectors.size(), cKnown).c_str();
    }
    else if (!m_bAsInHangar || !factsFlight.bAwake)
        info.strHint = "";
    else if (!bBaseLook && (GetWindow()->GetOverlayFlags() & ofTeleportPane)) {
        const bool bAnyRing = std::any_of(info.sectors.begin(), info.sectors.end(), [](const MapSector& sector) { return sector.bRing; });
        info.strHint = bAnyRing ? "Ringed: click to teleport there"
            : GetWindow()->ShowsOtherSectors() ? "No other base to teleport to" : "No other base or ship to go to";
    }
    else if ((GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid()) && !(factsFlight.bLooks && factsFlight.bRipcording))
        info.strHint = "Ringed: has a rock to build it on";
    else if (m_bInFlight && factsFlight.bLooks && !pship->GetStation()) {
        FlightMapLine line;
        line.facts = factsFlight;
        line.strLooking = trekClient.GetLookCluster() ? trekClient.GetLookCluster()->GetName() : "";
        line.strPointed = pclusterPointed ? pclusterPointed->GetName() : "";
        line.bRipcordThere = info.iPointed != -1 && info.sectors[info.iPointed].ripcord != RipcordMark::None;
        info.strHint = GetFlightMapLine(line).c_str();
    }
    else if (m_bInFlight) {
        IclusterIGC* pclusterShown = GetHere();
        CommandMapFacts facts;
        facts.strShown = pclusterShown ? pclusterShown->GetName() : "";
        facts.strPointed = pclusterPointed && pclusterPointed != pclusterShown ? pclusterPointed->GetName() : "";
        facts.bInBase = pship->GetCluster() == NULL;
        facts.bRipcording = pship->fRipcordActive() && !pship->GetAutopilot();
        facts.bAboard = pship->GetParentShip() != NULL;
        facts.bFlyingThere = pclusterPointed && pship->GetAutopilot() && HasCommandTarget(pclusterPointed, c_cmdAccepted);
        info.strHint = GetCommandMapHint(facts).c_str();
    }
    const ZString strProblem = m_bAsInHangar && !m_bLooksOnly && pclusterPointed ? GetClickProblem(pclusterPointed) : ZString();
    if (!strProblem.IsEmpty())
        info.strHint = strProblem;
    if (!m_bInFlight && trekClient.IsLockedDown() && GetWindow()->ShowsOtherSectors())
        info.strHint = ""; // moving or launching, so a click does nothing now
    if (bBaseLook && pstation->GetCluster() && !GetWindow()->GetInvestAsteroid() && !GetWindow()->GetCommandAsteroid()) {
        IclusterIGC* pclusterShown = GetShownCluster();
        info.strHint = BaseLookHint(trekClient.IsLockedDown(), pclusterShown ? pclusterShown->GetName() : "",
            pstation->GetCluster()->GetName(), c_bBaseLooks, GetMoveKeyName()).c_str();
    }

    info.strName = "";
    info.strNote = "";
    info.bNoteIsWarning = false;
    info.strAssets = "";
    info.strRocks = "";
    info.assets.clear();
    info.strHelium = "";
    info.rocks.clear();

    int iShown = info.iPointed != -1 ? info.iPointed : info.iHere;
    if (m_bLooksOnly && c_bLargeChart) {
        const int pointed = info.bPointed ? info.sectors[info.iPointed].id : -1;
        const int home = info.iHere != -1 ? info.sectors[info.iHere].id : -1;
        const int id = ChartDetailId(m_idPicked, pointed, home);
        iShown = -1;
        for (int i = 0; i < (int)info.sectors.size(); ++i)
            if (info.sectors[i].id == id) {
                iShown = i;
                break;
            }
    }
    IclusterIGC* pcluster = iShown == -1 ? NULL : trekClient.m_pCoreIGC->GetCluster(info.sectors[iShown].id);
    if (!pcluster)
        return;

    info.strName = ZString(pcluster->GetName()) + " Sector";
    const ClusterWarning cw = GetKnownWarning(pcluster);
    const bool bDetails = m_bLooksOnly && c_bLargeChart ? m_idPicked != -1 || info.bPointed : info.iPointed != -1;
    if (bDetails && cw > c_cwNoThreat) {
        info.strNote = GetClusterWarningText(cw);
        info.bNoteIsWarning = true;
    }
    else if (iShown == info.iHere && m_bAsInHangar)
        info.strNote = "You're here";
    else if (info.sectors[iShown].bQuestion && m_bAsInHangar)
        info.strNote = "Nobody has been here yet";

    if (m_bLooksOnly && c_bLargeChart && info.sectors[iShown].bQuestion)
        return;
    if (!m_bAsInHangar) {
        ReadIcons(info, pcluster);
        return;
    }

    const std::vector<ClusterAsset> assets = GetClusterAssets(pcluster);
    const SideListIGC* psides = trekClient.m_pCoreIGC->GetSides();
    IsideIGC* psideMe = trekClient.GetSide();
    Append(info.strAssets, ListAssets(assets, psideMe, true));
    Append(info.strAssets, ListAssets(assets, psideMe, false));
    for (SideLinkIGC* plink = psides->first(); plink != NULL; plink = plink->next()) {
        IsideIGC* pside = plink->data();
        if (pside == psideMe)
            continue;
        ZString strSide = ListAssets(assets, pside, true);
        Append(strSide, ListAssets(assets, pside, false), ", ");
        if (!strSide.IsEmpty())
            Append(info.strAssets, (psides->n() == 2 ? ZString("Enemy") : ZString(pside->GetName())) + ": " + strSide);
    }
    if (info.strAssets.IsEmpty())
        info.strAssets = "No bases or ships seen";
    info.strRocks = ListRocks(pcluster);
}

void SectorMapReader::Close(SectorMapInfo& info)
{
    info.bOpen = false;
    m_bChanged = true;
    m_idPointed = -1;
    m_idPicked = -1;
    SetCursor(AWF_CURSOR_DEFAULT);
}

// In the hangar, the first click on a sector only shows it, so that looking around the map doesn't leave the hangar. The
// second one opens it in the command view. A base of ours, teleporting and picking a rock work with one click, but not a base that we can't
// launch from.
bool SectorMapReader::PicksOnly(IclusterIGC* pcluster) const
{
    return !m_bInFlight
        && !(c_bBaseLooks && trekClient.GetShip()->GetStation())
        && (int)pcluster->GetObjectID() != m_idPicked
        && (!(GetWindow()->GetOverlayFlags() & ofTeleportPane) || !GetClickProblem(pcluster).IsEmpty())
        && !GetWindow()->GetInvestAsteroid()
        && !GetWindow()->GetCommandAsteroid()
        && !HasOtherBase(pcluster);
}

void SectorMapReader::Read(SectorMapInfo& info)
{
    IshipIGC* pship = trekClient.GetShip();
    info.bInSpace = pship && pship->GetCluster();
    info.bHasLarge = CanOpenLargeMap();
    // in flight the panel itself gives way (flyingpanels.cpp)
    info.bCovered = !m_bInFlight && IsLargeMapOpen() && GetWindow()->IsShowingLiveBase();

    // the flags with which the old map shows as well (SectorOverviewFlag in dialog.mdl)
    const OverlayMask om = GetWindow()->GetOverlayFlags()
        & (m_bLooksOnly ? ofLargeMap : m_bInFlight ? ofTeleportPane | ofInvestment | ofSectorPane : c_omNewBasePanels | ofSectorPane);
    info.bModern = m_bInFlight || GetWindow()->IsModernMapInHangar();
    info.bOpen = info.bModern && om != 0;
    info.bClassicOpen = !info.bModern && (om & ofSectorPane);
    if (!info.bOpen) {
        Close(info);
        return;
    }

    const Time now = Time::Now();
    const bool bTick = now - m_timeRead >= 0.2f;
    IclusterIGC* pclusterHere = GetHere();
    if (!bTick && !m_bChanged && om == m_omRead && pclusterHere == m_pclusterRead)
        return;
    if (bTick) {
        m_timeRead = now;
        ++m_cTicks;
    }
    if (pclusterHere != m_pclusterRead && !m_bLooksOnly)
        m_idPicked = -1; // we moved
    m_bChanged = false;
    m_omRead = om;
    m_pclusterRead = pclusterHere;
    ++info.version;
    info.bFlash = m_cTicks / 2 % 2 == 0;
    ReadSectors(info);
    ReadDetails(info);
}

void SectorMapReader::ShowDetails(int idSector)
{
    if (idSector == m_idPicked)
        return;
    m_idPicked = idSector;
    m_bChanged = true;
}

void SectorMapReader::Do(SectorMapAction action, int idSector, bool bCanDrag)
{
    if (action == SectorMapAction::Large) {
        AskToggleLargeMap();
        return;
    }
    if (action == SectorMapAction::Point) {
        if (idSector != m_idPointed) {
            // the old map in flight is silent about the sector that shows already, which is ours when nothing is pointed at
            IclusterIGC* pclusterHere = m_bInFlight && m_idPointed == -1 ? GetHere() : NULL;
            const bool bShown = pclusterHere && pclusterHere->GetObjectID() == idSector;
            m_idPointed = idSector;
            m_bChanged = true;
            if (idSector != -1 && !bShown)
                trekClient.PlaySoundEffect(mouseoverSound);
        }
        IclusterIGC* pclusterPointed = idSector != -1 ? trekClient.m_pCoreIGC->GetCluster(idSector) : NULL;
        SetCursor(pclusterPointed ? (m_bLooksOnly ? AWF_CURSOR_DEFAULT : GetClusterCursor(pclusterPointed))
            : bCanDrag ? AWF_CURSOR_DRAG : AWF_CURSOR_DEFAULT);
        return;
    }

    // it was clicked a frame ago, so ask again what is there
    m_bChanged = true;
    if (m_bLooksOnly) {
        // a second click lets go of it
        if (action == SectorMapAction::Choose) {
            trekClient.PlaySoundEffect(mouseclickSound);
            m_idPicked = idSector == m_idPicked ? -1 : idSector;
        }
        return;
    }
    IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(idSector);
    IshipIGC* pship = trekClient.GetShip();
    const bool bInSpace = m_bInFlight && pship && pship->GetCluster();
    if (!pcluster || !pship || !(bInSpace || pship->GetStation() != NULL))
        return;

    if (action == SectorMapAction::Look || action == SectorMapAction::Orders) {
        if (!bInSpace || !IsClusterOnMaps(pcluster))
            return; // we may have docked since the click
        const FlightMapFacts facts = GetFlightMapFacts(pcluster);
        const bool busy = trekClient.IsLockedDown() || GetWindow()->IsLostInCommand();
        const bool special = facts.bRipcording || GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid();
        switch (GetSectorButtonClick(bInSpace, facts.bAwake, busy, special, action == SectorMapAction::Orders, CanOpenSector())) {
        case SectorButtonClick::Ignore:
            return;
        case SectorButtonClick::Look:
            trekClient.PlaySoundEffect(mouseclickSound);
            OpenSector(idSector);
            return;
        case SectorButtonClick::Orders: {
            ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
            if (pconsole->GetConsoleData()->IsComposingCommand())
                PickCluster(pcluster);
            else if (!pconsole->IsComposing())
                ChooseCluster(pcluster, true);
            return;
        }
        case SectorButtonClick::Usual:
            // A rock pick must never turn Look into a go-to.
            if (action == SectorMapAction::Look && GetFlightMapClick(facts) == FlightMapClick::Order)
                return;
            action = SectorMapAction::Choose;
            break;
        }
    }

    switch (action) {
    case SectorMapAction::Choose:
        trekClient.PlaySoundEffect(mouseclickSound);
        if (m_fnChooser && m_fnChooser(pcluster))
            break;
        if (PicksOnly(pcluster))
            m_idPicked = idSector;
        else
            ChooseCluster(pcluster);
        break;
    case SectorMapAction::Pick:
        trekClient.PlaySoundEffect(mouseclickSound);
        PickCluster(pcluster);
        break;
    case SectorMapAction::Mark:
        MarkCluster(pcluster);
        break;
    default:
        break;
    }
}
