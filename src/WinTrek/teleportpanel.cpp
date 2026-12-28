#include "pch.h"
#include "console.h"
#include "scriptvalue.h"
#include "teleportpane.h"
#include "teleportpanel.h"
#include <movebasecard.h>
#include <ringpick.h>

//////////////////////////////////////////////////////////////////////////////
//
// TeleportPanel
//
//////////////////////////////////////////////////////////////////////////////

bool TeleportRow::operator==(const TeleportRow& other) const
{
    return bShip == other.bShip && id == other.id && strName == other.strName && strShip == other.strShip
        && strSector == other.strSector && cManned == other.cManned && cTurrets == other.cTurrets && bHere == other.bHere
        && bDim == other.bDim && strNote == other.strNote && strBaseLine == other.strBaseLine;
}

void SortTeleportRows(std::vector<TeleportRow>& rows, TeleportSort sort, bool bReversed)
{
    const int direction = bReversed ? -1 : 1;

    // below zero if a comes first
    auto fnCompare = [sort, direction](const TeleportRow& a, const TeleportRow& b) {
        const int basesFirst = (int)a.bShip - (int)b.bShip;
        const int name = _stricmp(a.strName, b.strName);
        int result = 0;

        switch (sort) {
        case TeleportSort::Name:
            return basesFirst ? basesFirst : direction * name;
        case TeleportSort::Ship:
            result = basesFirst ? -basesFirst : direction * _stricmp(a.strShip, b.strShip);
            break;
        case TeleportSort::Sector:
            result = direction * _stricmp(a.strSector, b.strSector);
            break;
        case TeleportSort::Turrets:
            result = basesFirst ? -basesFirst : direction * ((b.cTurrets - b.cManned) - (a.cTurrets - a.cManned));
            break;
        }
        return result ? result : basesFirst ? basesFirst : name;
    };

    std::stable_sort(rows.begin(), rows.end(), [&fnCompare](const TeleportRow& a, const TeleportRow& b) {
        return fnCompare(a, b) < 0;
    });
}

TeleportPanel::TeleportPanel(const TeleportPanelInfo& info, const RowClicked& fnRowClicked) :
    m_plistRows(new ContainerList({})),
    m_pbOpen(new SimpleModifiableValue<bool>(info.bOpen)),
    m_pbReversed(new SimpleModifiableValue<bool>(info.bReversed)),
    m_pfSort(new SimpleModifiableValue<float>((float)info.sort)),
    m_pstrLocation(new SimpleModifiableValue<ZString>(info.strLocation)),
    m_pstrButton(new SimpleModifiableValue<ZString>(info.strButton)),
    m_pstrProblem(new SimpleModifiableValue<ZString>(info.strProblem)),
    m_fnRowClicked(fnRowClicked)
{
    SetInfo(info);
}

void TeleportPanel::FillRows()
{
    m_plistRows->RemoveAll();
    m_selected.clear();
    for (const TeleportRow& row : m_rows) {
        TRef<SimpleModifiableValue<bool>> pbSelected = new SimpleModifiableValue<bool>(false);
        m_selected.push_back(pbSelected);

        // The second press of a double click comes before its click. Waiting for the click lets go of the mouse first.
        const RowClicked fnRowClicked = m_fnRowClicked;
        const bool bShip = row.bShip;
        const int id = row.id;
        auto pbDouble = std::make_shared<bool>(false);
        auto fnClick = [fnRowClicked, bShip, id, pbDouble]() {
            const bool bDouble = *pbDouble;
            *pbDouble = false;
            if (fnRowClicked)
                fnRowClicked(bShip, id, bDouble);
            return true;
        };
        auto fnDoubleClick = [pbDouble]() {
            *pbDouble = true;
            return true;
        };

        // plain values, because the list gets a new row when one of them changes
        m_plistRows->InsertAtEnd(new UiObjectContainer({
            { "Name", StringExposer::CreateStatic(row.strName) },
            { "Ship", StringExposer::CreateStatic(row.strShip) },
            { "Sector", StringExposer::CreateStatic(row.strSector) },
            { "Turrets", StringExposer::CreateStatic(row.cTurrets > 0 ? ZString(row.cManned) + "/" + ZString(row.cTurrets) : ZString()) },
            { "Base line", StringExposer::CreateStatic(row.strBaseLine) },
            { "Where", StringExposer::CreateStatic(!row.bHere ? row.strNote : row.bShip ? ZString("(you're aboard)") : ZString("(you're here)")) },
            { "Here", TypeExposer<bool>::Create(row.bHere) },
            { "Dim", TypeExposer<bool>::Create(row.bDim) },
            { "Selected", Expose<bool>(pbSelected) },
            { "Click", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnClick)) },
            { "Double click", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnDoubleClick)) },
        }));
    }
}

void TeleportPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Teleport open"] = Expose<bool>(m_pbOpen);
    map["Teleport rows"] = TypeExposer<TRef<ContainerList>>::Create(m_plistRows);
    map["Teleport sort"] = Expose<float>(m_pfSort);
    map["Teleport reversed"] = Expose<bool>(m_pbReversed);
    map["Move location"] = Expose<ZString>(m_pstrLocation);
    map["Teleport button"] = Expose<ZString>(m_pstrButton);
    map["Teleport problem"] = Expose<ZString>(m_pstrProblem);
}

void TeleportPanel::SetInfo(const TeleportPanelInfo& info)
{
    if (!(m_rows == info.rows)) {
        m_rows = info.rows;
        FillRows();
    }
    for (size_t i = 0; i < m_selected.size(); ++i)
        SetIfChanged<bool>(m_selected[i], (int)i == info.iSelected);
    SetIfChanged<float>(m_pfSort, (float)info.sort);
    SetIfChanged<bool>(m_pbReversed, info.bReversed);
    SetIfChanged<ZString>(m_pstrLocation, info.strLocation);
    SetIfChanged<ZString>(m_pstrButton, info.strButton);
    SetIfChanged<ZString>(m_pstrProblem, info.strProblem);
    SetIfChanged<bool>(m_pbOpen, info.bOpen);
}

//////////////////////////////////////////////////////////////////////////////
//
// TeleportPanelReader
//
//////////////////////////////////////////////////////////////////////////////

static ZString GetTeleportButtonText(ImodelIGC* pmodel)
{
    switch (GetTeleportAction(pmodel)) {
    case TeleportAction::Board:
    case TeleportAction::DisembarkAndBoard:
        return ZString("Board ") + ((IshipIGC*)pmodel)->GetName() + "'s " + GetTeleportHullName(pmodel);
    case TeleportAction::Disembark:
        return trekClient.GetShip()->GetTurretID() == NA ? "Leave ship" : "Leave turret";
    case TeleportAction::DisembarkAndTeleport:
    case TeleportAction::Teleport: {
        const ZString strOld = ZString("Teleport to ") + ((IstationIGC*)pmodel)->GetName();
        return RingButton((PCC)GetTeleportSectorName(pmodel), (PCC)strOld).c_str();
    }
    case TeleportAction::Stay:
        return ZString("Stay at ") + ((IstationIGC*)pmodel)->GetName();
    default:
        return ZString();
    }
}

ImodelIGC* TeleportPanelReader::FindSelected() const
{
    if (m_bSelected) {
        for (ImodelIGC* pmodel : GetTeleportDestinations()) {
            if ((pmodel->GetObjectType() == OT_ship) == m_bShip && pmodel->GetObjectID() == m_id)
                return pmodel;
        }
    }
    return NULL;
}

void TeleportPanelReader::Read(TeleportPanelInfo& info)
{
    info.strLocation = "";
    info.bOpen = (GetWindow()->GetOverlayFlags() & ofTeleportPane) != 0;
    if (!info.bOpen) {
        m_bSelected = false;
        return;
    }

    if (c_bMoveWindow && trekClient.GetShip()) {
        if (IstationIGC* pstation = trekClient.GetShip()->GetSourceShip()->GetStation()) {
            if (IclusterIGC* pcluster = pstation->GetCluster())
                info.strLocation = MoveLocation(pstation->GetName(), pcluster->GetName()).c_str();
        }
    }

    info.rows.clear();
    for (ImodelIGC* pmodel : GetTeleportDestinations()) {
        TeleportRow row;
        row.bShip = pmodel->GetObjectType() == OT_ship;
        row.id = pmodel->GetObjectID();
        row.strShip = GetTeleportHullName(pmodel);
        row.strSector = GetTeleportSectorName(pmodel);
        row.bHere = IsTeleportLocation(pmodel);
        row.bDim = !CanKeepCurrentShip(pmodel);
        if (row.bShip) {
            IshipIGC* pship;
            CastTo(pship, pmodel);
            row.strName = pship->GetName();
            row.cManned = MannedTurrets(pship);
            row.cTurrets = NumTurrets(pship);
        }
        else {
            IstationIGC* pstation;
            CastTo(pstation, pmodel);
            row.strName = pstation->GetName();
            row.strNote = row.bHere ? "" : GetBaseNote(GetBaseShips(pstation), HasShipToLose());
            if (c_bMoveWindow)
                row.strBaseLine = MoveBaseLine(row.bHere, (PCC)row.strNote, pstation->GetShieldFraction(), pstation->GetFraction()).c_str();
            row.bDim = row.bDim || !row.strNote.IsEmpty();
        }
        info.rows.push_back(row);
    }
    SortTeleportRows(info.rows, m_sort, m_bReversed);

    // the selected one can be gone by now
    ImodelIGC* pmodelSelected = FindSelected();
    m_bSelected = pmodelSelected != NULL;
    info.iSelected = -1;
    for (size_t i = 0; i < info.rows.size() && m_bSelected; ++i) {
        if (info.rows[i].bShip == m_bShip && info.rows[i].id == m_id)
            info.iSelected = (int)i;
    }
    info.strButton = GetTeleportButtonText(pmodelSelected);
    const TeleportAction action = GetTeleportAction(pmodelSelected);
    info.strProblem = action == TeleportAction::Teleport || action == TeleportAction::DisembarkAndTeleport
        ? GetNoLaunchText((IstationIGC*)pmodelSelected) : ZString();
    info.sort = m_sort;
    info.bReversed = m_bReversed;
}

void TeleportPanelReader::Select(bool bShip, int id)
{
    m_bSelected = true;
    m_bShip = bShip;
    m_id = id;
}

int TeleportPanelReader::SelectedStationId() const
{
    ImodelIGC* pmodel = FindSelected();
    return pmodel && pmodel->GetObjectType() == OT_station ? pmodel->GetObjectID() : -1;
}

void TeleportPanelReader::ClearSelection()
{
    m_bSelected = false;
}

void TeleportPanelReader::Go()
{
    TeleportTo(FindSelected());
}

void TeleportPanelReader::SortBy(TeleportSort sort)
{
    m_bReversed = sort == m_sort && !m_bReversed;
    m_sort = sort;
}
