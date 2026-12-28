#include "pch.h"
#include "console.h"
#include "scriptvalue.h"
#include "teleportpane.h"
#include "load.h"
#include "loadoutscreen.h"
#include "livebase.h"
#include "doorbuttons.h"
#include "doorhint.h"
#include "shipdoors.h"
#include "gamefeatures.h"
#include "training.h"
#include "sectorsight.h"
#include "gamecontrols.h"
#include "symbolpictures.h"
#include <baselook.h>
#include <flyingtext.h>

bool UsesHangarStart(MissionInfo* pmission)
{
    return pmission && trekClient.GetCore() && UsesHangarStart(IsFeatureOn(Feature::HangarCount), pmission->IsWaitingRoom(), Training::IsTraining());
}

float HangarSecondsLeft()
{
    if (!trekClient.MyMission() || !trekClient.GetCore() || Training::IsTraining())
        return 0.0f;
    return trekClient.GetSecondsToLaunch();
}

//////////////////////////////////////////////////////////////////////////////
//
// LiveBasePanel
//
//////////////////////////////////////////////////////////////////////////////

LiveBasePanel::LiveBasePanel(const LiveBaseInfo& info, const ShipClicked& fnShip) :
    m_pfDoors(new SimpleModifiableValue<float>((float)info.cDoors)),
    m_pfLitDoor(new SimpleModifiableValue<float>((float)info.litDoor)),
    m_pstrDoorHint(new SimpleModifiableValue<ZString>(info.strDoorHint)),
    m_pstrShipDoorLine(new SimpleModifiableValue<ZString>(ShipDoorLine(info.cDoors, info.litDoor).c_str())),
    m_pstrLaunchFrom(new SimpleModifiableValue<ZString>(info.strLaunchFrom)),
    m_pstrNotice(new SimpleModifiableValue<ZString>(info.strNotice)),
    m_pstrLooking(new SimpleModifiableValue<ZString>(info.strLooking)),
    m_pstrWarning(new SimpleModifiableValue<ZString>(info.strWarning)),
    m_pstrWarningButton(new SimpleModifiableValue<ZString>(info.strWarningButton)),
    m_pstrNoView(new SimpleModifiableValue<ZString>(info.strNoView)),
    m_pstrNoRadar(new SimpleModifiableValue<ZString>(info.strNoRadar)),
    m_pbProbeAsked(new SimpleModifiableValue<bool>(info.bProbeAsked)),
    m_pbViewButtons(new SimpleModifiableValue<bool>(info.bViewButtons)),
    m_pbCanFollow(new SimpleModifiableValue<bool>(info.bCanFollow)),
    m_pbFollows(new SimpleModifiableValue<bool>(info.bFollows)),
    m_pbFreeCamera(new SimpleModifiableValue<bool>(info.bFreeCamera)),
    m_pbNoticeUrgent(new SimpleModifiableValue<bool>(info.bNoticeUrgent)),
    m_pfRecipient(new SimpleModifiableValue<float>((float)info.orders.recipient)),
    m_pfVerb(new SimpleModifiableValue<float>((float)info.orders.verb)),
    m_pstrRecipient(new SimpleModifiableValue<ZString>(info.orders.strRecipient)),
    m_pstrOrderHint(new SimpleModifiableValue<ZString>(info.orders.strHint)),
    m_pbWingsOpen(new SimpleModifiableValue<bool>(info.orders.bWingsOpen)),
    m_ship(info.ship),
    m_plistShip(new ContainerList({})),
    m_pbShipsOpen(new SimpleModifiableValue<bool>(info.bShipsOpen)),
    m_pbShipJustTaken(new SimpleModifiableValue<bool>(info.bShipJustTaken)),
    m_pbOtherShips(new SimpleModifiableValue<bool>(false)),
    m_plistOffers(new ContainerList({})),
    m_fnShip(fnShip)
{
    for (int i = 0; i < c_maxLaunchSlots; ++i) {
        const DoorMark& mark = info.doorMarks[i];
        m_rgpfDoorX[i] = new SimpleModifiableValue<float>(mark.show ? roundf(mark.x) : -1.0f);
        m_rgpfDoorY[i] = new SimpleModifiableValue<float>(mark.show ? roundf(mark.y) : -1.0f);
    }
    for (size_t i = 0; i < c_cLiveLaunchBases; ++i) {
        m_rgpstrLaunchName[i] = new SimpleModifiableValue<ZString>(info.launch[i].strName);
        m_rgpstrLaunchState[i] = new SimpleModifiableValue<ZString>(info.launch[i].strState);
        m_rgpbLaunchWarning[i] = new SimpleModifiableValue<bool>(info.launch[i].bWarning);
    }
    for (int i = 0; i < c_cLiveVerbs; ++i)
        m_rgpbVerbOn[i] = new SimpleModifiableValue<bool>(info.orders.rgbVerbOn[i]);
    FillShip();
    SetOffers(info);
}

std::vector<std::string> LiveBasePanel::GetOrderActionNames()
{
    std::vector<std::string> names = { "order.wings" };
    for (int i = 0; i < c_cLiveRecipients; ++i)
        names.push_back("order.to." + std::to_string(i + 1));
    for (int i = 0; i < c_widMax; ++i)
        names.push_back("order.wing." + std::to_string(i + 1));
    for (int i = 0; i < c_cLiveVerbs; ++i)
        names.push_back("order.verb." + std::to_string(i + 1));
    return names;
}

void LiveBasePanel::FillShip()
{
    m_plistShip->RemoveAll();
    for (const LiveShipRow& row : m_ship) {
        m_plistShip->InsertAtEnd(new UiObjectContainer({
            { "Key", StringExposer::CreateStatic(row.strKey.c_str()) },
            { "Name", StringExposer::CreateStatic(row.strName.c_str()) },
            { "Text", StringExposer::CreateStatic(row.strText.c_str()) },
        }));
    }
}

void LiveBasePanel::FillOffers(const std::vector<LiveShipOffer>& offers, const LiveBaseInfo& info)
{
    // A sink from an old list cannot act on its replacement.
    const int pointed = m_quick->pointed;
    m_quick = std::make_shared<QuickList>();
    m_quick->pointed = pointed;
    m_quick->enabled = *m_ready;
    std::weak_ptr<QuickList> weak = m_quick;
    m_plistOffers->RemoveAll();
    m_offers.clear();
    for (const LiveShipOffer& offer : offers) {
        const OfferRow row = { offer.id, offer.strName,
            new SimpleModifiableValue<ZString>(offer.strPrice.c_str()), new SimpleModifiableValue<ZString>(offer.strNote.c_str()),
            new SimpleModifiableValue<bool>(offer.bNow), new SimpleModifiableValue<bool>(offer.bGray),
            new SimpleModifiableValue<bool>(false), new SimpleModifiableValue<bool>(false),
            new SimpleModifiableValue<float>(0), new SimpleModifiableValue<float>(0), new SimpleModifiableValue<float>(-1) };
        m_offers.push_back(row);
        const ShipClicked fnShip = m_fnShip;
        const int id = offer.id;
        const size_t index = m_quick->rows.size();
        m_quick->rows.push_back({ id, offer.bNow, offer.bGray });
        auto click = [weak, index, id, fnShip](bool take) {
            auto list = weak.lock();
            if (list && list->rows[index].id == id && (!take || list->preview == id)
                && QuickHullButton(list->rows[index], list->open, list->busy) && fnShip)
                fnShip(id);
            return true;
        };
        std::map<std::string, std::shared_ptr<Exposer>> fields = {
            { "Name", StringExposer::CreateStatic(offer.strName.c_str()) },
            { "Price", Expose<ZString>(row.pstrPrice) },
            { "Note", Expose<ZString>(row.pstrNote) },
            { "Now", Expose<bool>(row.pbNow) },
            { "Gray", Expose<bool>(row.pbGray) },
        };
        if (*m_ready) {
            auto found = info.previews.find(id);
            const LiveHullPreview preview = found == info.previews.end() ? LiveHullPreview() : found->second;
            const HullPicture picture = GetHullPicture(GetModeler(), preview.model);
            fields["Symbol"] = TypeExposer<std::string>::Create((PCC)preview.symbol);
            fields["Class picture"] = TypeExposer<std::string>::Create(picture.classPath);
            fields["Modern picture"] = TypeExposer<std::string>::Create(picture.modernPath);
            if (picture.classic)
                fields["Classic picture"] = TypeExposer<TRef<Image>>::Create(picture.classic);
            fields["Description"] = StringExposer::CreateStatic(preview.description);
            fields["Speed"] = Expose<float>(row.pfSpeed);
            fields["Hull"] = Expose<float>(row.pfHull);
            fields["Signature"] = Expose<float>(row.pfSignature);
            fields["Preview"] = Expose<bool>(row.pbPreview);
            fields["Can take"] = Expose<bool>(row.pbTake);
            fields["Enter"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([weak, id]() {
                auto list = weak.lock();
                if (list && list->open)
                    list->pointed = id;
                return true;
            }));
            fields["Take"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([click]() { return click(true); }));
            fields["Click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([click]() { return click(false); }));
        } else {
            fields["Click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fnShip, id]() {
                if (fnShip)
                    fnShip(id);
                return true;
            }));
        }
        m_plistOffers->InsertAtEnd(new UiObjectContainer(fields));
    }
}

void LiveBasePanel::SetOffers(const LiveBaseInfo& info)
{
    std::vector<LiveShipOffer> old;
    if (!*m_ready && c_bShipQuick) {
        for (const auto& offer : info.ships) {
            auto found = info.previews.find(offer.id);
            if (found == info.previews.end() || !found->second.locked)
                old.push_back(offer);
        }
    }
    const auto& offers = !*m_ready && c_bShipQuick ? old : info.ships;
    if (!m_quick->open)
        m_quick->pointed = -1;
    const bool bSame = m_quick->enabled == *m_ready && std::equal(m_offers.begin(), m_offers.end(), offers.begin(), offers.end(),
        [](const OfferRow& row, const LiveShipOffer& offer) { return row.id == offer.id && row.strName == offer.strName; });
    if (!bSame)
        FillOffers(offers, info);
    m_quick->open = info.bShipsOpen;
    m_quick->busy = info.bShipBusy;
    for (size_t i = 0; i < offers.size(); ++i)
        m_quick->rows[i] = { offers[i].id, offers[i].bNow, offers[i].bGray };
    const int index = QuickHullIndex(m_quick->rows, m_quick->pointed, *m_ready && info.bShipsOpen);
    m_quick->preview = index < 0 ? -1 : offers[index].id;
    for (size_t i = 0; i < m_offers.size(); ++i) {
        SetIfChanged<ZString>(m_offers[i].pstrPrice, offers[i].strPrice.c_str());
        SetIfChanged<ZString>(m_offers[i].pstrNote, offers[i].strNote.c_str());
        SetIfChanged<bool>(m_offers[i].pbNow, offers[i].bNow);
        SetIfChanged<bool>(m_offers[i].pbGray, offers[i].bGray);
        if (*m_ready) {
            const OfferRow& row = m_offers[i];
            SetIfChanged<bool>(row.pbPreview, (int)i == index);
            SetIfChanged<bool>(row.pbTake, QuickHullButton(m_quick->rows[i], info.bShipsOpen, info.bShipBusy));
            auto found = info.previews.find(row.id);
            if (found != info.previews.end()) {
                SetIfChanged<float>(row.pfSpeed, found->second.speed);
                SetIfChanged<float>(row.pfHull, found->second.hull);
                SetIfChanged<float>(row.pfSignature, found->second.signature);
            }
        }
    }
    SetIfChanged<bool>(m_pbOtherShips, std::any_of(offers.begin(), offers.end(), [&](const LiveShipOffer& offer) {
        auto found = info.previews.find(offer.id);
        return !offer.bNow && (found == info.previews.end() || !found->second.locked);
    }));
}

void LiveBasePanel::AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    map["Door count"] = Expose<float>(m_pfDoors);
    map["Lit door"] = Expose<float>(m_pfLitDoor);
    for (int i = 0; i < c_maxLaunchSlots; ++i) {
        const std::string name = "Door " + std::to_string(i + 1);
        map[name + " x"] = Expose<float>(m_rgpfDoorX[i]);
        map[name + " y"] = Expose<float>(m_rgpfDoorY[i]);
    }
    map["Door hint"] = Expose<ZString>(m_pstrDoorHint);
    map["Ship doors enabled"] = TypeExposer<bool>::Create(c_bShipDoors);
    map["Ship door line"] = Expose<ZString>(m_pstrShipDoorLine);
    map["Live launch from"] = Expose<ZString>(m_pstrLaunchFrom);
    map["Live notice"] = Expose<ZString>(m_pstrNotice);
    map["Live notice is urgent"] = Expose<bool>(m_pbNoticeUrgent);
    map["Live no view"] = Expose<ZString>(m_pstrNoView);
    map["Live looking"] = Expose<ZString>(m_pstrLooking);
    map["Live no radar"] = Expose<ZString>(m_pstrNoRadar);
    map["Live probe asked"] = Expose<bool>(m_pbProbeAsked);
    map["Live view buttons"] = Expose<bool>(m_pbViewButtons);
    map["Live can follow"] = Expose<bool>(m_pbCanFollow);
    map["Live follows"] = Expose<bool>(m_pbFollows);
    map["Live free camera"] = Expose<bool>(m_pbFreeCamera);
    for (size_t i = 0; i < c_cLiveLaunchBases; ++i) {
        const std::string strButton = "Live base " + std::to_string(i + 1);
        map[strButton] = Expose<ZString>(m_rgpstrLaunchName[i]);
        map[strButton + " state"] = Expose<ZString>(m_rgpstrLaunchState[i]);
        map[strButton + " warning"] = Expose<bool>(m_rgpbLaunchWarning[i]);
    }
    map["Live warning"] = Expose<ZString>(m_pstrWarning);
    map["Live warning button"] = Expose<ZString>(m_pstrWarningButton);
    map["Live ship"] = TypeExposer<TRef<ContainerList>>::Create(m_plistShip);
    if (c_bShipQuick && m_fnShip) {
        auto ready = m_ready;
        typedef std::function<bool()> Ready;
        map["Quick ships ready"] = TypeExposer<Ready>::Create(Ready([ready]() {
            *ready = true;
            return true;
        }));
    }
    map["Live ships"] = TypeExposer<TRef<ContainerList>>::Create(m_plistOffers);
    map["Live ships open"] = Expose<bool>(m_pbShipsOpen);
    map["Live ship just taken"] = Expose<bool>(m_pbShipJustTaken);
    map["Live other ships"] = Expose<bool>(m_pbOtherShips);
    // the names that flying/bar.lua has for them
    map["Recipient"] = Expose<float>(m_pfRecipient);
    map["Recipient name"] = Expose<ZString>(m_pstrRecipient);
    map["Verb"] = Expose<float>(m_pfVerb);
    map["Rock hint"] = Expose<ZString>(m_pstrOrderHint);
    map["Wings open"] = Expose<bool>(m_pbWingsOpen);
    for (int i = 0; i < c_cLiveVerbs; ++i)
        map["Verb on " + std::to_string(i + 1)] = Expose<bool>(m_rgpbVerbOn[i]);
    for (int i = 0; i < c_widMax; ++i)
        map["Wing " + std::to_string(i + 1)] = StringExposer::CreateStatic(ZString(c_pszWingName[i]));
}

void LiveBasePanel::SetInfo(const LiveBaseInfo& info)
{
    SetIfChanged<float>(m_pfDoors, (float)info.cDoors);
    SetIfChanged<float>(m_pfLitDoor, (float)info.litDoor);
    for (int i = 0; i < c_maxLaunchSlots; ++i) {
        const DoorMark& mark = info.doorMarks[i];
        SetIfChanged<float>(m_rgpfDoorX[i], mark.show ? roundf(mark.x) : -1.0f);
        SetIfChanged<float>(m_rgpfDoorY[i], mark.show ? roundf(mark.y) : -1.0f);
    }
    SetIfChanged<ZString>(m_pstrDoorHint, info.strDoorHint);
    SetIfChanged<ZString>(m_pstrShipDoorLine, ShipDoorLine(info.cDoors, info.litDoor).c_str());
    SetIfChanged<ZString>(m_pstrLaunchFrom, info.strLaunchFrom);
    SetIfChanged<ZString>(m_pstrNotice, info.strNotice);
    SetIfChanged<ZString>(m_pstrNoView, info.strNoView);
    SetIfChanged<ZString>(m_pstrLooking, info.strLooking);
    SetIfChanged<ZString>(m_pstrNoRadar, info.strNoRadar);
    SetIfChanged<bool>(m_pbProbeAsked, info.bProbeAsked);
    SetIfChanged<bool>(m_pbViewButtons, info.bViewButtons);
    SetIfChanged<bool>(m_pbCanFollow, info.bCanFollow);
    SetIfChanged<bool>(m_pbFollows, info.bFollows);
    SetIfChanged<bool>(m_pbFreeCamera, info.bFreeCamera);
    SetIfChanged<bool>(m_pbNoticeUrgent, info.bNoticeUrgent);
    for (size_t i = 0; i < c_cLiveLaunchBases; ++i) {
        SetIfChanged<ZString>(m_rgpstrLaunchName[i], info.launch[i].strName);
        SetIfChanged<ZString>(m_rgpstrLaunchState[i], info.launch[i].strState);
        SetIfChanged<bool>(m_rgpbLaunchWarning[i], info.launch[i].bWarning);
    }
    SetIfChanged<ZString>(m_pstrWarning, info.strWarning);
    SetIfChanged<ZString>(m_pstrWarningButton, info.strWarningButton);
    SetIfChanged<float>(m_pfRecipient, (float)info.orders.recipient);
    SetIfChanged<float>(m_pfVerb, (float)info.orders.verb);
    SetIfChanged<ZString>(m_pstrRecipient, info.orders.strRecipient);
    SetIfChanged<ZString>(m_pstrOrderHint, info.orders.strHint);
    SetIfChanged<bool>(m_pbWingsOpen, info.orders.bWingsOpen);
    for (int i = 0; i < c_cLiveVerbs; ++i)
        SetIfChanged<bool>(m_rgpbVerbOn[i], info.orders.rgbVerbOn[i]);
    if (!(m_ship == info.ship)) {
        m_ship = info.ship;
        FillShip();
    }
    SetOffers(info); // before it opens
    SetIfChanged<bool>(m_pbShipsOpen, info.bShipsOpen);
    SetIfChanged<bool>(m_pbShipJustTaken, info.bShipJustTaken);
}

//////////////////////////////////////////////////////////////////////////////
//
// LiveBaseReader
//
//////////////////////////////////////////////////////////////////////////////

static const float c_secondsNotice = 7.0f;

static bool g_bMovingQuietly = false;

static int g_idAskedSector = c_noLiveSector;    // see AskToLook
static int g_idAskedShip = -1;

static Time g_timeDockingLogged(0);     // not in the reader, as coming back from the loadout makes a new one

static int GetSectorID(IclusterIGC* pcluster)
{
    return pcluster ? (int)pcluster->GetObjectID() : c_noLiveSector;
}

static ZString GetBaseAndSector(IstationIGC* pstation)
{
    return ZString(pstation->GetName()) + " in " + pstation->GetCluster()->GetName();
}

// There is none for a moment while launching
static IstationIGC* GetOurBase()
{
    IstationIGC* pstation = trekClient.GetShip() ? trekClient.GetShip()->GetStation() : NULL;
    return pstation && pstation->GetCluster() ? pstation : NULL;
}

// The base in a sector that a click on the map moves us to, or null. We can launch a ship from it, and if there are more, it is one that
// keeps ours. HasOtherBase, which the old map uses, takes the same ones. The server also takes those without a ship for us.
static IstationIGC* FindBaseToMoveTo(IclusterIGC* pcluster)
{
    return HasOtherBase(pcluster) ? FindLaunchBase(pcluster) : NULL;
}

static int GetHullID()
{
    const IhullTypeIGC* phull = trekClient.GetShip()->GetBaseHullType();
    return phull ? (int)phull->GetObjectID() : -1;
}

// The hull and every part with its place and amount, which is all that a launch sends to the server
static std::vector<int> ReadLoadout()
{
    std::vector<std::vector<int>> parts;
    for (PartLinkIGC* plink = trekClient.GetShip()->GetParts()->first(); plink != NULL; plink = plink->next()) {
        IpartIGC* ppart = plink->data();
        parts.push_back({ (int)ppart->GetEquipmentType(), (int)ppart->GetMountID(), (int)ppart->GetPartType()->GetObjectID(), (int)ppart->GetAmount() });
    }
    std::sort(parts.begin(), parts.end());
    std::vector<int> loadout = { GetHullID() };
    for (const std::vector<int>& part : parts)
        loadout.insert(loadout.end(), part.begin(), part.end());
    return loadout;
}

static std::string GetShipName()
{
    const IhullTypeIGC* phull = trekClient.GetShip()->GetBaseHullType();
    return phull ? phull->GetName() : "";
}

static bool IsAboard()
{
    return trekClient.GetShip()->GetParentShip() != NULL;
}

// The keys are those of the parts in flight. The ship of someone we are aboard has none for us, and maybe no parts that we know of.
static std::vector<LiveShipRow> ReadShip()
{
    std::vector<LiveShipRow> rows;
    IshipIGC* pship = trekClient.GetShip()->GetSourceShip();
    const IhullTypeIGC* phull = pship->GetBaseHullType();
    if (!phull)
        return rows;

    const bool bOurs = !IsAboard();
    auto fnAdd = [&](EquipmentType et, Mount mount, const std::string& strKey) {
        IpartIGC* ppart = pship->GetMountedPart(et, mount);
        if (!ppart)
            return false;
        const ObjectType type = ppart->GetObjectType();
        const bool bCounts = type == OT_pack || IlauncherIGC::IsLauncher(type);
        rows.push_back({ bOurs ? strKey : "", (const char*)ppart->GetPartType()->GetName(), bCounts ? std::to_string((int)ppart->GetAmount()) : "" });
        return true;
    };

    const Mount cFixed = phull->GetMaxFixedWeapons();
    for (Mount mount = 0; mount < phull->GetMaxWeapons(); ++mount) {
        const bool bTurret = mount >= cFixed;
        const std::string strKey = !bTurret && mount < 4 ? std::to_string(mount + 1) : "";
        if (!fnAdd(ET_Weapon, mount, strKey) && bOurs && !bTurret && phull->GetPartMask(ET_Weapon, mount))
            rows.push_back({ strKey, "No weapon", "" });
        else if (bTurret && !rows.empty() && pship->GetMountedPart(ET_Weapon, mount))
            rows.back().strText = pship->GetGunner(mount) ? pship->GetGunner(mount)->GetName() : "No gunner";
    }
    static const struct { EquipmentType et; const char* szKey; } c_mounts[] = {
        { ET_Magazine, "5" }, { ET_ChaffLauncher, "6" }, { ET_Shield, "7" }, { ET_Cloak, "8" }, { ET_Afterburner, "9" }, { ET_Dispenser, "0" },
    };
    for (const auto& mount : c_mounts)
        fnAdd(mount.et, 0, mount.szKey);

    if (bOurs && !phull->HasCapability(c_habmLifepod)) {
        int cUsed = 0;
        for (Mount mount = -c_maxCargo; mount < 0; ++mount)
            cUsed += pship->GetMountedPart(NA, mount) != NULL;
        rows = FitLiveShipRows(rows, c_cLiveShipRows - 1);
        rows.push_back({ "", "Cargo", GetLiveCargoText(cUsed, c_maxCargo) });
    }
    return FitLiveShipRows(rows, c_cLiveShipRows);
}

LiveBaseReader::~LiveBaseReader()
{
    if (m_move.IsGoing() || m_shipChange.IsGoing())
        g_bMovingQuietly = false;
}

bool LiveBaseReader::IsMovingQuietly()
{
    return g_bMovingQuietly;
}

bool LiveBaseReader::Update(float dt)
{
    if (!HangarLaunchOpen(HangarSecondsLeft())) {
        m_bLaunchAfter = false;
        m_bLaunchNow = false;
    }
    IstationIGC* pstation = GetOurBase();
    if (!pstation || !trekClient.IsInGame())
        return false;

    m_secondsNotice -= dt;
    UpdateMove(pstation, dt);
    UpdateShipChange(dt);
    UpdateShips(pstation, dt);
    UpdateView(pstation, dt);
    UpdateWarning(dt);
    m_guardWarning.Update(dt);
    UpdateLaunchBases(pstation, dt);

    // The game is locked until the server has launched us. If it ends while we are still here, it kept us: it never sends out a ship with
    // less than what we asked for.
    if (m_bLaunching && !trekClient.IsLockedDown()) {
        m_bLaunching = false;
        ShowProblem("This base can't supply all of your ship, so you haven't launched. Look at Ship and parts.");
    }

    if (!m_bLaunchAfter || m_move.IsGoing() || m_shipChange.IsGoing())
        return false;
    m_bLaunchAfter = false;
    m_bLaunchNow = true;
    return true;
}

void LiveBaseReader::UpdateMove(IstationIGC* pstation, float dt)
{
    const LiveMove move = m_move.Update(pstation->GetObjectID(), GetHullID(), trekClient.IsLockedDown(), dt);
    if (move == LiveMove::None || move == LiveMove::Going)
        return;

    g_bMovingQuietly = false;
    if (move == LiveMove::Slow) {
        // the usual box, which goes away with the lock
        GetWindow()->StartLockDown(trekClient.GetLockDownReason());
        return;
    }

    const bool bSameLoadout = ReadLoadout() == m_loadoutBefore;
    m_strNotice = (GetLiveMoveText(move, m_strMoveTo, m_strMoveFrom, m_strShipBefore, GetShipName())
        + (m_bLaunchAfter ? GetLiveNoLaunchText(move, bSameLoadout) : "")).c_str();
    m_bNoticeUrgent = move != LiveMove::Arrived || (m_bLaunchAfter && !bSameLoadout);
    m_secondsNotice = m_bNoticeUrgent ? c_secondsNotice * 2.0f : c_secondsNotice;
    if (!MayLaunchAfterMove(move, bSameLoadout))
        m_bLaunchAfter = false; // not from another base or in another ship than they thought
    if (move == LiveMove::Failed)
        trekClient.PlaySoundEffect(errorSound);
    debugf("Live base: %s\n", (PCC)m_strNotice);
}

void LiveBaseReader::UpdateShipChange(float dt)
{
    const LiveShipChange change = m_shipChange.Update(trekClient.IsLockedDown(), dt);
    if (change == LiveShipChange::None || change == LiveShipChange::Going)
        return;

    g_bMovingQuietly = false;
    if (change == LiveShipChange::Slow) {
        GetWindow()->StartLockDown(trekClient.GetLockDownReason());
        return;
    }

    const std::string strNotice = GetLiveShipChangeText(change, m_strShipWanted, GetShipName(), m_bLaunchAfter);
    m_secondsLaunchBases = 0.0f; // others may keep this ship
    if (change == LiveShipChange::Done) {
        m_strNotice = strNotice.c_str();
        m_bNoticeUrgent = false;
        m_secondsNotice = c_secondsNotice;
        trekClient.PlaySoundEffect(mountSound);
    }
    else {
        m_bLaunchAfter = false; // not with less than they picked
        ShowProblem(strNotice.c_str());
    }
    debugf("Live base: %s\n", (PCC)m_strNotice);
}

void LiveBaseReader::OpenShips()
{
    if (IsAboard()) {
        // the server only changes the ship of someone who has one, and the loadout leaves this one first
        GetWindow()->SetViewMode(TrekWindow::vmLoadout);
        return;
    }
    if (!m_shipList.OnClick())
        return;
    OnTechTreeChanged(); // the parts that a ship last had can be others by now
}

void LiveBaseReader::OnTechTreeChanged()
{
    m_shipCosts.clear();
    m_previews.clear();
    m_secondsShips = 0.0f;
}

static LiveHullPreview ReadPreview(const IhullTypeIGC* phull, IshipIGC* pship)
{
    LiveHullPreview preview;
    preview.model = phull->GetModelName();
    const std::string symbol = GetFleetFile(GetFleetSymbol(phull->GetIconName()));
    preview.symbol = symbol.empty() ? "" : ("flying/symbols/" + symbol + ".png").c_str();
    preview.description = phull->GetDescription();
    if (pship && pship->GetBaseHullType() == phull) {
        const ShipStatistics stats = GetShipStatistics(pship->GetHullType(), pship->GetMass(), pship->GetSignature());
        preview.speed = stats.maxSpeed;
        preview.hull = stats.hitPoints;
        preview.signature = stats.signature;
    } else {
        preview.speed = phull->GetMaxSpeed();
        preview.hull = phull->GetHitPoints();
    }
    return preview;
}

// The same ships and prices as in the loadout.
void LiveBaseReader::UpdateShips(IstationIGC* pstation, float dt)
{
    // a panel that opens or closes with a key, or a way into another ship
    const OverlayMask om = GetWindow()->GetOverlayFlags() & c_omNewBasePanels;
    if (om != m_omBefore || IsAboard() || trekClient.IsLockedDown())
        m_shipList.Close();
    m_omBefore = om;
    m_shipList.Update(dt);
    if (!m_shipList.IsOpen())
        return;

    m_secondsShips -= dt;
    if (m_secondsShips > 0.0f)
        return;
    m_secondsShips = 0.5f;
    IhullTypeIGC* phullNow = const_cast<IhullTypeIGC*>(trekClient.GetShip()->GetBaseHullType());
    m_ships.clear();
    for (const ShipOffer& offer : GetShipOffers(pstation, phullNow, c_bShipQuick)) {
        LiveShipOffer ship;
        ship.id = offer.phull->GetObjectID();
        ship.strName = offer.phull->GetName();
        ship.bNow = offer.phull == phullNow;
        if (ship.bNow) {
            ship.strNote = "Flying now";
            if (c_bShipQuick)
                m_previews[ship.id] = ReadPreview(phullNow, trekClient.GetShip()->GetSourceShip());
        } else if (!offer.strUnlock.IsEmpty()) {
            ship.bGray = true;
            ship.strNote = offer.strUnlock;
            m_previews[ship.id] = ReadPreview(offer.phull, nullptr);
            m_previews[ship.id].locked = true;
            m_shipCosts.erase(ship.id);
        } else {
            auto found = m_shipCosts.find(ship.id);
            if (found == m_shipCosts.end()) {
                IshipIGC* pship = CreateShipToBuy(pstation, offer.phull);
                found = m_shipCosts.insert({ ship.id, pship->GetValue() }).first;
                if (c_bShipQuick)
                    m_previews[ship.id] = ReadPreview(offer.phull, pship);
                pship->Terminate();
                pship->Release();
            }
            const LoadoutChoice choice = GetShipChoice(ship.id, offer.phull->GetName(), found->second, GetShortfall(found->second), false, "");
            ship.strPrice = choice.strPrice;
            ship.strNote = choice.strNote;
            ship.bGray = choice.bShort;
        }
        m_ships.push_back(ship);
    }
}

// What the loadout does for "Buy ship" (Purchase in loadoutscreen.cpp). The server puts out whoever asks for a ship that they can't pay, so
// what we are short is worked out again with the ship that we ask for.
void LiveBaseReader::TakeShip(int idHull)
{
    IstationIGC* pstation = GetOurBase();
    IhullTypeIGC* phull = trekClient.m_pCoreIGC->GetHullType(idHull);
    if (!m_shipList.IsOpen() || !pstation || !phull || trekClient.IsLockedDown() || phull == trekClient.GetShip()->GetBaseHullType())
        return;
    m_shipList.OnTaken();
    if (IsAboard() || !IsSoldAt(pstation, phull)) {
        ShowProblem(("You can't have the " + std::string(phull->GetName()) + " now.").c_str());
        return;
    }
    if (pstation->GetSide() != trekClient.GetSide() && trekClient.GetShip()->GetChildShips()->n() != 0) {
        // the server would fill up the ship that we have, and launch it
        ShowProblem("You can't change ship at an ally's base while someone is aboard yours.");
        return;
    }

    IshipIGC* pship = CreateShipToBuy(pstation, phull);
    const Money shortfall = GetShortfall(pship->GetValue());
    if (pship->GetBaseHullType() != phull)
        ShowProblem(("You can't have the " + std::string(phull->GetName()) + " now.").c_str());
    else if (shortfall > 0)
        ShowProblem("You are " + FormatMoney(shortfall) + " short for the " + phull->GetName() + ".");
    else {
        m_strShipWanted = phull->GetName();
        m_strNotice = GetLiveShipChangeText(LiveShipChange::Going, m_strShipWanted, "", false).c_str();
        m_bNoticeUrgent = false;
        m_shipChange.Start();
        g_bMovingQuietly = true;
        debugf("Live base: taking a %s for $%d\n", phull->GetName(), (int)pship->GetValue());
        trekClient.RememberShip(pship, true);
        trekClient.BuyLoadout(pship, false);
    }
    pship->Terminate();
    pship->Release();
}

void LiveBaseReader::UpdateView(IstationIGC* pstation, float dt)
{
    if ((int)pstation->GetObjectID() != m_idStation) {
        // The server stops telling us about the sector that it showed when we change base, so ask again if it's the same one
        if (m_idStation != -1 && trekClient.GetViewCluster() == pstation->GetCluster())
            trekClient.RequestViewCluster(NULL);
        m_view = LiveViewRequest();
        m_idStation = pstation->GetObjectID();
        m_idLooking = c_noLiveSector;
        m_launchBases.Clear();
        m_launchIds.clear();
        m_secondsLaunchBases = 0.0f;
    }

    LookAsAsked(pstation);
    const int idWanted = m_idLooking != c_noLiveSector ? m_idLooking : GetSectorID(pstation->GetCluster());
    const int idAsk = m_view.Update(GetSectorID(trekClient.GetViewCluster()), idWanted, dt);
    if (idAsk != c_noLiveSector) {
        trekClient.RequestViewCluster(trekClient.m_pCoreIGC->GetCluster(idAsk),
            m_idShipToShow != -1 ? trekClient.m_pCoreIGC->GetShip(m_idShipToShow) : NULL);
        m_idShipToShow = -1;
    }

    // It can take long for our own base, and then we go on asking. For another sector we go back to our base, unless the map only looks.
    m_wait.Update(GetSectorID(trekClient.GetViewCluster()), idWanted, dt);
    LogDocking(idWanted);
    if (m_idLooking != c_noLiveSector && m_wait.IsLong() && !GetWindow()->IsMapAtLook()) {
        IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(m_idLooking);
        m_strNotice = "You can't see " + ZString(pcluster ? pcluster->GetName() : "that sector") + " now. This is your base again.";
        m_bNoticeUrgent = true;
        m_secondsNotice = c_secondsNotice;
        m_idLooking = c_noLiveSector;
        debugf("Live base: %s\n", (PCC)m_strNotice);
    }
}

// Once per docking: how long it took from the server's message until the sector was on the screen with no "Loading out ship...." over it
void LiveBaseReader::LogDocking(int idWanted)
{
    const Time timeDocked = trekClient.GetShip()->GetLastTimeDocked();
    if (timeDocked == g_timeDockingLogged || !trekClient.m_fm.IsConnected())
        return;

    IclusterIGC* pcluster = trekClient.GetViewCluster();
    const bool bReady = pcluster && GetSectorID(pcluster) == idWanted && !trekClient.IsLockedDown();
    if (bReady && m_bSectorReady) { // so the frame before this one has drawn it
        g_timeDockingLogged = timeDocked;
        debugf("Live base: %s is on the screen %.2f s after docking\n", pcluster->GetName(), Time::Now() - timeDocked);
    }
    m_bSectorReady = bReady;
}

void LiveBaseReader::AskToLook(IclusterIGC* pcluster, ImodelIGC* pmodel)
{
    g_idAskedSector = GetSectorID(pcluster);
    g_idAskedShip = pmodel && pmodel->GetObjectType() == OT_ship ? (int)pmodel->GetObjectID() : -1;
}

void LiveBaseReader::LookAsAsked(IstationIGC* pstation)
{
    if (g_idAskedSector == c_noLiveSector)
        return;
    IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(g_idAskedSector);
    IshipIGC* pship = g_idAskedShip != -1 ? trekClient.m_pCoreIGC->GetShip(g_idAskedShip) : NULL;
    g_idAskedSector = c_noLiveSector;
    if (!pcluster)
        return;
    m_idLooking = pcluster == pstation->GetCluster() ? c_noLiveSector : GetSectorID(pcluster);
    m_idShipToShow = -1;
    if (pcluster != trekClient.GetViewCluster())
        m_idShipToShow = pship ? (int)pship->GetObjectID() : -1; // the server says where it is, if we see it
    else if (pship && pship->GetCluster() == pcluster && pship->SeenBySide(trekClient.GetSide()))
        GetWindow()->PositionCommandView(&pship->GetPosition(), 2.0f);
}

// Empty if there are more, or none
static std::string GetOnlyBaseOfOurs(IclusterIGC* pcluster)
{
    std::string strName;
    for (StationLinkIGC* plink = pcluster->GetStations()->first(); plink != NULL; plink = plink->next()) {
        IstationIGC* pstation = plink->data();
        if (pstation->GetSide() != trekClient.GetSide() || pstation->GetStationType()->HasCapability(c_sabmPedestal))
            continue;
        if (!strName.empty())
            return "";
        strName = pstation->GetName();
    }
    return strName;
}

// The same warnings as on the map, except that ships are fighting, which is most of the time
void LiveBaseReader::UpdateWarning(float dt)
{
    std::vector<LiveWarning> warnings;
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL; plink = plink->next()) {
        IclusterIGC* pcluster = plink->data();
        const ClusterWarning cw = IsClusterKnown(pcluster) ? GetClusterWarning(pcluster) : c_cwNoThreat;
        const WarningMark mark = GetWarningMark(cw);
        if (mark != WarningMark::None && mark != WarningMark::Combat)
            warnings.push_back({ GetSectorID(pcluster), (int)cw });
    }
    const int idBefore = m_idWarning;
    const LiveWarning& warning = m_warnings.Update(warnings, dt);
    m_idWarning = warning.idSector;
    IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(m_idWarning);
    m_strWarning = pcluster ? GetLiveWarningText(GetClusterWarningText((ClusterWarning)warning.threat), GetOnlyBaseOfOurs(pcluster),
        pcluster->GetName()).c_str() : "";
    if (m_idWarning != idBefore && pcluster)
        debugf("Live base: %s\n", (PCC)m_strWarning);
}

// The ones on the buttons. Someone aboard another ship has none, because moving would take them out of it.
std::vector<int> LiveBaseReader::FindLaunchBases(IstationIGC* pstation)
{
    std::vector<std::pair<int, int>> links;
    for (WarpLinkIGC* plink = trekClient.m_pCoreIGC->GetWarps()->first(); plink != NULL; plink = plink->next()) {
        IwarpIGC* pwarpTo = plink->data()->GetDestination();
        if (pwarpTo && pwarpTo->GetCluster() && plink->data()->GetCluster())
            links.push_back({ GetSectorID(plink->data()->GetCluster()), GetSectorID(pwarpTo->GetCluster()) });
    }
    const std::map<int, int> jumps = GetLiveJumps(GetSectorID(pstation->GetCluster()), links);

    std::vector<LiveOtherBase> bases;
    for (ClusterLinkIGC* plink = trekClient.m_pCoreIGC->GetClusters()->first(); plink != NULL && !IsAboard(); plink = plink->next()) {
        IclusterIGC* pcluster = plink->data();
        IstationIGC* pstationThere = pcluster != pstation->GetCluster() ? FindBaseToMoveTo(pcluster) : NULL;
        if (!pstationThere)
            continue;
        const ClusterWarning cw = GetClusterWarning(pcluster);
        const auto found = jumps.find(GetSectorID(pcluster));
        bases.push_back({ (int)pstationThere->GetObjectID(), GetWarningMark(cw) == WarningMark::Station ? (int)cw : 0,
            found != jumps.end() ? found->second : 1000, GetBaseShips(pstationThere) == BaseShips::OwnShip });
    }
    return m_launchBases.Update(bases);
}

void LiveBaseReader::UpdateLaunchBases(IstationIGC* pstation, float dt)
{
    // one that is gone goes at once, because the script counts on the first ones being there
    const auto iterGone = std::remove_if(m_launchIds.begin(), m_launchIds.end(),
        [](int id) { return trekClient.m_pCoreIGC->GetStation(id) == NULL; });
    if (iterGone != m_launchIds.end()) {
        m_launchIds.erase(iterGone, m_launchIds.end());
        m_secondsLaunchBases = 0.0f;
    }

    m_secondsLaunchBases -= dt;
    if (m_secondsLaunchBases <= 0.0f && !m_move.IsGoing()) {
        m_secondsLaunchBases = 0.5f;
        m_launchIds = FindLaunchBases(pstation);
        m_strNoLaunch = GetNoLaunchHereText(GetBaseShips(pstation));
    }
    m_guard.Update(m_launchIds, dt);
}

void LiveBaseReader::ShowProblem(const char* szNotice)
{
    m_strNotice = szNotice;
    m_bNoticeUrgent = true;
    m_secondsNotice = c_secondsNotice;
    trekClient.PlaySoundEffect(errorSound);
}

void LiveBaseReader::LaunchFrom(size_t iButton)
{
    const int idStation = m_guard.GetStation(iButton);
    if (idStation == -1) {
        ShowProblem("The launch buttons just changed. Click again.");
        return;
    }
    // what the button says can be half a second old
    IstationIGC* pstation = trekClient.m_pCoreIGC->GetStation(idStation);
    if (!pstation || !pstation->GetCluster() || pstation == GetOurBase() || pstation->GetSide() != trekClient.GetSide()
        || IsAboard() || GetBaseShips(pstation) != BaseShips::OwnShip) {
        ShowProblem("You can't launch from there now. You are still in your base.");
        m_secondsLaunchBases = 0.0f;
        return;
    }
    StartMove(pstation);
    m_bLaunchAfter = true; // Update launches when the server has moved us with our ship
    m_strNotice = ("Launching from " + m_strMoveTo + "...").c_str();
}

// The same request as from the old map (AttemptTeleportTo in sectormap.cpp), and the same lock until the server has answered
void LiveBaseReader::StartMove(IstationIGC* pstation)
{
    m_strMoveTo = (PCC)GetBaseAndSector(pstation);
    m_strMoveFrom = (PCC)GetBaseAndSector(trekClient.GetShip()->GetStation());
    m_strShipBefore = GetShipName();
    m_bLaunchAfter = false;
    m_strNotice = GetLiveMoveText(LiveMove::Going, m_strMoveTo, m_strMoveFrom, m_strShipBefore, m_strShipBefore).c_str();
    m_bNoticeUrgent = false;
    m_move.Start(pstation->GetObjectID(), GetHullID());
    m_loadoutBefore = ReadLoadout();
    g_bMovingQuietly = true;

    trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
    BEGIN_PFM_CREATE(trekClient.m_fm, pfmDocked, C, DOCKED)
    END_PFM_CREATE
    pfmDocked->stationID = pstation->GetObjectID();

    trekClient.StartLockDown("Teleporting to " + ZString(pstation->GetName()) + "....", BaseClient::lockdownTeleporting);
    GetWindow()->TurnOffOverlayFlags(ofTeleportPane);
    debugf("Live base: moving to %s\n", m_strMoveTo.c_str());
}

// With the teleport panel open, a click on a base of ours moves us in any case
LiveMapClick LiveBaseReader::GetClick(IclusterIGC* pcluster) const
{
    IstationIGC* pstation = GetOurBase();
    const bool bHome = pstation && pcluster == pstation->GetCluster();
    switch (GetBaseMapUse(pstation != NULL, trekClient.IsLockedDown(), bHome)) {
    case BaseMapUse::Ignore:
        return LiveMapClick::None;
    case BaseMapUse::Home:
        return LiveMapClick::Home;
    case BaseMapUse::Look:
        return LiveMapClick::Look;
    case BaseMapUse::Old:
        break;
    }

    const bool bPickingRock = GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid();
    const bool bOnlyLooks = GetWindow()->ShowsOtherSectors() && !(GetWindow()->GetOverlayFlags() & ofTeleportPane)
        && (GetWindow()->IsMapAtLook() || bPickingRock);
    return GetLiveMapClick(trekClient.IsLockedDown(), bHome, FindBaseToMoveTo(pcluster) != NULL, IsAboard(),
        bOnlyLooks);
}

bool LiveBaseReader::ChooseSector(IclusterIGC* pcluster)
{
    IstationIGC* pstation = GetOurBase();
    if (!pstation || trekClient.IsLockedDown())
        return true;
    // picking a rock for a new base only shows the sector. The teleport panel moves us, and out of someone's ship too
    if (GetWindow()->ShowsOtherSectors() && !(GetWindow()->GetOverlayFlags() & ofTeleportPane)) {
        GoToSector(pcluster);
        return true;
    }
    if (GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid()
        || (IsAboard() && (GetWindow()->GetOverlayFlags() & ofTeleportPane) && HasOtherBase(pcluster)))
        return false;
    GoToSector(pcluster);
    return true;
}

// The map's line asks the same. Someone aboard another ship only moves with a click while the teleport panel is open, so without it there is
// nothing to say.
void LiveBaseReader::SayWhyNoMove(IclusterIGC* pcluster)
{
    const ZString strWhyNot = GetWindow()->IsMapAtLook() ? ZString() : GetClickProblem(pcluster);
    if (strWhyNot.IsEmpty())
        return;
    m_strNotice = strWhyNot + ". This only shows you " + pcluster->GetName() + ".";
    m_bNoticeUrgent = false;
    m_secondsNotice = c_secondsNotice;
}

void LiveBaseReader::GoToSector(IclusterIGC* pcluster)
{
    switch (GetClick(pcluster)) {
    case LiveMapClick::Home:
        m_idLooking = c_noLiveSector;
        GetWindow()->SetMapAtLook(false);
        break;
    case LiveMapClick::Look:
        m_idLooking = GetSectorID(pcluster);
        SayWhyNoMove(pcluster);
        break;
    case LiveMapClick::Move:
        StartMove(FindBaseToMoveTo(pcluster));
        break;
    default:
        break;
    }
}

void LiveBaseReader::ReadMap(SectorMapInfo& map, IstationIGC* pstation) const
{
    if (!map.bOpen)
        return;

    const bool bPickingRock = GetWindow()->GetInvestAsteroid() || GetWindow()->GetCommandAsteroid();
    const bool bAboard = IsAboard();
    if (!c_bBaseLooks && !bPickingRock && map.version != m_versionMap) {
        // it was just read, and the teleport panel has these rings already
        for (MapSector& sector : map.sectors) {
            IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(sector.id);
            sector.bRing = sector.bRing || (pcluster && !bAboard && HasOtherBase(pcluster));
        }
    }

    if (trekClient.IsLockedDown()) {
        map.strHint = ""; // a click does nothing now
        return;
    }
    if (bPickingRock || (!c_bBaseLooks && (GetWindow()->GetOverlayFlags() & ofTeleportPane)))
        return;
    IclusterIGC* pclusterLooking = trekClient.m_pCoreIGC->GetCluster(m_idLooking);
    if (c_bBaseLooks) {
        map.strHint = BaseLookHint(false, pclusterLooking ? pclusterLooking->GetName() : "", pstation->GetCluster()->GetName(), c_bBaseLooks,
            GetMoveKeyName()).c_str();
        return;
    }
    IclusterIGC* pclusterPointed = map.iPointed != -1 ? trekClient.m_pCoreIGC->GetCluster(map.sectors[map.iPointed].id) : NULL;
    IstationIGC* pstationThere = pclusterPointed ? FindBaseToMoveTo(pclusterPointed) : NULL;
    const bool bCanMove = std::any_of(map.sectors.begin(), map.sectors.end(), [](const MapSector& sector) { return sector.bRing; });
    if (GetWindow()->ShowsOtherSectors()) {
        // the same as the click asks
        LiveMapLine line;
        line.strHome = pstation->GetCluster()->GetName();
        line.strLooking = pclusterLooking ? pclusterLooking->GetName() : "";
        line.strPointed = map.bPointed && pclusterPointed ? pclusterPointed->GetName() : "";
        line.click = map.bPointed && pclusterPointed ? GetClick(pclusterPointed) : LiveMapClick::None;
        line.strLosesShip = pstationThere && !CanKeepCurrentShip(pstationThere) ? GetShipName() : "";
        line.bAtLook = GetWindow()->IsMapAtLook();
        line.strWhyNoMove = pclusterPointed && !line.bAtLook ? (PCC)GetClickProblem(pclusterPointed) : "";
        line.bCanMove = bCanMove && !bAboard;
        map.strHint = GetLiveMapLine(line).c_str();
        return;
    }
    map.strHint = GetLiveMapHint(pclusterLooking ? pclusterLooking->GetName() : "", pstation->GetCluster()->GetName(),
        pstationThere != NULL, pstationThere && !CanKeepCurrentShip(pstationThere) ? GetShipName() : "", bAboard, bCanMove).c_str();
    if (!pstationThere && pclusterPointed) {
        const ZString strWhyNot = GetClickProblem(pclusterPointed);
        if (!strWhyNot.IsEmpty())
            map.strHint = strWhyNot;
    }
}

void LiveBaseReader::ReadOrders(LiveOrders& orders) const
{
    ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
    if (!pconsole || !pconsole->GetConsoleData())
        return;
    OrderValues values;
    pconsole->GetConsoleData()->ReadOrders(values);
    orders.recipient = values.recipient;
    orders.strRecipient = values.strRecipient;
    orders.verb = values.verb;
    std::copy(std::begin(values.rgbVerbOn), std::end(values.rgbVerbOn), orders.rgbVerbOn);
    auto fnIs = [&values](CommandID cid) { return values.verb == cid - c_cidAttack; };
    orders.strHint = (GetRockHint(fnIs(c_cidBuild), fnIs(c_cidMine), values.bBuildsAnywhere)
        + GetTargetHint(fnIs(c_cidAttack), fnIs(c_cidCapture), fnIs(c_cidPickup))).c_str();
    orders.bWingsOpen = m_bWingsOpen;
}

// What the same button does in the command view (flyingpanels.cpp)
void LiveBaseReader::DoOrder(const std::string& strAction)
{
    if (strAction == "order.wings") {
        m_bWingsOpen = !m_bWingsOpen;
        return;
    }
    m_bWingsOpen = false;
    ConsoleImage* pconsole = GetWindow()->GetConsoleImage();
    if (!pconsole || !pconsole->GetConsoleData())
        return;
    const int i = std::atoi(strAction.c_str() + strAction.rfind('.') + 1) - 1;
    if (strAction.compare(0, 9, "order.to.") == 0)
        pconsole->GetConsoleData()->OnRecipientButton(i);
    else if (strAction.compare(0, 11, "order.wing.") == 0)
        pconsole->GetConsoleData()->OnRecipientButton(c_cLiveRecipients + i);
    else if (strAction.compare(0, 11, "order.verb.") == 0)
        pconsole->GetConsoleData()->OnVerbButton(i);
}

static std::vector<DoorAleph> GetDoorAlephs(IstationIGC* pstation, int slot)
{
    std::vector<DoorAleph> alephs;
    const Vector direction = pstation->GetStationType()->GetLaunchDirection(slot) * pstation->GetOrientation();
    if (direction.LengthSquared() == 0.0f)
        return alephs;

    const Vector forward = direction.Normalize();
    const Vector exit = pstation->GetPosition() + pstation->GetStationType()->GetLaunchPosition(slot) * pstation->GetOrientation();
    for (WarpLinkIGC* plink = trekClient.m_pCoreIGC->GetWarps()->first(); plink != NULL; plink = plink->next()) {
        IwarpIGC* pwarp = plink->data();
        if (pwarp->GetCluster() != pstation->GetCluster())
            continue;
        IwarpIGC* pwarpTo = pwarp->GetDestination();
        if (!pwarpTo || !pwarpTo->GetCluster())
            continue;
        const char* name = pwarpTo->GetCluster()->GetName();
        const Vector toAleph = pwarp->GetPosition() - exit;
        if (name && *name && toAleph.LengthSquared() > 0.0f)
            alephs.push_back({ forward * toAleph.Normalize(), name });
    }
    return alephs;
}

static void ReadDoorMarks(LiveBaseInfo& info, IstationIGC* pstation)
{
    if (!c_bDoorMarks || info.cDoors < 2) {
        UpdateLiveDoorSpace(0.0f);
        return;
    }

    Viewport* viewport = GetWindow()->GetViewport();
    const Rect rect = viewport->GetViewRect()->GetValue();
    const float width = rect.XSize(), height = rect.YSize();
    const bool narrow = width < height * 1.5f;
    // create_doors in livebase.lua, and always the hint's line (18), or the picture would jump each time it comes or goes
    const float doors = 33.0f + 8.0f + (narrow ? 22.0f : 0.0f) + 18.0f;
    const float panel = UpdateLiveDoorSpace(doors);
    if (GetWindow()->GetSceneCluster() != pstation->GetCluster())
        return;

    Camera* camera = viewport->GetCamera();
    const LiveViewSpace space = GetLiveViewSpace(width, height, panel, doors);
    const float reach = 15.0f * std::min(width / (narrow ? 1024.0f : 1366.0f), height / 768.0f);
    for (int slot = 0; slot < info.cDoors; ++slot) {
        const Vector exit = pstation->GetPosition() + pstation->GetStationType()->GetLaunchPosition(slot) * pstation->GetOrientation();
        Point point;
        if (camera->TransformLocalToImage(exit, point)) {
            point = point * (width * 0.5f);
            info.doorMarks[slot] = PlaceDoorMark(true, point.X(), point.Y(), width, height, reach,
                                                 space.left, space.top, space.right, space.bottom);
        }
    }
    // With the whole sector on the screen a base is hardly larger than one number. They would cover it and the ships beside it, and take their clicks.
    // So they come when the player goes closer: the two doors of a garrison are up to 50 pixels apart from afar, at 1920 x 1080, and this is 63
    if (!DoorMarksApart(info.doorMarks, 3.0f * reach)) {
        info.doorMarks.assign(c_maxLaunchSlots, DoorMark());
        return;
    }
    SpreadDoorMarks(info.doorMarks, reach);
    // Spreading or rounding can move a number under a panel.
    for (DoorMark& mark : info.doorMarks) {
        if (mark.show && (roundf(mark.x) - reach < space.left || roundf(mark.x) + reach > space.right ||
                          roundf(mark.y) - reach < space.top || roundf(mark.y) + reach > space.bottom))
            mark.show = false;
    }
}

void LiveBaseReader::Read(LiveBaseInfo& info, SectorMapInfo& map)
{
    info.idDoorBase = -1;
    info.cDoors = 0;
    info.litDoor = 0;
    info.strDoorHint = ZString();
    info.doorMarks.assign(c_maxLaunchSlots, DoorMark());
    IstationIGC* pstation = GetOurBase();
    if (!pstation) {
        UpdateLiveDoorSpace(0.0f);
        return;
    }

    if (!Training::IsTraining()) {
        info.idDoorBase = pstation->GetObjectID();
        info.cDoors = GetDoorCount(pstation->GetStationType()->GetLaunchSlots(), IsFeatureOn(Feature::LaunchDoor));
        const int slot = trekClient.GetLaunchDoor(pstation);
        info.litDoor = GetLitDoor(info.cDoors, slot);
        if (c_bDoorHint && HasDoor(slot, info.cDoors))
            info.strDoorHint = GetDoorHint(slot, info.cDoors, GetDoorAlephs(pstation, slot)).c_str();
    }

    ReadDoorMarks(info, pstation);
    info.strLaunchFrom = m_strNoLaunch.IsEmpty() ? ZString("from ") + GetBaseAndSector(pstation) : m_strNoLaunch;
    info.strNotice = m_move.IsGoing() || m_shipChange.IsGoing() || m_secondsNotice > 0.0f ? m_strNotice : ZString();
    info.bNoticeUrgent = m_bNoticeUrgent;
    IclusterIGC* pclusterLooking = trekClient.m_pCoreIGC->GetCluster(m_idLooking);
    const bool bLookingNow = pclusterLooking && pclusterLooking == trekClient.GetViewCluster();
    info.strLooking = pclusterLooking ? ZString(bLookingNow ? "Looking at " : "Opening ") + pclusterLooking->GetName() : ZString();
    info.strNoRadar = bLookingNow ? GetSceneNoRadarLine() : ZString();
    info.bProbeAsked = WasProbeAsked();
    info.bViewButtons = GetWindow()->IsMapAtLook() && GetWindow()->ShowsOtherSectors();
    info.bCanFollow = info.bViewButtons && GetWindow()->CanFollow();
    info.bFollows = GetWindow()->IsFollowing();
    info.bFreeCamera = GetWindow()->IsFreeCamera();
    info.strNoView = m_wait.GetText((pclusterLooking ? pclusterLooking : pstation->GetCluster())->GetName()).c_str();

    for (size_t i = 0; i < c_cLiveLaunchBases; ++i) {
        IstationIGC* pstationThere = i < m_launchIds.size() ? trekClient.m_pCoreIGC->GetStation(m_launchIds[i]) : NULL;
        info.launch[i] = LiveLaunchBase();
        if (!pstationThere || !pstationThere->GetCluster())
            break;
        const ClusterWarning cw = GetClusterWarning(pstationThere->GetCluster());
        info.launch[i].strName = ZString(pstationThere->GetName()) + ", " + pstationThere->GetCluster()->GetName();
        info.launch[i].strState = GetLiveBaseStateText(cw == c_cwNoThreat ? "" : GetClusterWarningText(cw)).c_str();
        info.launch[i].bWarning = GetWarningMark(cw) != WarningMark::None && GetWarningMark(cw) != WarningMark::Combat;
    }
    info.ship = ReadShip();
    info.bShipsOpen = m_shipList.IsOpen();
    info.bShipJustTaken = m_shipList.IsJustTaken();
    info.ships = m_ships;
    if (c_bShipQuick)
        info.previews = m_previews;
    info.bShipBusy = trekClient.IsLockedDown() || m_move.IsGoing() || m_shipChange.IsGoing();
    ReadOrders(info.orders);
    IclusterIGC* pclusterWarning = trekClient.m_pCoreIGC->GetCluster(m_idWarning);
    info.strWarning = m_strWarning;
    info.strWarningButton = pclusterWarning ? GetLiveWarningButton(GetClick(pclusterWarning), pclusterLooking != NULL).c_str() : "";
    // under the notice and the sector that we look at, and in another place beside the investments and the teams. Not the warning's own text: it
    // can change every second while a ship is at the edge of our radar, and it moves nothing
    m_guardWarning.Show((PCC)(ZString(m_idWarning) + "\n" + info.strWarningButton + "\n" + info.strNotice + "\n" + info.strLooking + "\n" + info.strNoRadar
        + "\n" + ZString((int)(GetWindow()->GetOverlayFlags() & c_omNewBasePanels))));
    ReadMap(map, pstation);
    m_versionMap = map.version;
}

bool LiveBaseReader::DoAction(const std::string& strAction)
{
    const bool bLaunchNow = m_bLaunchNow;
    m_bLaunchNow = false;
    if (strAction == "live.hangar") {
        // at once, or when the move is over, and then without the launch that was meant to follow it
        m_bLaunchAfter = false;
        GetWindow()->ShowHangarInLiveBase(true);
        return true;
    }
    if (trekClient.IsLockedDown()) {
        // no box is over the buttons during a move or a change of ship. A quick Launch isn't lost
        if (strAction == "launch" && m_move.IsGoing()) {
            m_bLaunchAfter = true;
            m_strNotice = ("Launching from " + m_strMoveTo + "...").c_str();
        }
        else if (strAction == "launch" && m_shipChange.IsGoing()) {
            m_bLaunchAfter = true;
            m_strNotice = GetLiveShipChangeText(LiveShipChange::Going, m_strShipWanted, "", true).c_str();
        }
        return true;
    }
    if (strAction == "live.launch.1" || strAction == "live.launch.2") {
        if (GetOurBase())
            LaunchFrom(strAction == "live.launch.1" ? 0 : 1);
        return true;
    }
    if (strAction == "live.warning") {
        if (!m_guardWarning.IsSure()) {
            // without a notice, which would move the button again
            trekClient.PlaySoundEffect(errorSound);
            return true;
        }
        // never the old way, even with a panel open that uses the map
        IclusterIGC* pcluster = trekClient.m_pCoreIGC->GetCluster(m_idWarning);
        if (pcluster && GetOurBase())
            GoToSector(pcluster);
        return true;
    }
    if (strAction == "launch") {
        if (GetWindow()->IsHangarJustShown())
            return false; // BaseScreen doesn't count this click either, so no launch is on its way
        if (!bLaunchNow && !m_guard.IsLaunchSure()) {
            ShowProblem("The launch buttons just changed. Click again.");
            return true;
        }
        m_bLaunching = !IsAboard();
        return false;
    }
    if (strAction == "live.ships") {
        if (GetOurBase())
            OpenShips();
        return true;
    }
    if (strAction == "live.back") {
        m_idLooking = c_noLiveSector;
        GetWindow()->SetMapAtLook(false);
        return true;
    }
    if (strAction == "live.probe") {
        AskForProbeInScene();
        return true;
    }
    if (strAction == "live.follow") {
        GetWindow()->ToggleFollow();
        return true;
    }
    if (strAction == "live.free") {
        GetWindow()->ToggleFreeCamera();
        return true;
    }
    if (strAction == "live.whole") {
        GetWindow()->ShowWholeSector();
        return true;
    }
    if (strAction.compare(0, 6, "order.") == 0) {
        DoOrder(strAction);
        return true;
    }
    if (strAction == "live.menu") {
        GetWindow()->OpenMainMenu();
        return true;
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////////
//
// LiveBaseCamera
//
//////////////////////////////////////////////////////////////////////////////

void LiveBaseCamera::Start(IclusterIGC* pcluster, const Vector* pvecPoint, bool bArrives)
{
    IstationIGC* pstationOurs = trekClient.GetShip()->GetStation();
    IstationIGC* pstation = NULL;
    for (StationLinkIGC* plink = pcluster->GetStations()->first(); plink != NULL; plink = plink->next()) {
        IstationIGC* pstationHere = plink->data();
        if (pstationHere == pstationOurs) {
            pstation = pstationHere;
            break;
        }
        if (pstationHere->SeenBySide(trekClient.GetSide()) && (!pstation || pstationHere->GetRadius() > pstation->GetRadius()))
            pstation = pstationHere;
    }

    LiveSphere target = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (pvecPoint && pstation != pstationOurs)
        target = { pvecPoint->x, pvecPoint->y, pvecPoint->z, 100.0f };
    else if (pstation) {
        const Vector& vec = pstation->GetPosition();
        target = { vec.x, vec.y, vec.z, pstation->GetRadius() };
    }
    const bool bAnything = target.radius > 0.0f;
    m_vecTarget = Vector(target.x, target.y, target.z);
    m_height = bAnything ? c_liveCameraHeight : c_liveCameraHeightNoBase;
    m_distance = bAnything ? GetLiveCameraDistance(target.radius) : c_liveCameraDistanceNoBase;

    std::vector<LiveSphere> others;
    auto fnAdd = [&others](ImodelIGC* pmodel) {
        const Vector& vec = pmodel->GetPosition();
        others.push_back({ vec.x, vec.y, vec.z, pmodel->GetRadius() });
    };
    for (AsteroidLinkIGC* plink = pcluster->GetAsteroids()->first(); plink != NULL; plink = plink->next())
        fnAdd(plink->data());
    for (StationLinkIGC* plink = pcluster->GetStations()->first(); plink != NULL; plink = plink->next()) {
        if (plink->data() != pstation)
            fnAdd(plink->data());
    }
    const Vector vecLight = pcluster->GetLightDirection();
    const LiveSun sun = GetLiveSun(vecLight.x, vecLight.y);
    const LiveCameraPlace place = ChooseLiveCamera(target, m_height, m_distance, others, sun);
    m_angle = place.angle;
    m_height = place.height;
    m_distance = place.distance;
    debugf("Live base: the camera in %s is at %.2f, %.2f high and %.0f away, the sun is at %.2f, %.2f\n", pcluster->GetName(),
        m_angle, m_height, m_distance, atan2f(sun.y, sun.x), sqrtf(sun.x * sun.x + sun.y * sun.y));

    m_seconds = 0.0f;
    m_bArriving = bArrives;
    Place();
}

void LiveBaseCamera::Update(float dt)
{
    m_seconds += dt;
    Place();
}

void LiveBaseCamera::Place()
{
    const float angle = m_angle + GetLiveCameraSwing(m_seconds);
    const float distance = m_distance * (m_bArriving ? GetLiveCameraArrival(m_seconds) : 1.0f);
    const Vector vecOut(cosf(angle), sinf(angle), 0.0f);    // level, from the target to the camera
    const Vector vecUp(0.0f, 0.0f, 1.0f);
    m_vecPosition = m_vecTarget + (vecOut * cosf(m_height) + vecUp * sinf(m_height)) * distance;

    // down at the target, and a little lower than that
    const float down = m_height + c_liveCameraLift;
    m_orientation.Set(vecOut * -cosf(down) - vecUp * sinf(down), vecUp * cosf(down) - vecOut * sinf(down));
}
