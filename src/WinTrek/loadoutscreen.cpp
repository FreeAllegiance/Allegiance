#include "pch.h"
#include "trekctrls.h"
#include "screen.h"
#include "console.h"
#include "load.h"
#include "scriptvalue.h"
#include "loadoutscreen.h"
#include "training.h"
#include "doorbuttons.h"
#include "gamefeatures.h"
#include <shipdoors.h>
#include <shipeditor.h>
#include <shipcount.h>
#include <startrules.h>
#include <shipsector.h>
#include <shipplaces.h>
#include <shipstrip.h>
#include "symbolpictures.h"
#include <shipdetails.h>

#include <camera.h>
#include <viewport.h>

#include <chrono>

//////////////////////////////////////////////////////////////////////////////
//
// The turning ship
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    const float c_turningShipFOV = RadiansFromDegrees(20);   // narrow, so the near end of a ship doesn't grow
    const float c_turningShipTilt = pi / 8; // seen from a little above

    // Where the ship goes in the loadout mockup, in the units of the design that GetNewBaseScale picks.
    Rect GetLoadoutShipRect(const WinPoint& size, float picture, float pictureHeight)
    {
        const Rect rectWindow(0, 0, (float)size.X(), (float)size.Y());
        const bool bNarrow = rectWindow.XSize() < 1.5f * rectWindow.YSize();
        const float scale = GetNewBaseScale(rectWindow);
        if (pictureHeight) {
            const float top = floorf(scale * picture + 0.5f);
            const float bottom = floorf(scale * (picture + pictureHeight) + 0.5f);
            const float left = floorf(scale * (bNarrow ? 28 : 40) + 0.5f)
                + floorf(scale * (bNarrow ? 218 : 270) + 0.5f) + floorf(scale * (bNarrow ? 12 : 16) + 0.5f);
            return Rect(left, top, rectWindow.XSize() - left, bottom);
        }
        const float width = floorf(scale * (bNarrow ? 508 : 714) + 0.5f);
        const float height = floorf(scale * (bNarrow ? 126 : 132) + 0.5f);
        const float x = floorf((rectWindow.XSize() - width) / 2);
        const float y = floorf(scale * (bNarrow ? 138 : 150) + 0.5f);
        return Rect(x, y, x + width, y + height);
    }

    Rect GetViewRect(const Rect& room, float view, bool bSector)
    {
        const ShipViewsAtBase boxes = GetShipViewsAtBase(
            { (int)room.XMin(), (int)room.YMin(), (int)room.XSize(), (int)room.YSize() }, view == 2, false, view != 0);
        const ShipViewBox box = bSector ? boxes.sector : boxes.ship;
        return Rect((float)box.x, (float)box.y, (float)(box.x + box.w), (float)(box.y + box.h));
    }

    // Where the camera stands to see all of a ship while it turns: how far away, and how much above its center
    struct ShipCamera {
        float distance, height;
    };

    // Looks along each corner of the ship in small steps of the turn, so the ship is as large as the rectangle lets it be.
    ShipCamera GetTurningShipCamera(Geo* pgeo, float aspect)
    {
        const int c_steps = 36;
        const float c_fill = 0.94f;     // of the rectangle
        const float c_far = 100000.0f;  // GetRadius knows no signs, so everything is moved to one side of zero
        const float focus = 1.0f / (tanf(0.5f * c_turningShipFOV) * c_fill);

        float side = 0, above = -c_far, below = -c_far;
        for (int i = 0; i < c_steps; ++i) {
            Matrix mat;
            mat.SetRotateY(i * 2 * pi / c_steps);
            mat.Rotate(Vector(1, 0, 0), c_turningShipTilt);

            // The camera has to be further away than z + x * right + y * up, for every corner
            auto fnReach = [pgeo, &mat, c_far](float right, float up) {
                return pgeo->GetRadius(Matrix(
                    mat[2][0] + right * mat[0][0] + up * mat[1][0],
                    mat[2][1] + right * mat[0][1] + up * mat[1][1],
                    mat[2][2] + right * mat[0][2] + up * mat[1][2],
                    c_far,
                    0, 0, 0, 0,
                    0, 0, 0, 0
                )) - c_far;
            };
            side = std::max(side, std::max(fnReach(focus, 0), fnReach(-focus, 0)));
            above = std::max(above, fnReach(0, focus / aspect));
            below = std::max(below, fnReach(0, -focus / aspect));
        }
        // Between its highest and its lowest point
        return { std::max(side, 0.5f * (above + below)), 0.5f * (above - below) * aspect / focus };
    }
}

TRef<Image> CreateTurningShip(Modeler* pmodeler, Number* ptime, const ZString& strModel, RectValue* prect)
{
    TRef<INameSpace> pns = pmodeler->GetNameSpace(strModel);
    TRef<ThingGeo> pthing = ThingGeo::Create(pmodeler, ptime);
    if (!pns || ZFailed(pthing->LoadMDL(0, pns, NULL))) {
        debugf("Turning ship: can't load the model %s\n", (PCC)strModel);
        return nullptr;
    }
    pthing->SetShadeAlways(true);

    // The ship alone, because a ThingGeo only knows one radius for all directions.
    TRef<Geo> pgeoShip = Geo::Cast(pns->FindMember("object"));
    auto cameras = std::make_shared<std::map<float, ShipCamera>>();  // there are few shapes of the rectangle

    TRef<Camera> pcamera = new Camera();
    pcamera->SetZClip(1, 10000);
    pcamera->SetFOV(c_turningShipFOV);
    pcamera->SetPositionValue(new TransformedValue<Vector, Rect>([pgeoShip, cameras](Rect rect) {
        const float aspect = rect.XSize() > 0 && rect.YSize() > 0 ? rect.YSize() / rect.XSize() : 1.0f;
        auto found = cameras->find(aspect);
        if (found == cameras->end())
            found = cameras->emplace(aspect, GetTurningShipCamera(pgeoShip, aspect)).first;
        return Vector(0, found->second.height, found->second.distance);
    }, prect));

    // Scripts measure down from the top of the window, and everything else up from the bottom.
    TRef<RectValue> prectView = new TransformedValue2<Rect, Rect, WinPoint>([](Rect rect, WinPoint size) {
        return Rect(rect.XMin(), size.Y() - rect.YMax(), rect.XMax(), size.Y() - rect.YMin());
    }, prect, GetEngine()->GetResolutionSizeModifiable());

    // turns like the ship of the old loadout, see CreateGeoPane in load.cpp
    TRef<GeoImage> pimage = new GeoImage(
        new TransformGeo(
            new TransformGeo(
                pthing->GetGeo(),
                new AnimateRotateTransform(new VectorValue(Vector(0, 1, 0)), ptime)
            ),
            new RotateTransform(Vector(1, 0, 0), c_turningShipTilt)
        ),
        new Viewport(pcamera, prectView),
        true
    );
    pimage->SetLightDirection(Vector(0.3f, 0.6f, 1.0f));
    pimage->SetAmbientLevel(0.4f);      // so a dark ship stands out from a dark screen
    return pimage;
}

//////////////////////////////////////////////////////////////////////////////
//
// LoadoutLayout
//
//////////////////////////////////////////////////////////////////////////////

bool LoadoutNumber::operator==(const LoadoutNumber& other) const
{
    return strLabel == other.strLabel && strValue == other.strValue && fBar == other.fBar;
}

static bool SamePicture(const ShopArt& a, const ShopArt& b, const BuyArt& art, const BuyArt& other)
{
    return a.key == b.key && a.width == b.width && a.height == b.height && a.gap == b.gap
        && art.kind == other.kind && art.inset == other.inset && art.step == other.step;
}

bool LoadoutSlot::operator==(const LoadoutSlot& other) const
{
    return group == other.group && strName == other.strName && strAmount == other.strAmount && strModel == other.strModel
        && strTitle == other.strTitle && strDescription == other.strDescription && numbers == other.numbers
        && SamePicture(picture, other.picture, art, other.art);
}

template <typename T>
static TRef<SimpleModifiableValue<T>> NewValue(const T& value)
{
    return new SimpleModifiableValue<T>(value);
}

LoadoutLayout::LoadoutLayout(Modeler* pmodeler, Number* ptime, const LoadoutHandler& fnHandler) :
    m_pmodeler(pmodeler),
    m_ptime(ptime),
    m_fnHandler(fnHandler),
    m_pfShields(NewValue(1.0f)),
    m_pfHull(NewValue(1.0f)),
    m_pfCashSlots(NewValue(0.0f)),
    m_pbCanChange(NewValue(false)),
    m_plistPointed(new ContainerList({})),
    m_pfList(NewValue(0.0f)),
    m_pfChoicesScroll(NewValue(0.0f)),
    m_pfOthersScroll(NewValue(0.0f)),
    m_pbCanBuy(NewValue(false)),
    m_pbCanLaunch(NewValue(true)),
    m_pbCanSwitch(NewValue(true)),
    m_plistChoices(new ContainerList({})),
    m_plistOthers(new ContainerList({})),
    m_pwrapShip(new WrapImage(Image::GetEmpty()))
{
    // Pointer(), because & gives the plain pointer inside a TRef
    for (Changeable<ZString>* ppstr : { m_pstrBase.Pointer(), m_pstrShip.Pointer(), m_pstrKillBonus.Pointer(), m_pstrOrdersLabel.Pointer(),
            m_pstrOrders.Pointer(), m_pstrAboard.Pointer(), m_pstrLaunch.Pointer(), m_pstrMoney.Pointer(), m_pstrShipValue.Pointer(),
            m_pstrHull.Pointer(), m_pstrPrice.Pointer(), m_pstrDescription.Pointer(), m_pstrDefense.Pointer(), m_pstrHud.Pointer(),
            m_pstrBuy.Pointer(), m_pstrBuyNarrow.Pointer(), m_pstrShipCount.Pointer() })
        *ppstr = NewValue(ZString());
    for (Statistic& stat : m_stats) {
        stat.pstrValue = NewValue(ZString());
        stat.pfBar = NewValue(0.0f);
        stat.pfFactory = NewValue(0.0f);
    }
    for (auto& pbSaved : m_rgpbSaved)
        pbSaved = NewValue(false);
    for (auto& plist : m_rgplistSlots)
        plist = new ContainerList({});
    m_pchat = new ChatPanel(ChatPanelInfo());

    // follows the size of the window, for the script and the ship alike
    m_plistHulls = new ContainerList({});
    m_pfCapacity = NewValue(0.0f);
    m_pbPreviousPage = NewValue(false);
    m_pbNextPage = NewValue(false);
    m_pfDoors = NewValue(0.0f);
    m_pfLitDoor = NewValue(0.0f);
    m_pfShipDoorSpace = NewValue(0.0f);
    m_pstrShipDoorLine = NewValue(ZString());
    m_pfPicture = NewValue(0.0f);
    m_pfHeight = NewValue(0.0f);
    m_pfStats = NewValue(0.0f);
    m_pfUpgrades = NewValue(0.0f);
    m_pfSaved = NewValue(0.0f);
    m_pfBottom = NewValue(0.0f);
    m_pfView = NewValue(0.0f);
    m_pstrSector = NewValue(ZString());
    m_pstrWait = NewValue(ZString());
    auto size = GetEngine()->GetResolutionSizeModifiable();
    TRef<RectValue> room = new TransformedValue3<Rect, WinPoint, float, float>(GetLoadoutShipRect, size, m_pfPicture, m_pfHeight);
    m_prectShip = new TransformedValue2<Rect, Rect, float>([](Rect rect, float view) {
        return GetViewRect(rect, view, false);
    }, room, m_pfView);
    m_prectSector = new TransformedValue2<Rect, Rect, float>([](Rect rect, float view) {
        return GetViewRect(rect, view, true);
    }, room, m_pfView);
}

const std::vector<std::string>& LoadoutLayout::GetActionNames()
{
    static const std::vector<std::string> names = {
        "back", "launch", "default", "buy", "ships", "previous", "next", "chat.type",
        "sector.large",
        "door.0", "door.1", "door.2", "door.3", "door.4", "door.5", "door.6",
        "saved.0", "saved.1", "saved.2", "saved.3", "saved.4", "saved.5", "saved.6", "saved.7", "saved.8", "saved.9",
    };
    return names;
}

// The classic picture is the one that the old loadout shows, from the models. The modern one is a file.
static std::map<std::string, std::shared_ptr<Exposer>> PictureFields(TRef<Image> pimage, const BuyArt& art, const std::string& key)
{
    const bool bClassic = pimage != NULL;
    if (!bClassic)
        pimage = Image::GetEmpty();

    std::map<std::string, std::shared_ptr<Exposer>> map;
    map["Class picture"] = TypeExposer<std::string>::Create(c_bClassPictures ? key : std::string());
    map["Has classic picture"] = TypeExposer<bool>::Create(bClassic);
    map["Classic picture"] = TypeExposer<TRef<Image>>::Create(pimage);
    map["Art kind"] = TypeExposer<float>::Create((float)art.kind);
    map["Art inset"] = TypeExposer<float>::Create((float)art.inset);
    map["Art step"] = TypeExposer<float>::Create((float)art.step);
    return map;
}

std::map<std::string, std::shared_ptr<Exposer>> LoadoutLayout::ExposePicture(const LoadoutSlot& slot)
{
    TRef<Image> pimage;
    if (!slot.picture.key.empty())
        pimage = m_pmodeler->LoadImage(slot.picture.key.c_str(), false, false);
    else if (!m_bModernPictures && !slot.strModel.IsEmpty())
        pimage = m_pmodeler->LoadImage((ZString("l") + slot.strModel + "bmp").ToLower(), false, false);
    auto map = PictureFields(pimage, slot.art, slot.picture.key);
    map["Modern picture"] = TypeExposer<std::string>::Create(m_bModernPictures ? GetModernPicture('l', slot.strModel) : std::string());
    return map;
}

std::shared_ptr<Exposer> LoadoutLayout::ExposeEvent(LoadoutEvent event, int id, bool bOn)
{
    const LoadoutHandler fnHandler = m_fnHandler;
    return TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([fnHandler, event, id, bOn]() {
        if (fnHandler)
            fnHandler(event, id, bOn);
        return true;
    }));
}

void LoadoutLayout::FillSlots()
{
    for (auto& plist : m_rgplistSlots)
        plist->RemoveAll();
    m_pointed.clear();

    for (size_t i = 0; i < m_slots.size(); ++i) {
        const LoadoutSlot& slot = m_slots[i];
        Changeable<bool> pbPointed = NewValue(false);
        m_pointed.push_back(pbPointed);

        auto map = ExposePicture(slot);
        map["Name"] = TypeExposer<std::string>::Create((PCC)slot.strName);
        map["Amount"] = TypeExposer<std::string>::Create((PCC)slot.strAmount);
        map["Pointed"] = Expose<bool>(pbPointed);
        map["Enter"] = ExposeEvent(LoadoutEvent::PointSlot, (int)i, true);
        map["Leave"] = ExposeEvent(LoadoutEvent::PointSlot, (int)i, false);
        map["Click"] = ExposeEvent(LoadoutEvent::ClickSlot, (int)i, true);
        m_rgplistSlots[(int)slot.group]->InsertAtEnd(new UiObjectContainer(map));
    }
}

void LoadoutLayout::FillPointed()
{
    m_plistPointed->RemoveAll();
    if (!m_bDetails && m_iPointed < 0)
        return;

    const LoadoutSlot& slot = m_bDetails ? m_details : m_slots[m_iPointed];
    auto map = ExposePicture(slot);
    map["Title"] = TypeExposer<std::string>::Create((PCC)slot.strTitle);
    map["Description"] = TypeExposer<std::string>::Create((PCC)slot.strDescription);
    for (size_t i = 0; i < 6; ++i) {
        const LoadoutNumber number = i < slot.numbers.size() ? slot.numbers[i] : LoadoutNumber();
        const std::string strNumber = std::to_string(i + 1);
        map["Label " + strNumber] = TypeExposer<std::string>::Create((PCC)number.strLabel);
        map["Value " + strNumber] = TypeExposer<std::string>::Create((PCC)number.strValue);
        map["Bar " + strNumber] = TypeExposer<float>::Create(number.fBar);
    }
    m_plistPointed->InsertAtEnd(new UiObjectContainer(map));
}

HullPicture GetHullPicture(Modeler* pmodeler, const ZString& model)
{
    HullPicture picture;
    const ShopArt art = GetShopArt((PCC)model, true, true, true);
    const std::string path = ShipClassPath(art.key);    // named after the game's own picture, as in buyart.lua
    if (path.empty())
        return picture;

    const ZString file = GetModeler()->GetArtPath() + "/" + path.c_str();
    const DWORD attributes = GetFileAttributesA(file);
    if (c_bClassPictures && attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        picture.classPath = path;
    picture.modernPath = GetModernPicture('i', model);
    picture.classic = pmodeler->LoadImage(art.key.c_str(), false, false);
    return picture;
}

void LoadoutLayout::Choice::Update(const LoadoutChoice& choice, bool bLit)
{
    SetIfChanged<ZString>(pstrPrice, choice.strPrice);
    SetIfChanged<ZString>(pstrNote, choice.strNote);
    SetIfChanged<bool>(pbShort, choice.bShort);
    SetIfChanged<bool>(pbLit, bLit);
}

void LoadoutLayout::SetStrip(const LoadoutInfo& info, int capacity)
{
    if (m_idPreview != info.idPreview || m_capacity != capacity) {
        m_idPreview = info.idPreview;
        m_capacity = capacity;
        SetIfChanged<float>(m_pfCapacity, (float)capacity);
        for (int i = 0; i < (int)info.hulls.size(); ++i)
            if (capacity > 0 && info.hulls[i].id == m_idPreview)
                m_page = i / capacity;
    }
    const ShipPage page = GetShipPage((int)info.hulls.size(), m_page, capacity);
    m_page = page.pages ? page.first / capacity : 0;
    SetIfChanged<bool>(m_pbPreviousPage, m_page > 0);
    SetIfChanged<bool>(m_pbNextPage, m_page + 1 < page.pages);

    const auto first = info.hulls.begin() + page.first;
    const bool bSame = std::equal(m_hulls.begin(), m_hulls.end(), first, first + page.count,
        [](const Choice& item, const LoadoutChoice& choice) {
            return item.id == choice.id && item.strName == choice.strName && item.bLocked == choice.bLocked
                && item.strModel == choice.strModel && item.strFlying == choice.strFlying;
        });
    if (!bSame) {
        m_plistHulls->RemoveAll();
        m_hulls.clear();
        for (int i = 0; i < page.count; ++i) {
            const LoadoutChoice& choice = first[i];
            const Choice item = { choice.id, choice.strName, choice.bLocked, false, NewValue(choice.strPrice), NewValue(choice.strNote),
                NewValue(choice.bShort), NewValue(false), {}, {}, choice.strModel, choice.strFlying };
            m_hulls.push_back(item);
            const HullPicture picture = GetHullPicture(m_pmodeler, item.strModel);
            auto map = PictureFields(picture.classic, item.art, std::string());
            map["Class picture"] = TypeExposer<std::string>::Create(picture.classPath);
            const std::string symbol = GetFleetFile(GetFleetSymbol((PCC)choice.strIcon));
            map["Symbol"] = TypeExposer<std::string>::Create(symbol.empty() ? symbol : "flying/symbols/" + symbol + ".png");
            map.insert({
                { "Modern picture", TypeExposer<std::string>::Create(picture.modernPath) },
                { "Column", TypeExposer<float>::Create((float)i) },
                { "Name", TypeExposer<std::string>::Create((PCC)item.strName) },
                { "Flying", TypeExposer<std::string>::Create((PCC)item.strFlying) },
                { "Locked", TypeExposer<bool>::Create(item.bLocked) },
                { "Price", Expose<ZString>(item.pstrPrice) },
                { "Note", Expose<ZString>(item.pstrNote) },
                { "Short", Expose<bool>(item.pbShort) },
                { "Lit", Expose<bool>(item.pbLit) },
                { "Enter", ExposeEvent(LoadoutEvent::PointHull, item.id, true) },
                { "Leave", ExposeEvent(LoadoutEvent::PointHull, item.id, false) },
                { "Click hull", ExposeEvent(LoadoutEvent::ClickHull, item.id, true) },
            });
            m_plistHulls->InsertAtEnd(new UiObjectContainer(map));
        }
    }
    for (int i = 0; i < page.count; ++i)
        m_hulls[i].Update(first[i], first[i].id == m_idPreview);
}

void LoadoutLayout::FillChoices(const std::vector<LoadoutChoice>& choices)
{
    m_plistChoices->RemoveAll();
    m_plistOthers->RemoveAll();
    m_choices.clear();
    for (const LoadoutChoice& choice : choices) {
        const Choice item = { choice.id, choice.strName, choice.bLocked, choice.bOther, NewValue(choice.strPrice), NewValue(choice.strNote),
            NewValue(choice.bShort), NewValue(false), choice.picture, choice.art };
        m_choices.push_back(item);
        TRef<Image> pimage;
        if (!item.picture.key.empty())
            pimage = m_pmodeler->LoadImage(item.picture.key.c_str(), false, false);
        auto map = PictureFields(pimage, item.art, item.picture.key);
        map.insert({
            { "Modern picture", TypeExposer<std::string>::Create(std::string()) },
            { "Thumb width", TypeExposer<float>::Create((float)item.picture.width) },
            { "Thumb height", TypeExposer<float>::Create((float)item.picture.height) },
            { "Thumb gap", TypeExposer<float>::Create((float)item.picture.gap) },
            { "Name", TypeExposer<std::string>::Create((PCC)choice.strName) },
            { "Locked", TypeExposer<bool>::Create(choice.bLocked) },
            { "Price", Expose<ZString>(item.pstrPrice) },
            { "Note", Expose<ZString>(item.pstrNote) },
            { "Short", Expose<bool>(item.pbShort) },
            { "Lit", Expose<bool>(item.pbLit) },
            { "Enter", ExposeEvent(LoadoutEvent::PointChoice, choice.id, true) },
            { "Leave", ExposeEvent(LoadoutEvent::PointChoice, choice.id, false) },
            { "Click", ExposeEvent(LoadoutEvent::ClickChoice, choice.id, true) },
        });
        (choice.bOther ? m_plistOthers : m_plistChoices)->InsertAtEnd(new UiObjectContainer(map));
    }
}

void LoadoutLayout::SetList(const LoadoutInfo& info)
{
    const bool bSame = std::equal(m_choices.begin(), m_choices.end(), info.choices.begin(), info.choices.end(),
        [](const Choice& item, const LoadoutChoice& choice) {
            return item.id == choice.id && item.strName == choice.strName && item.bLocked == choice.bLocked && item.bOther == choice.bOther
                && SamePicture(item.picture, choice.picture, item.art, choice.art);
        });
    if (!bSame)
        FillChoices(info.choices);

    int rgcRows[2] = {};
    int rgiLit[2] = {};
    for (size_t i = 0; i < m_choices.size(); ++i) {
        const LoadoutChoice& choice = info.choices[i];
        Choice& item = m_choices[i];
        const bool bLit = choice.id == info.idLit;
        item.Update(choice, bLit);
        const int iColumn = choice.bOther ? 1 : 0;
        if (bLit)
            rgiLit[iColumn] = rgcRows[iColumn];
        ++rgcRows[iColumn];
    }
    if (m_cListsShown != info.cListsShown) {
        m_cListsShown = info.cListsShown;
        // as far down the list as the choice is, which always shows it
        SetIfChanged<float>(m_pfChoicesScroll, rgiLit[0] / (float)std::max(rgcRows[0] - 1, 1));
        SetIfChanged<float>(m_pfOthersScroll, rgiLit[1] / (float)std::max(rgcRows[1] - 1, 1));
    }
    SetIfChanged<float>(m_pfList, (float)info.list);
}

void LoadoutLayout::SetSector(IclusterIGC* pcluster, const ZString& name, const ZString& wait)
{
    if (!m_pmap)
        return;
    SetIfChanged<ZString>(m_pstrSector, name);
    SetIfChanged<ZString>(m_pstrWait, wait);
    m_prectSector->Update();
    m_pmap->UpdateMap(pcluster, m_prectSector->GetValue());
}

void LoadoutLayout::SetInfo(const LoadoutInfo& info)
{
    if (m_pmap)
        SetIfChanged<float>(m_pfView, m_bLarge && info.list == LoadoutList::None ? 2.0f : 1.0f);
    SetIfChanged<ZString>(m_pstrBuy, info.buy.strText);
    SetIfChanged<ZString>(m_pstrBuyNarrow, info.buy.strNarrow);
    SetIfChanged<bool>(m_pbCanBuy, info.buy.bEnabled);
    SetIfChanged<ZString>(m_pstrShipCount, info.strShipCount);
    SetIfChanged<bool>(m_pbCanLaunch, info.bCanLaunch);
    SetIfChanged<bool>(m_pbCanSwitch, info.bCanSwitch);
    SetList(info);
    const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
    if (m_bPlaces && c_bShipStrip) {
        const bool narrow = size.X() < 1.5f * size.Y();
        const int capacity = m_bEmbedded ? (narrow ? 6 : 9) : (narrow ? 7 : 11);
        SetStrip(info, std::min(info.cHullCards, capacity));
    }
    const bool narrow = size.X() < 1.5f * size.Y();
    const bool list = info.list != LoadoutList::None;
    const int space = ShipDoorSpace(info.cDoors, narrow, m_bShipDoors);
    SetIfChanged<float>(m_pfDoors, (float)info.cDoors);
    SetIfChanged<float>(m_pfLitDoor, (float)info.litDoor);
    SetIfChanged<float>(m_pfShipDoorSpace, (float)space);
    SetIfChanged<ZString>(m_pstrShipDoorLine, info.strShipDoorLine);
    ShipBands bands = GetShipBands(narrow, list, m_bPlaces);
    bands.stats -= space;
    if (!list) {
        bands.height -= space;
        bands.upgrades -= space;
        bands.saved -= space;
    }
    SetIfChanged<float>(m_pfPicture, (float)bands.picture);
    SetIfChanged<float>(m_pfHeight, (float)bands.height);
    SetIfChanged<float>(m_pfStats, (float)bands.stats);
    SetIfChanged<float>(m_pfUpgrades, (float)bands.upgrades);
    SetIfChanged<float>(m_pfSaved, (float)bands.saved);
    SetIfChanged<float>(m_pfBottom, (float)bands.bottom);
    SetIfChanged<ZString>(m_pstrBase, info.strBase);
    SetIfChanged<float>(m_pfShields, info.fShields);
    SetIfChanged<float>(m_pfHull, info.fHull);
    SetIfChanged<ZString>(m_pstrShip, info.strShip);
    SetIfChanged<ZString>(m_pstrKillBonus, info.strKillBonus);
    // there is one line for both, and a new order needs an answer
    SetIfChanged<ZString>(m_pstrOrdersLabel, info.strNewOrder.IsEmpty() ? "Orders" : "New order");
    SetIfChanged<ZString>(m_pstrOrders, info.strNewOrder.IsEmpty() ? info.strOrders : info.strNewOrder);
    SetIfChanged<ZString>(m_pstrAboard, info.strAboard);
    SetIfChanged<ZString>(m_pstrLaunch, info.strAboard.IsEmpty() ? "Launch" : "Leave and launch");
    SetIfChanged<ZString>(m_pstrMoney, info.strMoney);
    SetIfChanged<ZString>(m_pstrShipValue, info.strShipValue);
    SetIfChanged<ZString>(m_pstrHull, info.strHull);
    SetIfChanged<ZString>(m_pstrPrice, info.strPrice);
    SetIfChanged<ZString>(m_pstrDescription, info.strDescription);
    SetIfChanged<ZString>(m_pstrDefense, info.strDefense);
    SetIfChanged<ZString>(m_pstrHud, info.strHud);
    SetIfChanged<float>(m_pfCashSlots, (float)info.cCashSlots);
    for (int i = 0; i < c_cLoadoutStatistics; ++i) {
        SetIfChanged<ZString>(m_stats[i].pstrValue, info.stats[i].strValue);
        SetIfChanged<float>(m_stats[i].pfBar, info.stats[i].fBar);
        SetIfChanged<float>(m_stats[i].pfFactory, info.stats[i].fFactory);
    }
    for (int i = 0; i < c_cSavedLoadouts; ++i)
        SetIfChanged<bool>(m_rgpbSaved[i], info.rgbSaved[i]);

    ChatPanelInfo chat = info.chat;
    if (chat.lines.size() > 1)
        chat.lines.erase(chat.lines.begin(), chat.lines.end() - 1);
    if (chat.notices.size() > 1)
        chat.notices.resize(1);
    m_pchat->SetInfo(chat);

    const bool bNewSlots = !(m_slots == info.slots) || m_bModernPictures != info.bModernPictures;
    if (bNewSlots) {
        m_slots = info.slots;
        m_bModernPictures = info.bModernPictures;
        FillSlots();
    }
    SetIfChanged<bool>(m_pbCanChange, info.list == LoadoutList::None && info.iPinned >= 0);
    const int iPointed = info.iPointed < (int)m_slots.size() ? info.iPointed : -1;
    if (bNewSlots || iPointed != m_iPointed || m_bDetails != info.bDetails || (m_bDetails && !(m_details == info.details))) {
        const bool bSameSlot = m_iPointed == iPointed;
        m_iPointed = iPointed;
        m_bDetails = info.bDetails;
        m_details = info.details;
        for (int i = 0; i < (int)m_pointed.size(); ++i)
            SetIfChanged<bool>(m_pointed[i], i == m_iPointed);
        // Older scripts keep the last part in view on the way to its scroll bar.
        if (m_bShipDetails || !m_bPlaces || bNewSlots || m_bDetails || (!bSameSlot && m_iPointed >= 0))
            FillPointed();
    }

    if (m_strModel != info.strModel) {
        m_strModel = info.strModel;
        m_pimageShip = CreateTurningShip(m_pmodeler, m_ptime, m_strModel, m_prectShip);

        m_prectShip->Update();
        const Rect& rect = m_prectShip->GetValue();
        debugf("Loadout: %s is in %d,%d to %d,%d\n", (PCC)m_strModel,
            (int)rect.XMin(), (int)rect.YMin(), (int)rect.XMax(), (int)rect.YMax());
    }
    // Older scripts put the list on top of the ship.
    Image* pimageShip = m_pimageShip && ((!m_bEmbedded && bands.height) || info.list == LoadoutList::None) ? (Image*)m_pimageShip : Image::GetEmpty();
    if (m_pwrapShip->GetImage() != pimageShip)
        m_pwrapShip->SetImage(pimageShip);
}

TRef<LoadoutLayout> LoadoutLayout::Create(UiEngine& uiEngine, Modeler* pmodeler, Number* ptime, const LoadoutInfo& info,
    const Actions& actions, const LoadoutHandler& fnHandler, bool bSector, bool bEmbedded)
{
    const char* szScript = "menubase/loadout.lua";
    TRef<LoadoutLayout> playout = new LoadoutLayout(pmodeler, ptime, fnHandler);
    playout->m_bEmbedded = bEmbedded;
    if (bEmbedded)
        playout->m_prectShip = new TransformedValue<Rect, WinPoint>(GetEditorShip, GetEngine()->GetResolutionSizeModifiable());
    playout->m_bPlaces = c_bShipPlaces && fnHandler;
    playout->SetInfo(info);

    std::map<std::string, std::shared_ptr<Exposer>> map;
    map["Base"] = Expose<ZString>(playout->m_pstrBase);
    map["Shields"] = Expose<float>(playout->m_pfShields);
    map["Hull"] = Expose<float>(playout->m_pfHull);
    map["Ship"] = Expose<ZString>(playout->m_pstrShip);
    map["Kill bonus"] = Expose<ZString>(playout->m_pstrKillBonus);
    map["Orders label"] = Expose<ZString>(playout->m_pstrOrdersLabel);
    map["Orders"] = Expose<ZString>(playout->m_pstrOrders);
    map["Aboard"] = Expose<ZString>(playout->m_pstrAboard);
    map["Launch"] = Expose<ZString>(playout->m_pstrLaunch);
    map["Money"] = Expose<ZString>(playout->m_pstrMoney);
    map["Ship value"] = Expose<ZString>(playout->m_pstrShipValue);
    map["Hull name"] = Expose<ZString>(playout->m_pstrHull);
    map["Price"] = Expose<ZString>(playout->m_pstrPrice);
    map["Description"] = Expose<ZString>(playout->m_pstrDescription);
    map["Defense"] = Expose<ZString>(playout->m_pstrDefense);
    map["HUD"] = Expose<ZString>(playout->m_pstrHud);
    map["Cash slots"] = Expose<float>(playout->m_pfCashSlots);
    map["List"] = Expose<float>(playout->m_pfList);
    map["Choices"] = TypeExposer<TRef<ContainerList>>::Create(playout->m_plistChoices);
    map["Other choices"] = TypeExposer<TRef<ContainerList>>::Create(playout->m_plistOthers);
    map["Choices scroll"] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(playout->m_pfChoicesScroll);
    map["Other choices scroll"] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(playout->m_pfOthersScroll);
    map["Buy"] = Expose<ZString>(playout->m_pstrBuy);
    map["Buy narrow"] = Expose<ZString>(playout->m_pstrBuyNarrow);
    map["Can buy"] = Expose<bool>(playout->m_pbCanBuy);
    map["Ship count line"] = Expose<ZString>(playout->m_pstrShipCount);
    map["Can launch"] = Expose<bool>(playout->m_pbCanLaunch);
    map["Can switch"] = Expose<bool>(playout->m_pbCanSwitch);
    for (int i = 0; i < c_cLoadoutStatistics; ++i) {
        const std::string strNumber = std::to_string(i + 1);
        map["Statistic " + strNumber] = Expose<ZString>(playout->m_stats[i].pstrValue);
        map["Statistic bar " + strNumber] = Expose<float>(playout->m_stats[i].pfBar);
        map["Statistic factory " + strNumber] = Expose<float>(playout->m_stats[i].pfFactory);
    }
    for (int i = 0; i < c_cSavedLoadouts; ++i)
        map["Saved " + std::to_string(i)] = Expose<bool>(playout->m_rgpbSaved[i]);
    static const char* const c_groups[c_cLoadoutGroups] = { "Weapons", "Missiles", "Turrets", "Equipment", "Cargo" };
    for (int i = 0; i < c_cLoadoutGroups; ++i)
        map[c_groups[i]] = TypeExposer<TRef<ContainerList>>::Create(playout->m_rgplistSlots[i]);
    map["Pointed"] = TypeExposer<TRef<ContainerList>>::Create(playout->m_plistPointed);
    playout->m_pchat->AddTo(map);
    RectValue* prect = playout->m_prectShip;
    map["Ship x"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMin(prect));
    map["Ship y"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMin(prect));
    map["Ship width"] = TypeExposer<TRef<Number>>::Create(
        NumberTransform::Subtract(RectTransform::XMax(prect), RectTransform::XMin(prect)));
    map["Ship height"] = TypeExposer<TRef<Number>>::Create(
        NumberTransform::Subtract(RectTransform::YMax(prect), RectTransform::YMin(prect)));

    // The home preview has no slot handler. Older scripts never ask for the new places.
    typedef std::function<bool()> SupportFunction;
    auto embedded = std::make_shared<bool>(false);
    if (bEmbedded) {
        TRef<RectValue> menu = new TransformedValue<Rect, WinPoint>(GetEditorMenu, GetEngine()->GetResolutionSizeModifiable());
        map["Editor left"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMin(menu));
        map["Editor top"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMin(menu));
        map["Editor right"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMax(menu));
        map["Editor bottom"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMax(menu));
        map["Editor ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([embedded]() {
            *embedded = true;
            return true;
        }));
    }
    auto places = std::make_shared<bool>(false);
    auto doors = std::make_shared<bool>(false);
    auto details = std::make_shared<bool>(false);
    if (playout->m_bPlaces) {
        if (c_bShipDetails) {
            map["Can change part"] = Expose<bool>(playout->m_pbCanChange);
            map["Details ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([details]() {
                *details = true;
                return true;
            }));
        }
        if (c_bShipStrip) {
            map["Hull cards"] = TypeExposer<TRef<ContainerList>>::Create(playout->m_plistHulls);
            map["Hull capacity"] = Expose<float>(playout->m_pfCapacity);
            map["Previous page"] = Expose<bool>(playout->m_pbPreviousPage);
            map["Next page"] = Expose<bool>(playout->m_pbNextPage);
        }
        if (c_bShipDoors && !bEmbedded) {
            map["Door count"] = Expose<float>(playout->m_pfDoors);
            map["Lit door"] = Expose<float>(playout->m_pfLitDoor);
            map["Ship door line"] = Expose<ZString>(playout->m_pstrShipDoorLine);
            map["Ship door space"] = Expose<float>(playout->m_pfShipDoorSpace);
            map["Ship doors ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([doors]() {
                *doors = true;
                return true;
            }));
        }
        map["Picture top"] = Expose<float>(playout->m_pfPicture);
        map["Picture height"] = Expose<float>(playout->m_pfHeight);
        map["Stats top"] = Expose<float>(playout->m_pfStats);
        map["Upgrades top"] = Expose<float>(playout->m_pfUpgrades);
        map["Saved top"] = Expose<float>(playout->m_pfSaved);
        map["Middle bottom"] = Expose<float>(playout->m_pfBottom);
        map["Places ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([places]() {
            *places = true;
            return true;
        }));
    }
    auto supported = std::make_shared<bool>(false);
    if (bSector) {
        prect = playout->m_prectSector;
        map["Sector x"] = TypeExposer<TRef<Number>>::Create(RectTransform::XMin(prect));
        map["Sector y"] = TypeExposer<TRef<Number>>::Create(RectTransform::YMin(prect));
        map["Sector width"] = TypeExposer<TRef<Number>>::Create(
            NumberTransform::Subtract(RectTransform::XMax(prect), RectTransform::XMin(prect)));
        map["Sector height"] = TypeExposer<TRef<Number>>::Create(
            NumberTransform::Subtract(RectTransform::YMax(prect), RectTransform::YMin(prect)));
        map["Sector text"] = Expose<ZString>(playout->m_pstrSector);
        map["Sector wait"] = Expose<ZString>(playout->m_pstrWait);
        map["Sector ready"] = TypeExposer<SupportFunction>::Create(SupportFunction([supported]() {
            *supported = true;
            return true;
        }));
    }

    const auto start = std::chrono::steady_clock::now();
    TRef<Image> pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, map));
    if (!pimage)
        return nullptr;
    pimage->Update(); // the part of the script that builds the layout for this window only runs now
    const bool bEmpty = pimage->GetBounds().GetRect().IsEmpty();
    const auto elapsed = std::chrono::steady_clock::now() - start;
    debugf("Loadout: %s took %d ms\n", szScript, (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
    if (bEmpty || (bEmbedded && !*embedded)) {
        debugf("Loadout: %s failed, see lua.log\n", szScript);
        return nullptr;
    }

    playout->m_bPlaces = *places;
    playout->m_bShipDoors = *places && *doors;
    playout->m_bShipDetails = *places && *details;
    if (*supported)
        playout->m_pmap = new DockedMap();
    playout->SetInfo(info);

    // the first one is on top
    if (*supported)
        playout->m_pimage = new GroupImage(playout->m_pmap, playout->m_pwrapShip, pimage);
    else
        playout->m_pimage = new GroupImage(playout->m_pwrapShip, pimage);
    return playout;
}

//////////////////////////////////////////////////////////////////////////////
//
// What a ship costs. The list and the button get the same shortfall, from
// GetShortfall in load.h.
//
//////////////////////////////////////////////////////////////////////////////

static ZString FormatPrice(Money price)
{
    return price > 0 ? FormatMoney(price) : ZString("Free");
}

LoadoutChoice GetShipChoice(int id, const ZString& strName, Money cost, Money shortfall, bool bLookingAt, const ZString& strFlying)
{
    LoadoutChoice choice;
    choice.id = id;
    choice.strName = strName;
    choice.strPrice = FormatPrice(cost);
    choice.bShort = shortfall > 0;
    if (choice.bShort)
        choice.strNote = FormatMoney(shortfall) + " short";
    else if (!strFlying.IsEmpty())
        choice.strNote = strFlying;
    else if (bLookingAt)
        choice.strNote = "Looking at";
    return choice;
}

LoadoutBuyButton GetBuyButton(Money cost, Money shortfall, bool bPaid, bool bOwned, bool bTeamCanCover, bool bModern)
{
    LoadoutBuyButton button;
    button.bEnabled = !bOwned && (shortfall <= 0 || bTeamCanCover);
    if (cost <= 0 || bPaid)
        return button; // it keeps "Confirm change"

    button.strText = button.strNarrow = "Buy ship";
    if (bModern && shortfall > 0) {
        button.strText = "Ask your team for " + FormatMoney(shortfall);
        button.strNarrow = "Ask team for " + FormatMoney(shortfall);
    }
    else if (bModern)
        button.strText = button.strNarrow = "Buy ship, " + FormatMoney(cost);
    return button;
}

//////////////////////////////////////////////////////////////////////////////
//
// What the numbers mean
//
//////////////////////////////////////////////////////////////////////////////

// The same names as in hullinfo.mdl and partinfo.mdl in Artwork
template <int count>
static const char* GetClassName(const char* const (&names)[count], int id)
{
    return id >= 0 && id < count && names[id] ? names[id] : "NA";
}

const char* GetDefenseName(DefenseTypeID defense)
{
    static const char* const c_names[] = {
        "Asteroid", "Light", "Medium", "Heavy", "Super Heavy", "Utility", "Light Base", "Heavy Base", "Ship Shield", "Base Shield",
    };
    return GetClassName(c_names, defense);
}

const char* GetWeaponDamageName(DamageTypeID damage)
{
    static const char* const c_names[] = {
        nullptr, "anti-utility", "light", "heavy", "light-medium", "very light", "medium-heavy", "medium-heavy", "stations", "asteroids",
        "repair", "very light", "heavy shields", "light shields", "special", "heavy", "very light", "stations", "light & medium",
    };
    return GetClassName(c_names, damage);
}

const char* GetMissileDamageName(DamageTypeID damage)
{
    static const char* const c_names[] = {
        nullptr, "anti-utility", "light", "heavy", "light-medium", "very light", "medium-heavy", nullptr, "stations", "asteroids",
    };
    return GetClassName(c_names, damage);
}

static ZString FormatNumber(float value)
{
    return ZString((int)(value + 0.5)); // rounded like the old loadout does
}

static float ClampBar(float part)
{
    return part > 0.0f ? std::min(part, 1.0f) : 0.0f; // 0 for a part that isn't a number as well
}

static LoadoutNumber GetNumber(const char* szLabel, float value, float most)
{
    return LoadoutNumber(szLabel, FormatNumber(value), ClampBar(value / most));
}

static LoadoutNumber GetPercent(const char* szLabel, float part, float most)
{
    return LoadoutNumber(szLabel, FormatNumber(100.0f * part) + "%", ClampBar(part / most));
}

static std::vector<LoadoutNumber> GetPartNumbers(IpartTypeIGC* ppartType, const IhullTypeIGC* phull, int amount)
{
    static const LoadoutLimits c_limits;

    switch (ppartType->GetEquipmentType()) {
    case ET_Weapon: {
        const WeaponNumbers numbers = GetWeaponNumbers(ppartType);
        return {
            GetNumber("Damage/sec", numbers.damage, c_limits.weaponDamage),
            GetNumber("Shots/sec", numbers.rate, c_limits.weaponRate),
            GetPercent("Signature", GetPartSignature(ppartType), c_limits.partSignature),
            GetNumber("Range", numbers.range, c_limits.weaponRange),
            GetNumber("Speed", numbers.speed, c_limits.weaponSpeed),
            LoadoutNumber("Damage class", GetWeaponDamageName(numbers.damageClass)),
        };
    }
    case ET_Magazine: {
        const MissileNumbers numbers = GetMissileNumbers(ppartType);
        return {
            GetNumber("Damage", numbers.damage, c_limits.missileDamage),
            GetPercent("Signature", GetPartSignature(ppartType), c_limits.partSignature),
            GetNumber("Range", numbers.range, c_limits.missileRange),
            GetNumber("Lock time", numbers.lockTime, c_limits.missileLockTime),
            GetPercent("Max lock", numbers.maxLock, 1.0f),
            LoadoutNumber("Damage class", GetMissileDamageName(numbers.damageClass)),
        };
    }
    case ET_Dispenser:
        if (HoldsProbes(ppartType)) {
            const ProbeNumbers numbers = GetProbeNumbers(ppartType);
            return {
                GetNumber("Hit points", numbers.hitPoints, c_limits.probeHitPoints),
                GetNumber("Lifespan", numbers.lifespan, c_limits.probeLifespan),
                GetPercent("Visibility", numbers.visibility, 1.0f),
                GetNumber("Range", numbers.scanRange, c_limits.probeScanRange),
            };
        }
        else {
            const MineNumbers numbers = GetMineNumbers(ppartType);
            return {
                GetNumber("Damage", numbers.damage, c_limits.mineDamage),
                GetNumber("Lifespan", numbers.lifespan, c_limits.mineLifespan),
                GetPercent("Visibility", numbers.visibility, 1.0f),
                GetNumber("Radius", numbers.radius, c_limits.mineRadius),
            };
        }
    case ET_Shield: {
        const ShieldNumbers numbers = GetShieldNumbers(ppartType);
        const DefenseTypeID c_shipShield = 8;
        return {
            GetNumber("Strength", numbers.strength, c_limits.shieldStrength),
            GetNumber("Recharge", numbers.recharge, c_limits.shieldRecharge),
            GetPercent("Signature", GetPartSignature(ppartType), c_limits.partSignature),
            LoadoutNumber("Defense type", numbers.defense == c_shipShield ? "normal" : "NA"),
        };
    }
    case ET_Cloak: {
        const CloakNumbers numbers = GetCloakNumbers(ppartType, phull, c_limits.cloakEnergy);
        return {
            GetPercent("Cloaking", numbers.cloaking, 1.0f),
            numbers.duration < 0 ? LoadoutNumber("Duration", "unlimited", 1.0f)
                : GetNumber("Duration", numbers.duration, numbers.longest),
        };
    }
    case ET_Afterburner: {
        const BoosterNumbers numbers = GetBoosterNumbers(ppartType, phull, c_limits.boosterThrust);
        return {
            GetNumber("Top speed", numbers.maxSpeed, numbers.fastest),
            GetNumber("Duration", numbers.duration, c_limits.boosterDuration),
            GetPercent("Signature", GetPartSignature(ppartType), c_limits.partSignature),
        };
    }
    case ET_ChaffLauncher:
        return { GetPercent("Strength", GetChaffStrength(ppartType), c_limits.chaffStrength) };
    case ET_Pack:
        return { LoadoutNumber("Quantity", ZString(amount)) };
    }
    return {};
}

//////////////////////////////////////////////////////////////////////////////
//
// NewLoadoutScreen
//
// Starts with the ship that Launch would launch, or the one we are aboard.
// Changes are only to our own copy of it, until they are bought. Leaving the
// screen drops the ones that weren't.
//
//////////////////////////////////////////////////////////////////////////////

static Screen* s_loadoutWithSector = nullptr;

bool HasShipSector(Screen* screen)
{
    return screen && screen == s_loadoutWithSector && trekClient.m_fm.IsConnected() && !Training::IsTraining();
}

class NewLoadoutScreen :
    public ShipEditor,
    public TrekClientEventSink,
    public IKeyboardInput
{
private:
    struct SlotPlace {
        EquipmentType   et;     // NA for cargo
        Mount           mount;

        bool operator==(const SlotPlace& other) const { return et == other.et && mount == other.mount; }
    };

    std::function<void()> m_close; // only in the ship room
    std::function<void(bool)> m_canLaunch;
    bool                m_bClosing = false;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    TRef<LoadoutLayout> m_playout;
    LiveViewRequest     m_view;
    LiveViewWait        m_wait;
    Time                m_timeSector;
    int                 m_idStation = -1;
    TRef<IKeyboardInput> m_pkeyboardDelegate;
    LoadoutInfo         m_info;
    ChatPanelReader     m_chatReader;
    IshipIGC*           m_pship = nullptr;  // our own copy, which also gives a docked ship the mass of one that is ready to launch
    bool                m_bCanAffordLaunch = true;
    bool                m_bEdited = false;  // it no longer follows the real ship
    IshipIGC*           m_pshipAboard = nullptr;    // only to see whether it changed
    IstationIGC*        m_pstation = nullptr;       // the same
    IhullTypeIGC*       m_phullFactory = nullptr;
    float               m_massFactory = 0.0f;
    float               m_signatureFactory = 0.0f;
    Time                m_timeRead;
    bool                m_bChanged = true;  // don't wait for the next reading

    std::vector<SlotPlace>  m_places;       // of the slots
    SlotPlace           m_pinned = {};
    std::vector<SlotPlace> m_pinLayout;
    bool                m_bPinned = false;
    WinPoint            m_pinSize = WinPoint(0, 0);
    int                 m_idHullPointed = c_idNoChoice;
    int                 m_iSlotPointed = -1;
    int                 m_iSlotOpen = -1;   // the one that the list of parts is for
    int                 m_idChoicePointed = c_idNoChoice;

    std::vector<ShipOffer>  m_offers;
    std::vector<ShipOffer>  m_stripOffers;
    Time                m_timeOffers;
    bool                m_bNewOffers = true;
    bool                m_bModernOffers = false;
    std::map<IhullTypeIGC*, Money> m_costs; // of the other ships, with the parts they would come with

    // What was clicked or pressed. These can replace this screen or the list, so they wait until the input has been dealt with.
    std::vector<std::function<void()>> m_pending;

    void DeleteCopy()
    {
        if (m_pship) {
            m_pship->Terminate();
            m_pship->Release();
            m_pship = nullptr;
        }
    }

    bool CopyShip(IshipIGC* pship)
    {
        // No two ships can have the same number, or the second isn't made. The old loadout uses -2, and can open before this
        // screen has gone, or the other way around. Temporary ships use -3.
        // A hotkey can open the standalone screen before the ship room is gone.
        const ShipID c_sidCopy = m_close ? (ShipID)-5 : (ShipID)-4;

        DeleteCopy();
        m_pship = trekClient.CreateEmptyShip(c_sidCopy);
        if (!m_pship)
            return false;
        m_pship->SetBaseHullType(pship->GetBaseHullType());
        for (PartLinkIGC* plink = pship->GetParts()->first(); plink != NULL; plink = plink->next()) {
            IpartIGC* ppart = plink->data();
            m_pship->CreateAndAddPart(ppart->GetPartType(), ppart->GetMountID(), ppart->GetAmount());
        }
        return true;
    }

    void SetStatistic(LoadoutStatisticID id, float value, float valueFactory, float most)
    {
        m_info.stats[id] = LoadoutStatistic(FormatNumber(value), ClampBar(value / most), ClampBar(valueFactory / most));
    }

    void ReadHull(IstationIGC* pstation, bool bLog)
    {
        IhullTypeIGC* phullBase = m_pship->GetBaseHullType();
        const IhullTypeIGC* phull = m_pship->GetHullType();

        m_info.strHull = phull->GetName();
        m_info.strModel = phull->GetModelName();
        m_info.strPrice = FormatPrice(m_pship->GetValue());
        m_info.strDescription = phull->GetDescription();
        m_info.strDefense = GetDefenseName(phull->GetDefenseType());
        m_info.cCashSlots = GetCashOnlySlots(phullBase);

        if (m_phullFactory != phullBase) {
            m_phullFactory = phullBase;
            GetFactoryLoadout(phullBase, pstation, &m_massFactory, &m_signatureFactory);
        }

        static const LoadoutLimits c_limits;
        const ShipStatistics ship = GetShipStatistics(phull, m_pship->GetMass(), m_pship->GetSignature());
        const ShipStatistics factory = GetShipStatistics(phullBase, m_massFactory, m_signatureFactory);
        SetStatistic(lsMaxSpeed, ship.maxSpeed, factory.maxSpeed, c_limits.maxSpeed);
        SetStatistic(lsAcceleration, ship.acceleration, factory.acceleration, c_limits.acceleration);
        SetStatistic(lsTurnRate, ship.turnRate, factory.turnRate, c_limits.turnRate);
        SetStatistic(lsHitPoints, ship.hitPoints, factory.hitPoints, c_limits.hitPoints);
        SetStatistic(lsEnergy, ship.energy, factory.energy, c_limits.energy);
        SetStatistic(lsScanRange, ship.scanRange, factory.scanRange, c_limits.scanRange);
        // the bar is longer for a ship that is harder to see, like the old one
        SetStatistic(lsSignature, 1.0f / ship.signature, 1.0f / factory.signature, c_limits.signature);
        m_info.stats[lsSignature].strValue = FormatNumber(100.0f * ship.signature) + "%";
        if (bLog)
            LogShipStatistics(phullBase->GetName(), ship, factory);
    }

    void DescribePart(LoadoutSlot& slot, IpartTypeIGC* ppartType, int amount)
    {
        slot.strName = ppartType->GetName();
        const char* model = ppartType->GetModelName();
        slot.strModel = model ? model : "";
        slot.picture = GetShopArt(model ? model : "", false, false);
        slot.art = GetBuyArt(OT_partType, ppartType->GetEquipmentType(), false, c_bShopArt);
        slot.strTitle = slot.strName;
        slot.strDescription = ppartType->GetDescription();
        slot.numbers = GetPartNumbers(ppartType, m_pship->GetHullType(), amount);
    }

    // The gunners are those of the real ship, because the copy has none.
    LoadoutSlot ReadSlot(LoadoutGroup group, EquipmentType et, Mount mount, IshipIGC* pship)
    {
        LoadoutSlot slot;
        slot.group = group;

        IpartIGC* ppart = m_pship->GetMountedPart(et, mount);
        if (!ppart) {
            // the words of partinfo.mdl
            if (group == LoadoutGroup::Cargo) {
                slot.strTitle = "Cargo slot";
                slot.strDescription = "Can hold any type of part";
            }
            else switch (et) {
            case ET_Weapon:
                slot.strTitle = group == LoadoutGroup::Turrets ? "Turret" : "Weapon slot";
                slot.strDescription = "Can hold either a projectile or energy weapon";
                break;
            case ET_Magazine:
                slot.strTitle = "Missile slot";
                slot.strDescription = "Holds one pack of missiles";
                break;
            case ET_Dispenser:
                slot.strTitle = "Dispenser slot";
                slot.strDescription = "Can hold probes and mines";
                break;
            case ET_Shield:
                slot.strTitle = "Shield slot";
                slot.strDescription = "Holds one ship shield";
                break;
            case ET_Cloak:
                slot.strTitle = "Cloak slot";
                slot.strDescription = "Can hold a cloaking device";
                break;
            case ET_Afterburner:
                slot.strTitle = "Afterburner slot";
                slot.strDescription = "Can hold an afterburner";
                break;
            case ET_ChaffLauncher:
                slot.strTitle = "Chaff slot";
                slot.strDescription = "Can hold a chaff";
                break;
            }
        }
        else {
            const ObjectType type = ppart->GetObjectType();
            DescribePart(slot, ppart->GetPartType(), ppart->GetAmount());
            if (type == OT_pack || IlauncherIGC::IsLauncher(type))
                slot.strAmount = ZString((int)ppart->GetAmount());
        }

        if (group == LoadoutGroup::Turrets) {
            // the turrets of another hull can start at another mount
            const IhullTypeIGC* phullReal = pship->GetBaseHullType();
            const Mount mountReal = mount - m_pship->GetBaseHullType()->GetMaxFixedWeapons() + phullReal->GetMaxFixedWeapons();
            IshipIGC* pgunner = mountReal < phullReal->GetMaxWeapons() ? pship->GetGunner(mountReal) : NULL;
            slot.strAmount = pgunner ? pgunner->GetName() : "Open";
        }
        return slot;
    }

    void ReadSlots(IshipIGC* pship)
    {
        const IhullTypeIGC* phull = m_pship->GetHullType();
        m_info.slots.clear();
        m_places.clear();
        auto fnAdd = [this, pship](LoadoutGroup group, EquipmentType et, Mount mount) {
            m_info.slots.push_back(ReadSlot(group, et, mount, pship));
            m_places.push_back({ et, mount });
        };

        for (Mount mount = 0; mount < phull->GetMaxFixedWeapons(); ++mount)
            fnAdd(LoadoutGroup::Weapons, ET_Weapon, mount);
        if (phull->GetPartMask(ET_Magazine, 0))
            fnAdd(LoadoutGroup::Missiles, ET_Magazine, 0);
        for (Mount mount = phull->GetMaxFixedWeapons(); mount < phull->GetMaxWeapons(); ++mount)
            fnAdd(LoadoutGroup::Turrets, ET_Weapon, mount);
        for (EquipmentType et : { ET_Afterburner, ET_Shield, ET_Cloak, ET_Dispenser, ET_ChaffLauncher }) {
            if (phull->GetPartMask(et, 0))
                fnAdd(LoadoutGroup::Equipment, et, 0);
        }
        for (Mount i = 0; i < c_maxCargo; ++i)
            fnAdd(LoadoutGroup::Cargo, NA, i - c_maxCargo);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Prices and lists
    //
    //////////////////////////////////////////////////////////////////////////////

    static Money GetUnlimitedMoney() { return 0x7fffffff; } // the old loadout puts ships together with this too

    // What picking this ship would give us, so that its line agrees with the button after that
    Money GetCost(IhullTypeIGC* phull, IstationIGC* pstation)
    {
        if (phull == m_pship->GetBaseHullType())
            return m_pship->GetValue();

        auto found = m_costs.find(phull);
        if (found == m_costs.end()) {
            IshipIGC* pship = CreateShipToBuy(pstation, phull);
            found = m_costs.insert({ phull, pship->GetValue() }).first;
            pship->Terminate();
            pship->Release();
        }
        return found->second;
    }

    bool IsOwned() const
    {
        IshipIGC* pship = trekClient.GetShip();
        return pship->GetBaseHullType() && m_pship->EquivalentShip(pship);
    }

    static LoadoutBuyButton GetButton(IhullTypeIGC* phull, Money cost, bool bOwned, bool bModern)
    {
        IshipIGC* pship = trekClient.GetShip();
        const Money shortfall = GetShortfall(cost);
        const bool bPaid = phull == pship->GetBaseHullType() && cost <= pship->GetValue();
        return GetBuyButton(cost, shortfall, bPaid, bOwned, shortfall > 0 && CanTeamCover(shortfall), bModern);
    }

    // The same ship if there is no other
    IhullTypeIGC* FindNextHull(bool bForward) const
    {
        std::vector<IhullTypeIGC*> hulls;
        size_t iCurrent = 0;
        for (const ShipOffer& offer : m_offers) {
            if (!offer.strUnlock.IsEmpty())
                continue;
            if (offer.phull == m_pship->GetBaseHullType())
                iCurrent = hulls.size();
            hulls.push_back(offer.phull);
        }
        return hulls.empty() ? m_pship->GetBaseHullType() : hulls[(iCurrent + (bForward ? 1 : hulls.size() - 1)) % hulls.size()];
    }

    void ReadOffers(IstationIGC* pstation)
    {
        const bool bModern = GetWindow()->IsModernShipList();
        const Time now = Time::Now();
        if (m_bNewOffers || bModern != m_bModernOffers || now - m_timeOffers > 2.0f) {
            m_offers = GetShipOffers(pstation, m_pship->GetBaseHullType(), bModern);
            if (c_bShipStrip && c_bShipPlaces)
                m_stripOffers = bModern ? m_offers : GetShipOffers(pstation, m_pship->GetBaseHullType(), true);
            m_timeOffers = now;
            m_bNewOffers = false;
            m_bModernOffers = bModern;
        }
        m_info.bCanSwitch = FindNextHull(true) != m_pship->GetBaseHullType();
    }

    void ReadShipList(IshipIGC* pshipSource, IstationIGC* pstation,
        const std::vector<ShipOffer>& offers, std::vector<LoadoutChoice>& choices)
    {
        const bool bAboard = pshipSource != trekClient.GetShip();
        for (const ShipOffer& offer : offers) {
            const int id = offer.phull->GetObjectID();
            const char* szFlying = offer.phull != pshipSource->GetBaseHullType() ? "" : bAboard ? "Aboard now" : "Flying now";
            if (offer.strUnlock.IsEmpty()) {
                const Money cost = GetCost(offer.phull, pstation);
                choices.push_back(GetShipChoice(id, offer.phull->GetName(), cost, GetShortfall(cost),
                    offer.phull == m_pship->GetBaseHullType(), szFlying));
            }
            else {
                LoadoutChoice choice;
                choice.id = id;
                choice.strName = offer.phull->GetName();
                choice.strPrice = FormatPrice(offer.phull->GetPrice());
                choice.strNote = offer.strUnlock;
                choice.bLocked = true;
                choices.push_back(choice);
            }
            LoadoutChoice& choice = choices.back();
            choice.strNote = ShipNeedText(choice.bLocked, choice.bShort, (PCC)choice.strNote).c_str();
            const char* model = offer.phull->GetModelName();
            choice.strModel = model ? model : "";
            choice.strFlying = szFlying;
            const char* icon = offer.phull->GetIconName();
            choice.strIcon = icon ? icon : "";
            choice.picture = GetShopArt((PCC)choice.strModel, true, true);
            choice.art = GetBuyArt(OT_hullType, -1, !offer.phull->HasCapability(c_habmFighter), c_bShopArt);
        }
    }

    void ReadPartList(IstationIGC* pstation)
    {
        const SlotPlace& place = m_places[m_iSlotOpen];
        const bool bCargo = place.et == NA;
        const IhullTypeIGC* phull = m_pship->GetHullType();

        LoadoutChoice choiceEmpty;
        choiceEmpty.id = c_idEmptySlot;
        choiceEmpty.strName = "Make slot empty";
        m_info.choices.push_back(choiceEmpty);

        bool bPointed = m_idChoicePointed == c_idEmptySlot;
        for (PartTypeLinkIGC* plink = trekClient.m_pCoreIGC->GetPartTypes()->first(); plink != NULL; plink = plink->next()) {
            IpartTypeIGC* ppartType = plink->data();
            if (!IsSoldAt(pstation, ppartType))
                continue;
            if (!bCargo && (ppartType->GetEquipmentType() != place.et || !phull->CanMount(ppartType, place.mount)))
                continue;

            const int amount = ppartType->GetAmount(m_pship);
            LoadoutChoice choice;
            choice.id = ppartType->GetObjectID();
            choice.strName = ppartType->GetName();
            Money price = ppartType->GetPrice();
            if (IlauncherTypeIGC::IsLauncherType(ppartType->GetEquipmentType()))
                price *= amount;
            if (price > 0)
                choice.strPrice = FormatMoney(price);
            choice.bOther = bCargo && !CanMountAnywhere(phull, ppartType);
            const char* model = ppartType->GetModelName();
            choice.picture = GetShopArt(model ? model : "", false, true);
            choice.art = GetBuyArt(OT_partType, ppartType->GetEquipmentType(), false, c_bShopArt);
            m_info.choices.push_back(choice);

            if (choice.id == m_idChoicePointed) {
                bPointed = true;
                m_info.bDetails = true;
                m_info.details = LoadoutSlot();
                DescribePart(m_info.details, ppartType, amount);
            }
        }

        if (!bPointed)
            m_idChoicePointed = c_idNoChoice;
        IpartIGC* ppart = m_pship->GetMountedPart(place.et, place.mount);
        m_info.idLit = bPointed ? m_idChoicePointed : ppart ? ppart->GetPartType()->GetObjectID() : c_idNoChoice;
    }

    void ReadList(IshipIGC* pshipSource, IstationIGC* pstation)
    {
        m_info.choices.clear();
        m_info.idLit = c_idNoChoice;
        m_info.bDetails = false;
        if (m_info.list == LoadoutList::Ships) {
            ReadShipList(pshipSource, pstation, m_offers, m_info.choices);
            m_info.idLit = m_pship->GetBaseHullType()->GetObjectID();
        }
        else if (m_info.list != LoadoutList::None)
            ReadPartList(pstation);
    }

    void CloseList()
    {
        m_info.list = LoadoutList::None;
        m_iSlotOpen = -1;
        m_idChoicePointed = c_idNoChoice;
        m_bChanged = true;
    }

    void OpenList(LoadoutList list, int iSlot)
    {
        CloseList();
        m_info.list = list;
        m_iSlotOpen = iSlot;
        m_bNewOffers = true;
        ++m_info.cListsShown;
    }

    // What the list and the button say for each ship, once for each time the screen opens
    void LogOffers()
    {
        debugf("Loadout ships: with $%d and a ship worth $%d\n", (int)trekClient.GetShipMoney(), (int)trekClient.GetShip()->GetValue());
        for (const ShipOffer& offer : m_offers) {
            if (!offer.strUnlock.IsEmpty()) {
                debugf("Loadout ships: %s is locked: %s\n", offer.phull->GetName(), (PCC)offer.strUnlock);
                continue;
            }
            const Money cost = GetCost(offer.phull, m_pstation);
            const LoadoutChoice choice = GetShipChoice(0, offer.phull->GetName(), cost, GetShortfall(cost), false, "");
            const LoadoutBuyButton button = GetButton(offer.phull, cost, false, true);
            debugf("Loadout ships: %s, list \"%s\" \"%s\", button \"%s\"%s\n", offer.phull->GetName(), (PCC)choice.strPrice,
                (PCC)choice.strNote, (PCC)button.strText, button.bEnabled ? "" : " unlit");
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Reading the game
    //
    //////////////////////////////////////////////////////////////////////////////

    // Ours, or the one we are aboard. NULL while it isn't at a base
    static IshipIGC* GetSourceShip()
    {
        IshipIGC* pship = trekClient.GetShip();
        IshipIGC* pshipSource = pship ? pship->GetSourceShip() : NULL;
        return pshipSource && pshipSource->GetBaseHullType() && pshipSource->GetStation() && trekClient.GetSide() ? pshipSource : NULL;
    }

    static IstationIGC* GetStation()
    {
        IshipIGC* pshipSource = GetSourceShip();
        return pshipSource ? pshipSource->GetStation() : NULL;
    }

    void ReadShip()
    {
        // there is no base for a moment while launching, and then the last ship stays
        IshipIGC* pshipSource = GetSourceShip();
        if (!pshipSource)
            return;
        IshipIGC* pship = trekClient.GetShip();
        IstationIGC* pstation = pshipSource->GetStation();

        // what was chosen at another base or before boarding a ship may not fit here
        if (pstation != m_pstation || pship->GetParentShip() != m_pshipAboard) {
            if (m_bPinned)
                m_iSlotPointed = -1;
            m_bPinned = false;
            m_idHullPointed = c_idNoChoice;
            m_pstation = pstation;
            m_pshipAboard = pship->GetParentShip();
            m_bEdited = false;
            m_bNewOffers = true;
            m_costs.clear();
            CloseList();
        }

        const Money value = pship->GetValue();
        m_info.strShipValue = value > 0 ? "+ " + FormatMoney(value) + " ship" : ZString();
        const bool bCopy = !m_pship || (!m_bEdited && !m_pship->EquivalentShip(pshipSource));
        if (bCopy) {
            m_bNewOffers = true;
            if (!CopyShip(pshipSource))
                return;
        }
        const bool bNewHull = m_pship->GetBaseHullType() != m_phullFactory;
        ReadHull(pstation, bCopy || bNewHull); // even for the same ship, because research can improve it
        ReadSlots(pshipSource);
        if (m_bPinned && (bNewHull || m_pinLayout != m_places)) {
            m_bPinned = false;
            m_iSlotPointed = -1;
            if (m_iSlotOpen >= 0)
                CloseList();
        }
        if (m_iSlotOpen >= (int)m_places.size())
            CloseList();
        if (m_iSlotPointed >= (int)m_places.size())
            m_iSlotPointed = -1;
        for (int i = 0; i < c_cSavedLoadouts; ++i) {
            m_info.rgbSaved[i] = trekClient.m_customLoadouts
                && trekClient.GetLoadoutLink(m_pship->GetBaseHullType(), trekClient.m_customLoadouts[i]) != NULL;
        }

        const Money cost = m_pship->GetValue();
        const bool bOwned = IsOwned();
        m_info.buy = GetButton(m_pship->GetBaseHullType(), cost, bOwned, GetWindow()->IsModernBuyButton());
        m_bCanAffordLaunch = bOwned || !m_bEdited || GetShortfall(cost) == 0;
        ReadOffers(pstation);
        if (c_bShipStrip && c_bShipPlaces) {
            m_info.idPreview = m_pship->GetBaseHullType()->GetObjectID();
            m_info.hulls.clear();
            ReadShipList(pshipSource, pstation, m_stripOffers, m_info.hulls);
        }
        ReadList(pshipSource, pstation);
        if (!m_info.bDetails && (m_idHullPointed != c_idNoChoice ||
            (m_info.list == LoadoutList::Ships && m_idChoicePointed != c_idNoChoice))) {
            const bool strip = m_idHullPointed != c_idNoChoice;
            const int id = strip ? m_idHullPointed : m_idChoicePointed;
            for (const LoadoutChoice& choice : strip ? m_info.hulls : m_info.choices) {
                if (choice.id == id && choice.bLocked) {
                    m_info.bDetails = true;
                    m_info.details = LoadoutSlot();
                    m_info.details.strTitle = choice.strName;
                    m_info.details.strDescription = choice.strNote;
                    break;
                }
            }
        }
        m_bChanged = false;
    }

    IstationIGC* GetDoorStation() const
    {
        if (!c_bShipDoors || m_close || Training::IsTraining() || !trekClient.GetShip())
            return nullptr;
        IstationIGC* pstation = trekClient.GetShip()->GetStation();
        return pstation && pstation->GetCluster() ? pstation : nullptr;
    }

    void PickDoor(int button, int base, int shownCount)
    {
        IstationIGC* pstation = GetDoorStation();
        if (!pstation)
            return;
        const int count = GetDoorCount(pstation->GetStationType()->GetLaunchSlots(), IsFeatureOn(Feature::LaunchDoor));
        const bool busy = trekClient.IsLockedDown() || LiveBaseReader::IsMovingQuietly();
        if (count == shownCount && CanPickDoor(count, button, base, pstation->GetObjectID(), busy))
            trekClient.SetLaunchDoor(pstation, GetDoorSlot(button));
    }

    void ReadGame()
    {
        ReadBaseStatus(m_info);
        IstationIGC* station = GetDoorStation();
        m_info.idDoorBase = station ? station->GetObjectID() : -1;
        m_info.cDoors = station ? GetDoorCount(station->GetStationType()->GetLaunchSlots(), IsFeatureOn(Feature::LaunchDoor)) : 0;
        m_info.litDoor = station ? GetLitDoor(m_info.cDoors, trekClient.GetLaunchDoor(station)) : 0;
        m_info.strShipDoorLine = ShipDoorLine(m_info.cDoors, m_info.litDoor).c_str();
        if (!m_close)
            m_chatReader.Read(m_info.chat);
        if (ConsoleImage* pconsole = GetWindow()->GetConsoleImage())
            m_info.strHud = pconsole->GetHudText();
        m_info.bModernPictures = GetWindow()->IsModernPartPictures();

        // the rest takes longer to read
        const Time now = Time::Now();
        if (!m_pship || m_bChanged || now - m_timeRead >= 0.2f) {
            m_timeRead = now;
            ReadShip();
        }
        const float secondsLeft = HangarSecondsLeft();
        const bool open = HangarLaunchOpen(secondsLeft);
        m_info.bCanLaunch = m_bCanAffordLaunch && open;
        m_info.strShipCount = GetStation() && UsesHangarStart(trekClient.MyMission())
            ? ShipCountLine(GetHangarNumber(secondsLeft), open, GetWindow()->IsStartCovered()).c_str() : "";
        m_info.iPinned = -1;
        if (m_bPinned) {
            const auto it = std::find(m_places.begin(), m_places.end(), m_pinned);
            if (it == m_places.end() || m_pinSize != GetEngine()->GetResolutionSizeModifiable()->GetValue() || !GetStation())
                m_bPinned = false;
            else
                m_info.iPinned = (int)(it - m_places.begin());
        }
        m_info.iPointed = GetDetailSlot((int)m_places.size(), m_iSlotPointed, m_iSlotOpen, m_info.iPinned);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Changing the ship
    //
    //////////////////////////////////////////////////////////////////////////////

    void OnEdited()
    {
        m_bEdited = true;
        m_bChanged = true;
    }

    // With the parts of a saved loadout, or the default ones if there is none
    void PutTogether(IstationIGC* pstation, IhullTypeIGC* phull, int iSaved)
    {
        while (PartLinkIGC* plink = m_pship->GetParts()->first())
            plink->data()->Terminate();
        trekClient.ReplaceLoadout(m_pship, pstation, phull, GetUnlimitedMoney(), trekClient.m_customLoadouts[iSaved]);
        trekClient.PlaySoundEffect(mountSound);
        OnEdited();
    }

    void ChooseHull(IhullTypeIGC* phull)
    {
        IstationIGC* pstation = GetStation();
        if (!pstation || !phull || phull == m_pship->GetBaseHullType() || !IsSoldAt(pstation, phull))
            return;
        if (m_info.list != LoadoutList::Ships)
            CloseList(); // its slot is gone
        PutTogether(pstation, phull, 0);
        m_bNewOffers = true;
    }

    void ChoosePart(int id)
    {
        IstationIGC* pstation = GetStation();
        if (pstation && m_iSlotOpen >= 0 && m_iSlotOpen < (int)m_places.size()) {
            const SlotPlace place = m_places[m_iSlotOpen];
            IpartTypeIGC* ppartType = id == c_idEmptySlot ? NULL : trekClient.m_pCoreIGC->GetPartType(id);
            if (id == c_idEmptySlot || (ppartType && IsSoldAt(pstation, ppartType))) {
                MountPart(m_pship, place.et, place.mount, ppartType);
                trekClient.PlaySoundEffect(ppartType ? mountSound : unmountSound);
                OnEdited();
            }
        }
        CloseList();
    }

    void ChooseDefault()
    {
        IstationIGC* pstation = GetStation();
        if (!pstation)
            return;
        Money budget = GetUnlimitedMoney();
        trekClient.BuyDefaultLoadout(m_pship, pstation, m_pship->GetBaseHullType(), &budget);
        trekClient.SaveCustomLoadout(m_pship, 0); // as the old loadout does, for the next time this ship is chosen
        trekClient.PlaySoundEffect(mountSound);
        OnEdited();
    }

    void DoSaved(int iSaved, bool bSave)
    {
        IstationIGC* pstation = GetStation();
        if (!pstation || !trekClient.m_customLoadouts)
            return;
        IhullTypeIGC* phull = m_pship->GetBaseHullType();
        if (bSave) {
            trekClient.SaveCustomLoadout(m_pship, iSaved);
            trekClient.PostText(false, "Saved %s loadout %d", phull->GetName(), iSaved);
            if (trekClient.SaveCustomLoadoutFile())
                trekClient.PlaySoundEffect(positiveButtonClickSound);
            m_bChanged = true;
        }
        else if (pstation->CanBuy(phull)) { // or it would become another ship
            PutTogether(pstation, phull, iSaved);
            trekClient.PostText(false, "Loaded %s loadout %d", phull->GetName(), iSaved);
        }
        else
            trekClient.PostText(false, "This base doesn't have the %s", phull->GetName());
    }

    void Purchase(bool bLaunch)
    {
        // Leaving another ship gets us the last used one, and so does the next game.
        const bool bAboard = trekClient.GetShip()->GetParentShip() != NULL;
        trekClient.RememberShip(m_pship, true);
        if (bAboard)
            trekClient.DisembarkAndBuy(m_pship, bLaunch);
        else
            trekClient.BuyLoadout(m_pship, bLaunch);
        m_bChanged = true;
    }

    void Buy()
    {
        if (!GetStation() || trekClient.IsLockedDown() || IsOwned())
            return;
        // what the button says can be a moment old, so this works it out again
        const Money shortfall = GetShortfall(m_pship->GetValue());
        if (shortfall == 0)
            Purchase(false);
        else if (CanTeamCover(shortfall)) {
            debugf("Loadout: asking the team for $%d for a %s\n", (int)shortfall, m_pship->GetBaseHullType()->GetName());
            AskTeamForMoney(shortfall, m_pship->GetBaseHullType());
        }
    }

    void Launch()
    {
        if (!HangarLaunchOpen(HangarSecondsLeft()))
            return;
        if (!GetStation() || trekClient.IsLockedDown())
            return;
        if (!m_bEdited || IsOwned()) {
            // aboard another ship this gets us the last used one, which is saved already
            if (!trekClient.GetShip()->GetParentShip())
                trekClient.RememberShip(trekClient.GetShip(), m_bEdited);
            LaunchFromHangar();
        }
        else if (GetShortfall(m_pship->GetValue()) == 0)
            Purchase(true);
    }

    void UpdateSector()
    {
        if (!m_playout->HasSector())
            return;
        IstationIGC* station = GetWindow()->GetViewMode() == TrekWindow::vmLoadout && HasShipSector(this) ? GetStation() : NULL;
        IclusterIGC* wanted = station ? station->GetCluster() : NULL;
        if (!wanted || trekClient.IsLockedDown()) {
            m_playout->SetSector(NULL, "");
            if (!wanted)
                m_idStation = -1;
            return;
        }

        const Time now = Time::Now();
        float dt = 0.0f;
        if (m_idStation != station->GetObjectID()) {
            if (m_idStation == -1)
                trekClient.LookAtSector(NULL);
            else if (trekClient.GetViewCluster() == wanted)
                trekClient.RequestViewCluster(NULL);
            m_idStation = station->GetObjectID();
            m_view = LiveViewRequest();
            m_wait = LiveViewWait();
        }
        else
            dt = now - m_timeSector;
        m_timeSector = now;

        const int id = wanted->GetObjectID();
        auto received = []() {
            IclusterIGC* cluster = trekClient.GetViewCluster();
            return cluster ? (int)cluster->GetObjectID() : c_noLiveSector;
        };
        if (m_view.Update(received(), id, dt) != c_noLiveSector)
            trekClient.RequestViewCluster(wanted);
        const int shown = trekClient.GetCluster() == wanted ? received() : c_noLiveSector;
        m_wait.Update(shown, id, dt);
        m_playout->SetSector(ShowShipSector(id, shown, station != NULL) ? wanted : NULL,
            wanted->GetName(), m_wait.GetText(wanted->GetName()).c_str());
    }

    void DoAction(const std::string& strAction, bool bControl)
    {
        if (strAction == "back") {
            if (!m_close)
                GetWindow()->SetViewMode(TrekWindow::vmHangar);
            else if (GetWindow()->GetOverlayFlags() & c_omBanishablePanes)
                GetWindow()->TurnOffOverlayFlags(c_omBanishablePanes);
            else if (GetShipBack(true, HasOpenList()) == ShipBack::List)
                CloseList();
            else
                m_bClosing = true;
        }
        else if (strAction == "launch")
            Launch();
        else if (strAction == "default")
            ChooseDefault();
        else if (strAction == "buy")
            Buy();
        else if (strAction == "chat.type")
            GetWindow()->StartTyping();
        else if (strAction == "sector.large" && HasShipSector(this) && !HasOpenList())
            m_playout->SwapViews();
        else if (strAction == "ships") {
            if (m_info.list == LoadoutList::Ships)
                CloseList();
            else
                OpenList(LoadoutList::Ships, -1);
        }
        else if (strAction == "previous" || strAction == "next") {
            ChooseHull(FindNextHull(strAction == "next"));
            ++m_info.cListsShown; // an open list scrolls along
        }
        else if (strAction.compare(0, 6, "saved.") == 0)
            DoSaved(strAction[6] - '0', bControl);
    }

    void OnLayoutEvent(LoadoutEvent event, int id, bool bOn)
    {
        // the mouse can be on the next slot or choice before it leaves the last one
        switch (event) {
        case LoadoutEvent::PointSlot:
            if (bOn)
                m_iSlotPointed = id;
            else if (m_iSlotPointed == id)
                m_iSlotPointed = -1;
            break;
        case LoadoutEvent::PointChoice:
            if (bOn)
                m_idChoicePointed = id;
            else if (m_idChoicePointed == id)
                m_idChoicePointed = c_idNoChoice;
            m_bChanged = true;
            break;
        case LoadoutEvent::ClickSlot:
            m_pending.push_back([this, id]() {
                if (id < 0 || id >= (int)m_places.size())
                    return;
                if (m_playout->HasShipDetails()) {
                    m_pinned = m_places[id];
                    m_pinLayout = m_places;
                    m_pinSize = GetEngine()->GetResolutionSizeModifiable()->GetValue();
                    m_bPinned = true;
                }
                if (m_iSlotOpen == id)
                    CloseList();
                else
                    OpenList(m_places[id].et == NA ? LoadoutList::CargoParts : LoadoutList::Parts, id);
            });
            break;
        case LoadoutEvent::PointHull:
            if (bOn)
                m_idHullPointed = id;
            else if (m_idHullPointed == id)
                m_idHullPointed = c_idNoChoice;
            m_bChanged = true;
            break;
        case LoadoutEvent::ShipPage:
            if (m_idHullPointed != c_idNoChoice) {
                m_idHullPointed = c_idNoChoice;
                m_bChanged = true;
            }
            m_pending.push_back([this, id]() { m_playout->TurnPage(id); });
            break;
        case LoadoutEvent::ClickHull:
            m_pending.push_back([this, id]() {
                IstationIGC* pstation = GetStation();
                if (!pstation || pstation != m_pstation)
                    return;
                for (const ShipOffer& offer : GetShipOffers(pstation, m_pship->GetBaseHullType(), true)) {
                    if (offer.phull->GetObjectID() == id && offer.strUnlock.IsEmpty()) {
                        ChooseHull(trekClient.m_pCoreIGC->GetHullType(id));
                        break;
                    }
                }
            });
            break;
        case LoadoutEvent::ClickChoice:
            m_pending.push_back([this, id]() {
                if (m_info.list == LoadoutList::Ships)
                    ChooseHull(trekClient.m_pCoreIGC->GetHullType(id)); // the list stays open, to look at one after another
                else
                    ChoosePart(id);
            });
            break;
        }
    }

public:
    NewLoadoutScreen(UiEngine& uiEngine, int pointed = -1, const std::function<void()>& close = nullptr,
        const std::function<void(bool)>& canLaunch = nullptr) :
        m_close(close), m_canLaunch(canLaunch)
    {
        ReadGame();
        if (m_close) {
            if (!m_pship || !m_pstation)
                return;
            IhullTypeIGC* hull = pointed >= 0 ? trekClient.m_pCoreIGC->GetHullType((HullID)pointed) : nullptr;
            const int own = m_pship->GetBaseHullType()->GetObjectID();
            const int start = ShipEditorStart(pointed, hull && IsSoldAt(m_pstation, hull), own);
            if (start != own) {
                ChooseHull(hull);
                ReadGame();
            }
        }

        LoadoutLayout::Actions actions;
        for (const std::string& strAction : LoadoutLayout::GetActionNames()) {
            if (strAction.compare(0, 5, "door.") == 0) {
                if (c_bShipDoors && c_bShipPlaces && !m_close) {
                    const int button = strAction[5] - '0';
                    actions[strAction] = [this, button]() {
                        const int base = m_info.idDoorBase, count = m_info.cDoors;
                        m_pending.push_back([this, button, base, count]() { PickDoor(button, base, count); });
                        return true;
                    };
                }
                continue;
            }
            if (m_close && (strAction == "launch" || strAction == "chat.type")) {
                // An older script asks for these before we can tell that it has no editor.
                actions[strAction] = []() { return true; };
                continue;
            }
            actions[strAction] = [this, strAction]() {
                if (IsHangarLaunchAction(strAction) && !HangarLaunchOpen(HangarSecondsLeft()))
                    return true;
                const bool bControl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                m_pending.push_back([this, strAction, bControl]() { DoAction(strAction, bControl); });
                return true;
            };
        }
        if (c_bShipStrip && c_bShipPlaces) {
            actions["ships.previous"] = [this]() { OnLayoutEvent(LoadoutEvent::ShipPage, -1, true); return true; };
            actions["ships.next"] = [this]() { OnLayoutEvent(LoadoutEvent::ShipPage, 1, true); return true; };
        }
        if (c_bShipDetails && c_bShipPlaces) {
            actions["part.change"] = [this]() {
                if (m_bPinned && m_info.list == LoadoutList::None && m_info.iPinned >= 0)
                    OnLayoutEvent(LoadoutEvent::ClickSlot, m_info.iPinned, true);
                return true;
            };
        }
        // A mouse event can still belong to the image that was just taken down.
        const auto alive = m_alive;
        if (m_close) {
            for (auto& action : actions) {
                const auto run = action.second;
                action.second = [alive, run]() {
                    return !*alive || !GetWindow()->GetPopupContainer()->IsEmpty() || run();
                };
            }
        }
        m_playout = LoadoutLayout::Create(uiEngine, GetModeler(), GetWindow()->GetTime(), m_info, actions,
            [this, alive](LoadoutEvent event, int id, bool bOn) {
                if (*alive && (!m_close || GetWindow()->GetPopupContainer()->IsEmpty()))
                    OnLayoutEvent(event, id, bOn);
            },
            !m_close && c_bShipSector && trekClient.m_fm.IsConnected() && !Training::IsTraining(), !!m_close);
        if (!IsLoaded())
            return;
        if (m_canLaunch)
            m_canLaunch(m_info.bCanLaunch);
        LogOffers();

        m_pkeyboardDelegate = IKeyboardInput::CreateDelegate(this);
        GetWindow()->AddKeyboardInputFilter(m_pkeyboardDelegate);
        if (m_playout->HasSector())
            s_loadoutWithSector = this;
    }

    ~NewLoadoutScreen()
    {
        *m_alive = false;
        if (s_loadoutWithSector == this)
            s_loadoutWithSector = nullptr;
        if (m_playout)
            m_playout->SetSector(NULL, "");
        if (m_pkeyboardDelegate)
            GetWindow()->RemoveKeyboardInputFilter(m_pkeyboardDelegate);
        DeleteCopy();
    }

    bool IsLoaded() const { return m_playout != nullptr && m_pship != nullptr; }

    bool CanLaunch() const override
    {
        return m_pship && GetStation() && m_pending.empty() && m_info.bCanLaunch && !trekClient.IsLockedDown()
            && GetWindow()->GetPopupContainer()->IsEmpty()
            && (!m_bEdited || IsOwned() || GetShortfall(m_pship->GetValue()) == 0);
    }

    void QueueLaunch() override
    {
        m_pending.push_back([this]() { Launch(); });
    }

    bool HasOpenList() override { return m_info.list != LoadoutList::None; }

    bool OnEscape() override
    {
        if (!HasOpenList())
            return false;
        m_pending.push_back([this]() { CloseList(); });
        return true;
    }

    Image* GetImage() override
    {
        return m_playout->GetImage();
    }

    void OnFrame() override
    {
        TRef<Screen> pthis = this; // an action can let go of this screen

        std::vector<std::function<void()>> pending;
        pending.swap(m_pending);
        for (const auto& fnAction : pending) {
            if (m_close && (trekClient.IsLockedDown() || !GetWindow()->GetPopupContainer()->IsEmpty()))
                break;
            fnAction();
            if (m_bClosing) {
                m_close();
                return;
            }
        }

        ReadGame();
        if (m_close && !m_pship) {
            m_close();
            return;
        }
        m_playout->SetInfo(m_info);
        if (m_canLaunch)
            m_canLaunch(m_info.bCanLaunch);
        else
            UpdateSector();
    }

    // The same keys as in the old loadout: a number loads, and Ctrl and a number saves
    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk >= '0' && ks.vk <= '9') {
            ConsoleImage* console = GetWindow()->GetConsoleImage();
            if (!console || console->GetConsoleData()->IsTakingKeystrokes())
                return false;
            if (m_close && (!GetWindow()->GetPopupContainer()->IsEmpty() || console->IsComposing()
                || !GetWindow()->IsShowingLiveBase() || trekClient.IsLockedDown() || Training::IsTraining()))
                return false;
            const int iSaved = ks.vk - '0';
            if (ks.bControl)
                m_pending.push_back([this, iSaved]() { DoSaved(iSaved, true); });
            else if (!ks.bShift && !ks.bAlt)
                m_pending.push_back([this, iSaved]() { DoSaved(iSaved, false); });
            if (m_close && (ks.bControl || (!ks.bShift && !ks.bAlt)))
                return true;
        }
        return false;
    }

    void OnPurchaseCompleted(bool bAllPartsBought) override
    {
        if (!bAllPartsBought) {
            TRef<IMessageBox> pmsgBox = CreateMessageBox("Some of the parts you requested are no longer available");
            GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
        }
        // from here on it shows the real ship again
        m_bEdited = false;
        m_bChanged = true;
    }

    void OnTechTreeChanged(SideID sid) override
    {
        if (sid == trekClient.GetSideID()) {
            m_costs.clear();
            m_bNewOffers = true;
            m_bChanged = true;
        }
    }
};

TRef<ShipEditor> CreateShipEditor(UiEngine& uiEngine, int pointed,
    const std::function<void()>& close, const std::function<void(bool)>& canLaunch)
{
    TRef<NewLoadoutScreen> screen = new NewLoadoutScreen(uiEngine, pointed, close, canLaunch);
    if (!screen->IsLoaded())
        return nullptr;
    return (ShipEditor*)screen;
}

TRef<Screen> CreateNewLoadoutScreen(UiEngine& uiEngine)
{
    TRef<NewLoadoutScreen> pscreen = new NewLoadoutScreen(uiEngine);
    if (!pscreen->IsLoaded())
        return nullptr;
    return (Screen*)pscreen;
}
