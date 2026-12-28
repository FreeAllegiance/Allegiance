#include "pch.h"
#include "console.h"
#include "scriptvalue.h"
#include "scriptpopup.h"
#include "basescreen.h"
#include "investpanel.h"
#include "investwindow.h"
#include "investdetail.h"
#include "investprogress.h"
#include "investsounds.h"
#include "investoptions.h"

static int SavedInvestRows()
{
    return InvestRows(GetConfiguration()->GetIntValue("InvestRows", 7));
}

bool InvestSoundsEnabled()
{
    return !c_bInvestOptions || !c_bInvestSounds || InvestAudioOption(GetConfiguration()->GetIntValue("InvestSounds", 1));
}

void AddInvestCard(ScriptValues& values, ScriptActions& actions, std::function<bool()> current)
{
    if (!c_bInvestOptions)
        return;

    ScriptNumber choice = MakeNumber(values, "Invest row choice", (float)SavedInvestRows());
    for (int rows : { 4, 7, 0 }) {
        actions["invest rows " + std::to_string(rows)] = [current, choice, rows]() {
            if (current()) {
                GetConfiguration()->SetIntValue("InvestRows", rows);
                SetNumber(choice, (float)rows);
            }
            return true;
        };
    }
    if (c_bInvestSounds) {
        ScriptNumber sounds = MakeNumber(values, "Invest sound choice", InvestSoundsEnabled() ? 1.0f : 0.0f);
        actions["invest sounds"] = [current, sounds]() {
            if (current()) {
                const int on = InvestSoundsEnabled() ? 0 : 1;
                GetConfiguration()->SetIntValue("InvestSounds", on);
                SetNumber(sounds, (float)on);
            }
            return true;
        };
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// InvestPanel
//
//////////////////////////////////////////////////////////////////////////////

template <typename T>
static TRef<SimpleModifiableValue<T>> NewValue(const T& value)
{
    return new SimpleModifiableValue<T>(value);
}

InvestPanel::InvestPanel(const InvestPanelInfo& info, const Handler& fnHandler) :
    m_plistRows(new ContainerList({})),
    m_pbOpen(NewValue(info.bOpen)),
    m_pbShowAll(NewValue(info.bShowAll)),
    m_pbShowCompleted(NewValue(info.bShowCompleted)),
    m_pbCanInvest(NewValue(info.bCanInvest)),
    m_pbCanPart(NewValue(info.bCanPart)),
    m_pfRowChoice(NewValue(7.0f)),
    m_pfRowLimit(NewValue(0.0f)),
    m_pfScroll(NewValue(0.0f)),
    m_pstrEmpty(NewValue(info.strEmpty)),
    m_pstrName(NewValue(info.strName)),
    m_pstrCost(NewValue(info.strCost)),
    m_pstrTime(NewValue(info.strTime)),
    m_pstrDescription(NewValue(info.strDescription)),
    m_pstrNeeds(NewValue(info.strNeeds)),
    m_pstrInvest(NewValue(info.strInvest)),
    m_pstrPart(NewValue(info.strPart)),
    m_pstrPaidLine(NewValue(info.strPaidLine)),
    m_pstrOwned(NewValue(info.strOwned)),
    m_pstrDuration(NewValue(info.strDuration)),
    m_pstrPayLabel(NewValue(info.strPayLabel)),
    m_pstrReady(NewValue(info.strReady)),
    m_fnHandler(fnHandler)
{
    for (auto& pfTab : m_rgpfTabs)
        pfTab = NewValue(0.0f);
    if (c_bLargeInvest) {
        m_pbLarge = NewValue(info.bLarge);
        for (auto& pfLock : m_rgpfLocks)
            pfLock = NewValue(0.0f);
    }
    SetInfo(info);
}

void InvestPanel::FillRows(const std::vector<InvestRow>& rows)
{
    m_plistRows->RemoveAll();
    m_items.clear();
    for (const InvestRow& row : rows) {
        Item item;
        item.id = row.id;
        item.pbucket = row.pbucket;
        auto pbDouble = item.pbDouble = std::make_shared<bool>(false);
        if (c_bInvestProgress) {
            item.pstrValue = NewValue(row.pbucket ? row.strValue : row.strPrice);
            item.pfGold = NewValue(row.pbucket ? row.fGold : row.fPaid);
            item.pfGreen = NewValue(row.pbucket ? row.fGreen : row.fBuilt);
        }
        item.strPicture = row.strPicture;
        item.strClassic = row.strClassic;
        item.art = row.art;
        item.pstrName = NewValue(row.strName);
        item.pstrPrice = NewValue(row.strPrice);
        item.pstrStatus = NewValue(row.strStatus);
        if (c_bLargeInvest)
            item.pstrDescription = NewValue(row.strDescription);
        item.pfPaid = NewValue(row.fPaid);
        item.pfBuilt = NewValue(row.fBuilt);
        item.pbAvailable = NewValue(row.bAvailable);
        item.pbAlert = NewValue(row.bAlert);
        item.pbSelected = NewValue(false);
        m_items.push_back(item);

        const Handler fnHandler = m_fnHandler;
        const int id = row.id;
        auto fnSink = [fnHandler, id, pbDouble](InvestAction action, bool bOn) {
            return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fnHandler, id, action, bOn, pbDouble]() {
                if (c_bInvestProgress)
                    *pbDouble = false;
                if (fnHandler)
                    fnHandler(action, id, bOn);
                return true;
            }));
        };

        // The second press of a double click comes before its click. Waiting for the click lets go of the mouse first.
        auto fnClick = [fnHandler, id, pbDouble]() {
            const bool bDouble = *pbDouble;
            *pbDouble = false;
            if (fnHandler)
                fnHandler(bDouble ? InvestAction::Invest : InvestAction::Select, id, true);
            return true;
        };
        auto fnDoubleClick = [pbDouble]() {
            *pbDouble = true;
            return true;
        };

        TRef<Image> pimageClassic;
        if (!row.strClassic.IsEmpty())
            pimageClassic = GetModeler()->LoadImage(row.strClassic, false, false);
        const bool bClassic = pimageClassic != NULL;
        if (!bClassic)
            pimageClassic = Image::GetEmpty();

        std::map<std::string, std::shared_ptr<Exposer>> values = {
            { "Picture", TypeExposer<std::string>::Create(row.strPicture) },
            { "Class picture", TypeExposer<std::string>::Create(c_bClassPictures ? (PCC)row.strClassic : "") },
            { "Has classic picture", TypeExposer<bool>::Create(bClassic) },
            { "Classic picture", TypeExposer<TRef<Image>>::Create(pimageClassic) },
            { "Art kind", TypeExposer<float>::Create((float)item.art.kind) },
            { "Art inset", TypeExposer<float>::Create((float)item.art.inset) },
            { "Art step", TypeExposer<float>::Create((float)item.art.step) },
            { "Name", Expose<ZString>(item.pstrName) },
            { "Price", Expose<ZString>(item.pstrPrice) },
            { "Status", Expose<ZString>(item.pstrStatus) },
            { "Paid", Expose<float>(item.pfPaid) },
            { "Built", Expose<float>(item.pfBuilt) },
            { "Available", Expose<bool>(item.pbAvailable) },
            { "Alert", Expose<bool>(item.pbAlert) },
            { "Selected", Expose<bool>(item.pbSelected) },
            { "Enter", fnSink(InvestAction::Point, true) },
            { "Leave", fnSink(InvestAction::Point, false) },
            { "Click", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnClick)) },
            { "Double click", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnDoubleClick)) },
            { "Right click", fnSink(InvestAction::Part, true) },
        };
        if (c_bInvestProgress) {
            values["Invest value"] = Expose<ZString>(item.pstrValue);
            values["Invest gold"] = Expose<float>(item.pfGold);
            values["Invest green"] = Expose<float>(item.pfGreen);
            // Each press comes before its double click, even after losing capture.
            values["Cancel double"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([pbDouble]() {
                *pbDouble = false;
                return true;
            }));
        }
        if (c_bLargeInvest)
            values["Description"] = Expose<ZString>(item.pstrDescription);
        m_plistRows->InsertAtEnd(new UiObjectContainer(values));
    }
}

const std::vector<std::string>& InvestPanel::GetActionNames()
{
    static const std::vector<std::string> names = {
        "invest.all", "invest.part", "invest.close", "invest.show.all", "invest.show.completed",
        "invest.group.0", "invest.group.1", "invest.group.2", "invest.group.3", "invest.group.4", "invest.group.5",
    };
    static const std::vector<std::string> largeNames = []() {
        auto actions = names;
        actions.push_back("invest.large");
        actions.push_back("invest.small");
        return actions;
    }();
    return c_bLargeInvest ? largeNames : names;
}

void InvestPanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    if (c_bInvestOptions) {
        map["Invest row choice"] = Expose<float>(m_pfRowChoice);
        map["Invest row limit"] = Expose<float>(m_pfRowLimit);
    }
    if (c_bInvestSounds) {
        map["Invest audio"] = TypeExposer<float>::Create(1.0f);
        map["Invest ready"] = Expose<ZString>(m_pstrReady);
    }
    if (c_bInvestProgress)
        map["Invest progress"] = TypeExposer<float>::Create(1.0f);
    map["Invest open"] = Expose<bool>(m_pbOpen);
    map["Invest rows"] = TypeExposer<TRef<ContainerList>>::Create(m_plistRows);
    if (c_bLargeInvest)
        map["Invest large"] = Expose<bool>(m_pbLarge);
    for (int i = 0; i < c_cInvestmentGroups; ++i) {
        map["Invest tab " + std::to_string(i)] = Expose<float>(m_rgpfTabs[i]);
        if (c_bLargeInvest) {
            map["Invest group name " + std::to_string(i)] = TypeExposer<std::string>::Create(InvestGroupLabel(i));
            map["Invest lock " + std::to_string(i)] = Expose<float>(m_rgpfLocks[i]);
        }
    }
    map["Invest scroll"] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(m_pfScroll); // the script sets it as well
    map["Invest show all"] = Expose<bool>(m_pbShowAll);
    map["Invest show completed"] = Expose<bool>(m_pbShowCompleted);
    map["Invest empty"] = Expose<ZString>(m_pstrEmpty);
    map["Invest name"] = Expose<ZString>(m_pstrName);
    map["Invest cost"] = Expose<ZString>(m_pstrCost);
    map["Invest time"] = Expose<ZString>(m_pstrTime);
    map["Invest description"] = Expose<ZString>(m_pstrDescription);
    map["Invest needs"] = Expose<ZString>(m_pstrNeeds);
    if (c_bInvestDetail) {
        map["Invest card"] = TypeExposer<float>::Create(1.0f);
        map["Invest paid line"] = Expose<ZString>(m_pstrPaidLine);
        map["Invest owned"] = Expose<ZString>(m_pstrOwned);
        map["Invest duration"] = Expose<ZString>(m_pstrDuration);
        map["Invest pay label"] = Expose<ZString>(m_pstrPayLabel);
    }
    map["Invest button"] = Expose<ZString>(m_pstrInvest);
    map["Invest part button"] = Expose<ZString>(m_pstrPart);
    map["Invest can"] = Expose<bool>(m_pbCanInvest);
    map["Invest can part"] = Expose<bool>(m_pbCanPart);
}

void InvestPanel::SetInfo(const InvestPanelInfo& info)
{
    const bool bSameRows = std::equal(m_items.begin(), m_items.end(), info.rows.begin(), info.rows.end(),
        [](const Item& item, const InvestRow& row) {
            return item.id == row.id && item.pbucket == row.pbucket
                && item.strPicture == row.strPicture && item.strClassic == row.strClassic
                && item.art.kind == row.art.kind && item.art.inset == row.art.inset && item.art.step == row.art.step;
        });
    if (c_bInvestProgress && (!bSameRows || !info.bOpen || info.cListsShown != m_cListsShown ||
        (c_bLargeInvest && info.bLarge != m_pbLarge->GetValue()))) {
        for (Item& item : m_items)
            *item.pbDouble = false;
    }
    if (!bSameRows)
        FillRows(info.rows);

    for (size_t i = 0; i < m_items.size(); ++i) {
        const InvestRow& row = info.rows[i];
        Item& item = m_items[i];
        if (c_bInvestProgress) {
            SetIfChanged<ZString>(item.pstrValue, row.pbucket ? row.strValue : row.strPrice);
            SetIfChanged<float>(item.pfGold, row.pbucket ? row.fGold : row.fPaid);
            SetIfChanged<float>(item.pfGreen, row.pbucket ? row.fGreen : row.fBuilt);
        }
        SetIfChanged<ZString>(item.pstrName, row.strName);
        SetIfChanged<ZString>(item.pstrPrice, row.strPrice);
        SetIfChanged<ZString>(item.pstrStatus, row.strStatus);
        if (c_bLargeInvest)
            SetIfChanged<ZString>(item.pstrDescription, row.strDescription);
        SetIfChanged<float>(item.pfPaid, row.fPaid);
        SetIfChanged<float>(item.pfBuilt, row.fBuilt);
        SetIfChanged<bool>(item.pbAvailable, row.bAvailable);
        SetIfChanged<bool>(item.pbAlert, row.bAlert);
        SetIfChanged<bool>(item.pbSelected, (int)i == info.iSelected);
    }

    for (int i = 0; i < c_cInvestmentGroups; ++i) {
        const InvestTab tab = i == info.iGroup ? InvestTab::Selected : info.rgbLit[i] ? InvestTab::Lit : InvestTab::Unlit;
        SetIfChanged<float>(m_rgpfTabs[i], (float)tab);
        if (c_bLargeInvest)
            SetIfChanged<float>(m_rgpfLocks[i], InvestLocked(i, info.rgbLit[i], i == info.iGroup) ? 1.0f : 0.0f);
    }
    if (c_bLargeInvest)
        SetIfChanged<bool>(m_pbLarge, info.bLarge);
    bool resetScroll = info.cListsShown != m_cListsShown;
    if (c_bInvestOptions) {
        const int choice = SavedInvestRows();
        const int count = (int)info.rows.size();
        resetScroll = resetScroll || choice != m_pfRowChoice->GetValue();
        SetNumber(m_pfRowChoice, (float)choice);
        SetNumber(m_pfRowLimit, choice == 0 ? 0.0f : (float)InvestVisibleRows(choice, count, count));
    }
    if (resetScroll) {
        m_cListsShown = info.cListsShown;
        SetIfChanged<float>(m_pfScroll, 0.0f);
    }
    SetIfChanged<bool>(m_pbShowAll, info.bShowAll);
    SetIfChanged<bool>(m_pbShowCompleted, info.bShowCompleted);
    SetIfChanged<ZString>(m_pstrEmpty, info.strEmpty);
    SetIfChanged<ZString>(m_pstrName, info.strName);
    SetIfChanged<ZString>(m_pstrCost, info.strCost);
    SetIfChanged<ZString>(m_pstrTime, info.strTime);
    SetIfChanged<ZString>(m_pstrDescription, info.strDescription);
    SetIfChanged<ZString>(m_pstrNeeds, info.strNeeds);
    if (c_bInvestDetail) {
        SetIfChanged<ZString>(m_pstrPaidLine, info.strPaidLine);
        SetIfChanged<ZString>(m_pstrOwned, info.strOwned);
        SetIfChanged<ZString>(m_pstrDuration, info.strDuration);
        SetIfChanged<ZString>(m_pstrPayLabel, info.strPayLabel);
    }
    if (c_bInvestSounds)
        SetIfChanged<ZString>(m_pstrReady, info.strReady);
    SetIfChanged<ZString>(m_pstrInvest, info.strInvest);
    SetIfChanged<ZString>(m_pstrPart, info.strPart);
    SetIfChanged<bool>(m_pbCanInvest, info.bCanInvest);
    SetIfChanged<bool>(m_pbCanPart, info.bCanPart);
    SetIfChanged<bool>(m_pbOpen, info.bOpen);
}

//////////////////////////////////////////////////////////////////////////////
//
// InvestPanelReader
//
//////////////////////////////////////////////////////////////////////////////

// the same in every hangar until the game closes
static int  g_iInvestGroup = 0;
static bool g_bInvestShowAll = false;
static bool g_bInvestShowCompleted = true;

std::string GetInvestPicture(const ZString& strModel)
{
    return GetModernPicture('i', strModel);
}

ZString GetClassicInvestPicture(const ZString& strModel)
{
    if ((!c_bInvestArt && !UiEngine::IsOriginalColors()) || strModel.IsEmpty())
        return "";
    return (ZString("i") + strModel + "bmp").ToLower();
}

std::string GetModernPicture(char chPrefix, const ZString& strModel)
{
    static std::map<std::string, bool> mapExists;

    std::string strName = (PCC)strModel;
    if (strName.empty())
        return "";
    std::transform(strName.begin(), strName.end(), strName.begin(), [](char ch) { return (char)tolower((unsigned char)ch); });
    const std::string strPicture = std::string("menubase/pictures/") + chPrefix + strName + ".png";
    auto found = mapExists.find(strPicture);
    if (found == mapExists.end()) {
        const ZString strPath = GetModeler()->GetArtPath() + "/" + strPicture.c_str();
        const DWORD attributes = GetFileAttributesA(strPath);
        const bool bExists = attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
        if (!bExists)
            debugf("Pictures: there is no %s\n", strPicture.c_str());
        found = mapExists.insert({ strPicture, bExists }).first;
    }
    return found->second ? strPicture : "";
}

static IbucketIGC* FindBucket(int id)
{
    IsideIGC* pside = trekClient.GetSide();
    if (!pside || id == -1)
        return NULL;
    for (BucketLinkIGC* plink = pside->GetBuckets()->first(); plink != NULL; plink = plink->next()) {
        if (plink->data()->GetObjectID() == id)
            return plink->data();
    }
    return NULL;
}

// "Needs first: Garrison, Supremacy", or "Obsolete"
static ZString GetNeedsText(IbucketIGC* pbucket, size_t cMax)
{
    const std::vector<IbucketIGC*> needs = GetInvestmentNeeds(pbucket);
    if (needs.empty())
        return "Obsolete";
    ZString str = "Needs first: ";
    for (size_t i = 0; i < needs.size() && i < cMax; ++i)
        str += ZString(i ? ", " : "") + needs[i]->GetName();
    if (needs.size() > cMax)
        str += " and more";
    return str;
}

static float GetFraction(int percent)
{
    return std::min(std::max(percent, 0), 100) / 100.0f;
}

IbucketIGC* InvestPanelReader::VisibleBucket(int id) const
{
    if (!m_bWasOpen || !(GetWindow()->GetOverlayFlags() & ofInvestment) || !m_pside || trekClient.GetSide() != m_pside)
        return NULL;
    auto found = m_visible.find(id);
    IbucketIGC* pbucket = FindBucket(id);
    if (!pbucket || found == m_visible.end() || found->second != pbucket || pbucket->GetSide() != m_pside
        || pbucket->GetGroupID() != g_iInvestGroup || !IsInvestmentGroupAllowed(g_iInvestGroup)
        || !IsInvestmentListed(pbucket, g_bInvestShowAll, g_bInvestShowCompleted) || !IsInvestmentReached(pbucket, g_bInvestShowAll))
        return NULL;
    return pbucket;
}

void InvestPanelReader::ReadRow(InvestRow& row, IbucketIGC* pbucket, bool justPaid)
{
    row.id = pbucket->GetObjectID();
    row.strName = GetInvestmentName(pbucket);
    const Money price = pbucket->GetPrice();
    row.strPrice = FormatMoney(price > 0 ? GetInvestmentPriceLeft(pbucket) : price);
    row.strPicture = GetInvestPicture(pbucket->GetModelName());
    row.strClassic = GetClassicInvestPicture(pbucket->GetModelName());
    const int type = pbucket->GetBucketType();
    int equipment = -1;
    IhullTypeIGC* phull = NULL;
    if (c_bInvestArt && type == OT_partType) {
        IpartTypeIGC* ppart;
        CastTo(ppart, pbucket->GetBuyable());
        equipment = ppart->GetEquipmentType();
    } else if (c_bInvestArt && type == OT_hullType) {
        CastTo(phull, pbucket->GetBuyable());
    } else if (c_bInvestArt && type == OT_droneType) {
        IdroneTypeIGC* pdrone;
        CastTo(pdrone, pbucket->GetBuyable());
        phull = trekClient.GetCore()->GetHullType(pdrone->GetHullTypeID());
    }
    const bool large = phull && !phull->HasCapability(c_habmFighter);
    row.art = GetBuyArt(type, equipment, large);
    if (c_bLargeInvest)
        row.strDescription = pbucket->GetDescription();
    const int duration = (int)pbucket->GetTimeToBuild();
    const int built = duration > 0 ? pbucket->GetPercentComplete() : 0;
    const int bought = price > 0 ? pbucket->GetPercentBought() : 0;
    row.fPaid = GetFraction(bought);
    row.fBuilt = GetFraction(built);

    const bool empty = c_bInvestSounds && type != OT_development && pbucket->GetMoney() == 0;
    const bool complete = !empty && pbucket->GetCompleteF();
    const BuilderStatus builder = price > 0 && (c_bInvestProgress || !complete) ? GetBuilderStatus(pbucket) : BuilderStatus::None;
    const bool traveling = builder == BuilderStatus::EnRoute || builder == BuilderStatus::Waiting;
    if (c_bInvestProgress) {
        row.pbucket = pbucket;
        const Money paid = pbucket->GetMoney();
        const int seconds = std::max(0, duration - (int)(pbucket->GetTime() / 1000));
        const bool ready = complete && !traveling;
        const InvestFill fill = InvestBar(paid, price, built, ready, justPaid);
        row.fGold = fill.gold;
        row.fGreen = fill.green;
        row.strValue = InvestValue(paid, price, seconds, ready, justPaid, (PCC)row.strPrice).c_str();
    }

    if (complete && !traveling) {
        row.fPaid = 1.0f;
        row.fBuilt = 1.0f;
        row.strStatus = "Completed";
        return;
    }
    if (!trekClient.GetSide()->CanBuy(pbucket)) {
        row.bAvailable = false;
        row.bAlert = true;
        row.strStatus = GetNeedsText(pbucket, 5);
        return;
    }
    if (IsAtDroneMaximum(pbucket)) {
        row.bAlert = true;
        row.strStatus = "At maximum";
        return;
    }

    ZString strTimeLeft = duration > 0 ? GetInvestmentTimeLeft(pbucket) : ZString();
    if (!strTimeLeft.IsEmpty())
        strTimeLeft += " left";
    if (builder == BuilderStatus::Preparing) {
        row.strStatus = "Preparing builder";
        if (!strTimeLeft.IsEmpty())
            row.strStatus += " \xB7 " + strTimeLeft;
    }
    else if (traveling) {
        // the builder is done, and nobody can pay for another until it has built the base
        if (!empty) {
            row.fPaid = 1.0f;
            row.fBuilt = 1.0f;
        }
        row.strStatus = builder == BuilderStatus::EnRoute ? "Constructor en route" : "Constructor waiting for orders";
    }
    else if (builder == BuilderStatus::NoRock) {
        std::string strRock = IasteroidIGC::GetTypeName(GetInvestmentAsteroid(pbucket));
        std::transform(strRock.begin(), strRock.end(), strRock.begin(), [](char ch) { return (char)tolower((unsigned char)ch); });
        row.bAlert = true;
        row.strStatus = ZString("No ") + strRock.c_str() + (strRock == "asteroid" ? "" : " asteroid") + " available";
    }
    else if (bought >= 100)
        row.strStatus = strTimeLeft.IsEmpty() ? ZString("Paid for") : strTimeLeft;
    else if (pbucket->GetMoney() > 0)
        row.strStatus = FormatMoney(pbucket->GetMoney()) + " of " + FormatMoney(pbucket->GetPrice()) + " paid";
    else
        row.strStatus = "Nothing paid yet";
}

static std::pair<int, int> InvestmentType(IbucketIGC* pbucket)
{
    return { pbucket->GetBucketType(), pbucket->GetBuyable()->GetObjectID() };
}

// The card counts a whole station class. The watch follows only the paid type and its upgrades.
const InvestPanelReader::Ownership& InvestPanelReader::TeamCount(IbucketIGC* pbucket)
{
    auto entry = m_counts.emplace(InvestmentType(pbucket), Ownership());
    Ownership& owned = entry.first->second;
    if (!entry.second)
        return owned;
    switch (pbucket->GetBucketType()) {
    case OT_droneType:
    {
        const DroneTypeID type = pbucket->GetBuyable()->GetObjectID();
        const SideID side = trekClient.GetSideID();
        for (PlayerLink* link = trekClient.GetPlayerList()->first(); link; link = link->next()) {
            const PlayerInfo& player = link->data();
            if (player.GetDroneTypeID() == type && player.SideID() == side)
                owned.ids.push_back(player.ShipID());
        }
        owned.count = (int)owned.ids.size();
        break;
    }
    case OT_stationType:
    {
        IstationTypeIGC* ptype;
        CastTo(ptype, pbucket->GetBuyable());
        const StationClassID id = ptype->GetClassID();
        IsideIGC* side = trekClient.GetSide();
        IstationTypeIGC* successor = ptype->GetSuccessorStationType(side);
        const StationListIGC* stations = side->GetStations();
        if (!stations)
            break;
        owned.count = 0;
        for (StationLinkIGC* link = stations->first(); link; link = link->next()) {
            IstationIGC* station = link->data();
            IstationTypeIGC* base = station->GetBaseStationType();
            if (base->GetClassID() == id)
                ++owned.count;
            if (base == ptype || base == successor || base->GetSuccessorStationType(side) == successor)
                owned.ids.push_back(station->GetObjectID());
        }
        break;
    }
    case OT_partType:
    case OT_hullType:
        owned.count = (int)pbucket->GetSide()->GetStockpile(pbucket->GetBuyable());
        break;
    }
    return owned;
}

void InvestPanelReader::ReadDeliveries(InvestPanelInfo& info, Time now)
{
    bool finished = false, voice = false;
    std::map<WatchKey, Ownership> next;
    for (BucketLinkIGC* link = m_pside->GetBuckets()->first(); link; link = link->next()) {
        IbucketIGC* bucket = link->data();
        const int type = bucket->GetBucketType();
        if (type == OT_development)
            continue;
        const WatchKey key(bucket->GetObjectID(), InvestmentType(bucket));
        const bool paid = bucket->GetPrice() > 0 && bucket->GetMoney() >= bucket->GetPrice();
        auto watch = m_watches.find(key);
        if (!paid && watch == m_watches.end())
            continue;

        // A delivery may arrive before the bucket resets. Wait for zero before arming it again.
        if (watch != m_watches.end() && watch->second.count < 0) {
            if (paid)
                next.emplace(key, Ownership());
            continue;
        }
        const Ownership& current = TeamCount(bucket);
        if (current.count < 0)
            continue;
        bool ready = false;
        if (type == OT_stationType) {
            static const Time start = now;
            const BuilderStatus builder = GetBuilderStatus(bucket);
            const bool there = builder == BuilderStatus::Preparing || builder == BuilderStatus::EnRoute || builder == BuilderStatus::Waiting;
            if (watch == m_watches.end())
                watch = m_watches.emplace(key, current).first;
            const BaseArrival::News news = watch->second.base.Follow(there, current.ids, now - start);
            if (news == BaseArrival::News::Over)
                continue;
            if (news == BaseArrival::News::Wait) {
                next.emplace(key, watch->second);
                continue;
            }
            ready = true;
        } else if (watch != m_watches.end()) {
            const Ownership& previous = watch->second;
            ready = InvestFinished(previous.count, current.count, true, false) &&
                (type == OT_partType || type == OT_hullType ||
                 std::any_of(current.ids.begin(), current.ids.end(), [&previous](int id) {
                     return std::find(previous.ids.begin(), previous.ids.end(), id) == previous.ids.end();
                 }));
        }
        if (!ready) {
            next.emplace(key, current);
            continue;
        }
        if (!finished) {
            info.strReady = ZString(bucket->GetName()) + " ready";
            m_timeReady = now;
        }
        finished = true;
        // The message of a finished base has a voice of its own (buildingeffectigc.h).
        voice = voice || type != OT_stationType || ((IstationTypeIGC*)bucket->GetBuyable())->GetCompletionSound() == NA;
        if (paid)
            next.emplace(key, Ownership());
    }
    m_watches.swap(next);
    if (InvestVoice(voice, InvestSoundsEnabled()))
        trekClient.PlaySoundEffect(voCompleteSound);
}

void InvestPanelReader::ReadDetails(InvestPanelInfo& info, IbucketIGC* pbucket)
{
    AsteroidAbilityBitMask aabm = 0;
    info.strName = "";
    info.strCost = "";
    info.strTime = "";
    info.strDescription = "";
    info.strNeeds = "";
    info.strMapHint = "";
    info.strPaidLine = "";
    info.strOwned = "";
    info.strDuration = "";
    info.strPayLabel = "";
    if (pbucket) {
        const ZString strName = pbucket->GetName();
        info.strName = strName;
        info.strCost = FormatMoney(pbucket->GetPrice());
        info.strTime = ZString((int)pbucket->GetTimeToBuild()) + " sec";
        info.strDescription = pbucket->GetDescription();
        if (!pbucket->GetCompleteF() && !trekClient.GetSide()->CanBuy(pbucket))
            info.strNeeds = GetNeedsText(pbucket, 20);

        if (c_bInvestDetail && info.bLarge) {
            info.strPaidLine = FormatMoney(pbucket->GetMoney()) + " of " + info.strCost;
            info.strOwned = InvestCount(TeamCount(pbucket).count).c_str();
            const BuilderStatus builder = GetBuilderStatus(pbucket);
            if (!pbucket->GetCompleteF() && builder != BuilderStatus::EnRoute && builder != BuilderStatus::Waiting) {
                const int seconds = std::max(0, (int)pbucket->GetTimeToBuild() - (int)(pbucket->GetTime() / 1000));
                info.strDuration = ZString("Ready after ") + InvestDuration(seconds).c_str();
                if (pbucket->GetMoney() < pbucket->GetPrice() && pbucket->GetTime() == 0)
                    info.strDuration += " once it is paid";
            }
        }

        aabm = GetInvestmentAsteroid(pbucket);
        if (aabm) {
            const char chFirst = strName.IsEmpty() ? ' ' : ((PCC)strName)[0];
            info.strMapHint = ZString("Ringed: has a rock for ") + (strchr("AEIOUaeiou", chFirst) ? "an " : "a ") + strName;
        }
    }
    GetWindow()->SetInvestAsteroid(aabm); // the map rings the sectors with such a rock
}

void InvestPanelReader::Read(InvestPanelInfo& info)
{
    info.bOpen = (GetWindow()->GetOverlayFlags() & ofInvestment) != 0;
    m_bLarge = ShowInvestWindow(m_bLarge, info.bOpen);
    info.bLarge = m_bLarge;
    ImissionIGC* mission = info.bOpen ? trekClient.GetCore() : NULL;
    const MissionID missionID = mission ? mission->GetMissionID() : NA;
    if ((c_bInvestProgress || c_bInvestSounds) && (!info.bOpen || m_pside != trekClient.GetSide() ||
        (c_bInvestSounds && (mission != m_pmission || missionID != m_missionID)))) {
        m_pmission = mission;
        m_missionID = missionID;
        m_watches.clear();
        m_counts.clear();
        info.strReady = "";
        m_pside = info.bOpen ? trekClient.GetSide() : NULL;
        m_visible.clear();
        m_idPaid = -1;
        m_bWasOpen = false;
    }
    if (!info.bOpen) {
        m_bWasOpen = false;
        return;
    }
    if (!m_bWasOpen) {
        m_bWasOpen = true;
        m_idSelected = -1;
        m_bChanged = true;
        m_idPointed = -1;
        ++info.cListsShown;
    }

    const Time now = Time::Now();
    if (c_bInvestSounds && !info.strReady.IsEmpty() && now - m_timeReady >= 2.0f)
        info.strReady = "";
    // A forced read during the gold interval must not extend it.
    if (m_idPaid != -1 && now - m_timePaid >= 0.2f) {
        m_idPaid = -1;
        m_bChanged = true;
    }
    if (!m_bChanged && now - m_timeRead < 0.2f)
        return;
    m_timeRead = now;
    m_bChanged = false;
    m_counts.clear();
    if (c_bInvestSounds && m_pside && mission)
        ReadDeliveries(info, now);

    for (int i = 0; i < c_cInvestmentGroups; ++i)
        info.rgbLit[i] = HasInvestments(i, g_bInvestShowAll);
    if (!info.rgbLit[g_iInvestGroup] && g_iInvestGroup != 0) {
        g_iInvestGroup = 0;
    }
    if (info.iGroup != g_iInvestGroup)
        ++info.cListsShown;
    info.iGroup = g_iInvestGroup;
    info.bShowAll = g_bInvestShowAll;
    info.bShowCompleted = g_bInvestShowCompleted;

    std::map<int, IbucketIGC*> visible;
    info.rows.clear();
    if (IsideIGC* pside = trekClient.GetSide()) {
        for (BucketLinkIGC* plink = pside->GetBuckets()->first(); plink != NULL; plink = plink->next()) {
            IbucketIGC* pbucket = plink->data();
            if (pbucket->GetGroupID() == g_iInvestGroup && IsInvestmentListed(pbucket, g_bInvestShowAll, g_bInvestShowCompleted)
                && IsInvestmentReached(pbucket, g_bInvestShowAll)) {
                InvestRow row;
                bool justPaid = false;
                if (c_bInvestProgress) {
                    const int id = pbucket->GetObjectID();
                    visible[id] = pbucket;
                    auto old = m_visible.find(id);
                    const bool same = old != m_visible.end() && old->second == pbucket;
                    if (!same && id == m_idSelected)
                        m_idSelected = -1;
                    if (id == m_idPaid) {
                        justPaid = same && pbucket->GetPrice() > 0 && pbucket->GetMoney() >= pbucket->GetPrice();
                        if (!justPaid)
                            m_idPaid = -1;
                    }
                }
                ReadRow(row, pbucket, justPaid);
                info.rows.push_back(row);
            }
        }
    }
    if (c_bInvestProgress) {
        m_visible.swap(visible);
        if (!m_visible.count(m_idPaid))
            m_idPaid = -1;
    }
    info.strEmpty = IsNothingToResearch() ? "There is nothing to invest in: the waiting room has everything unlocked."
        : g_bInvestShowAll ? "There is nothing to build or research here."
        : "There is nothing to build or research here yet. Show all lists what comes later.";

    // When the selected one goes away, or another group shows, nothing takes its place, so that money doesn't go to something else by
    // mistake.
    info.iSelected = -1;
    bool bPointed = false;
    for (size_t i = 0; i < info.rows.size(); ++i) {
        if (info.rows[i].id == m_idSelected)
            info.iSelected = (int)i;
        if (info.rows[i].id == m_idPointed)
            bPointed = true;
    }
    if (info.iSelected == -1)
        m_idSelected = -1;
    if (!bPointed)
        m_idPointed = -1;

    IbucketIGC* pbucketSelected = FindBucket(m_idSelected);
    const int id = InvestDetailId(m_idSelected, m_idPointed, info.bLarge);
    ReadDetails(info, id == m_idSelected ? pbucketSelected : FindBucket(id));

    const Money moneyAll = pbucketSelected ? GetInvestment(pbucketSelected, false) : 0;
    const Money moneyPart = pbucketSelected ? GetInvestment(pbucketSelected, true) : 0;
    if (c_bInvestDetail && info.bLarge && pbucketSelected) {
        const Money left = pbucketSelected->GetPrice() - pbucketSelected->GetMoney();
        info.strPayLabel = InvestPayLabel(left, moneyAll, (PCC)FormatMoney(moneyAll)).c_str();
    }
    info.bCanInvest = moneyAll > 0;
    info.bCanPart = moneyPart > 0;
    info.strInvest = info.bCanInvest ? "Invest " + FormatMoney(moneyAll) : ZString("Invest");
    info.strPart = info.bCanPart ? "Add 10% (" + FormatMoney(moneyPart) + ")" : ZString("Add 10%");
}

void InvestPanelReader::InvestInSelected(bool bPart)
{
    if (c_bInvestProgress) {
        IbucketIGC* pbucket = VisibleBucket(m_idSelected);
        if (!pbucket || pbucket->GetPrice() <= 0 || GetInvestment(pbucket, bPart) <= 0)
            return;
        const Money before = trekClient.GetMoney();
        const Money left = pbucket->GetPrice() - pbucket->GetMoney();
        Ownership previous;
        if (c_bInvestSounds && GetInvestment(pbucket, bPart) >= left) {
            m_counts.clear();
            previous = TeamCount(pbucket);
            if (pbucket->GetBucketType() == OT_stationType)
                previous.base.Follow(false, previous.ids, 0.0f);
        }
        Invest(pbucket, bPart);
        const Money spent = before - trekClient.GetMoney();
        if (InvestCoins(spent, InvestSoundsEnabled()))
            trekClient.PlaySoundEffect(investSound);
        if (spent > 0) {
            if (previous.count >= 0 && spent >= left)
                m_watches[{ m_idSelected, InvestmentType(pbucket) }] = previous;
            m_bChanged = true;
            if (pbucket->GetMoney() >= pbucket->GetPrice()) {
                m_idPaid = m_idSelected;
                m_timePaid = Time::Now();
            }
        }
        return;
    }
    // what the button says can be a moment old, so this works it out again
    if (IbucketIGC* pbucket = FindBucket(m_idSelected))
        Invest(pbucket, bPart);
    m_bChanged = true;
}

void InvestPanelReader::Do(InvestAction action, int id, bool bOn)
{
    m_bChanged = true;
    if (action == InvestAction::Point) {
        if (InvestTick(m_idPointed, id, bOn, InvestSoundsEnabled()))
            trekClient.PlaySoundEffect(mouseoverSound);
        // the mouse can be on the next row before it leaves this one
        if (bOn)
            m_idPointed = id;
        else if (m_idPointed == id)
            m_idPointed = -1;
        return;
    }
    if (c_bInvestProgress) {
        if (!bOn || !VisibleBucket(id))
            return;
        const bool part = action == InvestAction::Part;
        const bool pay = InvestGesture(id, m_idSelected, action == InvestAction::Invest, part);
        m_idSelected = id;
        if (pay)
            InvestInSelected(part);
        return;
    }
    // A double click has to start on the row. One on the button that opens the panel would end on what comes up there.
    const bool bWasSelected = m_idSelected == id;
    m_idSelected = id;
    if (action == InvestAction::Part || (action == InvestAction::Invest && bWasSelected))
        InvestInSelected(action == InvestAction::Part);
}

void InvestPanelReader::ShowGroup(int iGroup)
{
    if (iGroup == g_iInvestGroup)
        return;
    g_iInvestGroup = iGroup;
    if (c_bInvestProgress) {
        m_visible.clear();
        m_idPaid = -1;
    }
    m_idSelected = -1;
    m_bChanged = true;
}

void InvestPanelReader::ToggleShowAll()
{
    g_bInvestShowAll = !g_bInvestShowAll;
    m_bChanged = true;
}

void InvestPanelReader::ToggleShowCompleted()
{
    g_bInvestShowCompleted = !g_bInvestShowCompleted;
    m_bChanged = true;
}

void InvestPanelReader::DoAction(const std::string& strAction)
{
    if (c_bLargeInvest && (strAction == "invest.large" || strAction == "invest.small")) {
        m_bLarge = strAction == "invest.large";
        m_bChanged = true;
    }
    else if (strAction == "invest.all")
        InvestInSelected(false);
    else if (strAction == "invest.part")
        InvestInSelected(true);
    else if (strAction == "invest.show.all")
        ToggleShowAll();
    else if (strAction == "invest.show.completed")
        ToggleShowCompleted();
    else if (strAction.compare(0, 13, "invest.group.") == 0)
        ShowGroup(atoi(strAction.c_str() + 13));
}
