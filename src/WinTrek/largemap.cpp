#include "pch.h"
#include "console.h"
#include "largemap.h"
#include "sectorpick.h"
#include "scriptvalue.h"
#include <chartdetails.h>

namespace {
    bool g_bAsked = false;
    bool g_bFailed = false;
}

bool IsLargeMapOpen()
{
    return (GetWindow()->GetOverlayFlags() & ofLargeMap) != 0;
}

// Not while the game has its own camera on our ship: each view has its own flags, and the next launch would start with it open.
bool CanOpenLargeMap()
{
    return !g_bFailed && GetWindow()->GetConsoleImage() != NULL && GetWindow()->GetViewMode() != TrekWindow::vmOverride;
}

void AskToggleLargeMap()
{
    g_bAsked = true;
}

void SetLargeMapFailed()
{
    g_bFailed = true;
    if (IsLargeMapOpen())
        GetWindow()->TurnOffOverlayFlags(ofLargeMap);
}

//////////////////////////////////////////////////////////////////////////////
//
// LargeMap
//
//////////////////////////////////////////////////////////////////////////////

LargeMap::LargeMap() :
    m_reader(true, true, true),
    m_ppanel(new SectorMapPanel(SectorMapInfo(), [this](SectorMapAction action, int idSector, bool bCanDrag) {
        m_reader.Do(action, idSector, bCanDrag);    // at once, because none of it changes a screen
    })),
    m_pbCanOpen(new SimpleModifiableValue<bool>(false))
{
    g_bAsked = false;
    g_bFailed = false;
    if (c_bLargeChart) {
        m_pframe = new WindowFrame("large map", "Sector map", HudScreen::Flight, HudPart::Corner::All);
        m_pstrCounts = new SimpleModifiableValue<ZString>(ZString());
    }
}

void LargeMap::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    m_ppanel->AddTo(map);
    if (c_bLargeChart) {
        map["Chart counts"] = Expose<ZString>(m_pstrCounts);
        m_pframe->AddTo(map);
        m_pframe->AddBarTo(map);
    }
    map["Can open sector"] = TypeExposer<TRef<Boolean>>::Create((TRef<Boolean>)m_pbCanOpen);
    map["Press open sector"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
        m_bOpenAsked = true;
        return true;
    }));
}

void LargeMap::Finish()
{
    if (!m_bOpenAsked)
        return;
    m_bOpenAsked = false;
    if (IsLargeMapOpen())
        OpenSector(GetPicked());
}

void LargeMap::Read()
{
    if (g_bAsked) {
        g_bAsked = false;
        if (IsLargeMapOpen())
            GetWindow()->TurnOffOverlayFlags(ofLargeMap);
        else if (CanOpenLargeMap()) {
            GetWindow()->TurnOffOverlayFlags(c_omBanishablePanes);
            GetWindow()->TurnOnOverlayFlags(ofLargeMap);
        }
    }

    const bool bWasOpen = m_info.bOpen;
    if (!bWasOpen && !IsLargeMapOpen())
        return;
    m_reader.Read(m_info);
    if (c_bLargeChart) {
        m_pframe->Update(m_info.bOpen, m_info.bOpen);
        SetIfChanged<ZString>(m_pstrCounts, GetChartCounts((int)m_info.sectors.size(), (int)m_info.links.size()).c_str());
    }
    m_ppanel->SetInfo(m_info, 0);   // the number that large_map.lua gives the place
    const bool bCanOpen = GetPicked() != -1 && CanOpenSector();
    if (m_pbCanOpen->GetValue() != bCanOpen)
        m_pbCanOpen->SetValue(bCanOpen);
}
