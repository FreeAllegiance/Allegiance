#include "pch.h"
#include "symbolpictures.h"
#include "cargoicons.h"
#include "weaponicons.h"
#include "thingpictures.h"
#include "scriptvalue.h"

#include "drawshape.h"
#include <markernames.h>
#include <map>
#include <tuple>

namespace {
    // They live as long as the game, like the old pictures.
    std::map<Surface*, std::string>& GetIconNames()
    {
        static std::map<Surface*, std::string> names;
        return names;
    }

    // Asked for each ship in every frame, and the search goes through all the names.
    std::map<Surface*, RadarSymbolInfo>& GetIconSymbols()
    {
        static std::map<Surface*, RadarSymbolInfo> symbols;
        return symbols;
    }
}

void RememberIconName(Surface* psurfaceIcon, const std::string& strName)
{
    if (psurfaceIcon)
    {
        GetIconNames()[psurfaceIcon] = strName;
        GetIconSymbols()[psurfaceIcon] = GetFleetSymbol(strName);
    }
}

RadarSymbolInfo GetModelSymbol(ImodelIGC* pmodel)
{
    switch (pmodel->GetObjectType())
    {
        case OT_ship:
        {
            const IhullTypeIGC* phull = ((IshipIGC*)pmodel)->GetBaseHullType();
            return phull ? GetRadarSymbol(phull->GetIconName()) : RadarSymbolInfo{ RadarSymbol::None };
        }
        case OT_station:
        {
            const IstationTypeIGC* ptype = ((IstationIGC*)pmodel)->GetBaseStationType();
            return ptype ? GetRadarSymbol(ptype->GetIconName()) : RadarSymbolInfo{ RadarSymbol::None };
        }
        case OT_asteroid:
        {
            const AsteroidAbilityBitMask aabm = ((IasteroidIGC*)pmodel)->GetCapabilities();
            if (aabm & (c_aabmMineHe3 | c_aabmMineLotsHe3))
                return { RadarSymbol::Helium };
            return { (aabm & ~c_aabmBuildable) ? RadarSymbol::SpecialRock : RadarSymbol::Rock };
        }
        case OT_treasure:
            switch (((ItreasureIGC*)pmodel)->GetTreasureCode())
            {
                case c_tcCash:  return { RadarSymbol::Cash };
                case c_tcFlag:  return { RadarSymbol::Flag };
                default:        return { RadarSymbol::Crate };
            }
        case OT_warp:       return { RadarSymbol::Aleph };
        case OT_probe:      return { RadarSymbol::Probe };
        case OT_mine:       return { RadarSymbol::Mine };
        case OT_missile:    return { RadarSymbol::Missile };
        case OT_buoy:       return { RadarSymbol::Point };
        default:            return { RadarSymbol::None };
    }
}

float DrawRadarSymbol(Context* pcontext, const RadarSymbolInfo& symbol, const Color& color, float size, const Point& point)
{
    struct Symbol { ReadyShape shape; float half; };
    static std::map<std::tuple<RadarSymbolInfo, COLORREF, float>, Symbol> symbols;
    const COLORREF rgb = RGB((int)(color.R() * 255.0f), (int)(color.G() * 255.0f), (int)(color.B() * 255.0f));

    // There can be hundreds of them, so their triangles are kept. A few colors and two sizes are in use at a time.
    if (symbols.size() > 400)
        symbols.clear();
    const auto key = std::make_tuple(symbol, rgb, size);
    auto found = symbols.find(key);
    if (found == symbols.end())
    {
        const ShapeColor edge = { 0.0f, 0.0f, 0.0f, 0.6f };
        ReadyShape shape = MakeReadyShape(
            RadarSymbolShape::Make(symbol, size, MakeShapeColor(Color(color.R(), color.G(), color.B(), 1.0f)), edge));
        float half = size / 2;
        for (const ShapeCorner& corner : shape)
            half = std::max(half, std::max(fabsf(corner.x), fabsf(corner.y)));
        found = symbols.emplace(key, Symbol{ std::move(shape), half }).first;
    }
    DrawShape(pcontext, found->second.shape, point);
    return found->second.half;
}

// edge is how wide the dark edge is.
void DrawNameText(Context* pcontext, IEngineFont* pfont, const Color& color, const Point& point, const ZString& str, float edge)
{
    const Color colorEdge(0.0f, 0.0f, 0.0f, c_nameEdgeAlpha * color.A());
    pcontext->DrawString(pfont, colorEdge, point + Point(-edge, -edge), str);
    pcontext->DrawString(pfont, colorEdge, point + Point( edge, -edge), str);
    pcontext->DrawString(pfont, colorEdge, point + Point(-edge,  edge), str);
    pcontext->DrawString(pfont, colorEdge, point + Point( edge,  edge), str);
    pcontext->DrawString(pfont, color, point, str);
}

RadarSymbolInfo GetFleetSymbolFor(Surface* icon)
{
    const auto found = GetIconSymbols().find(icon);
    if (found != GetIconSymbols().end())
        return found->second;
    return { RadarSymbol::None };
}

RadarSymbolInfo GetThingSymbol(Surface* icon, RadarSymbolInfo current, bool modern)
{
    const RadarSymbolInfo info = GetFleetSymbolFor(icon);
    if (info.fleet)
        return info;

    const bool inGroup = current.symbol >= RadarSymbol::Rock && current.symbol <= RadarSymbol::Point;
    ThingIcon thing = ThingIcon::None;
    if (c_bSharpThingIcons && inGroup) {
        const auto found = GetIconNames().find(icon);
        if (found != GetIconNames().end())
            thing = GetThingIcon(found->second);
    }
    const ThingSource source = GetThingSource(modern, inGroup, thing);
    if (source == ThingSource::Original)
        return { RadarSymbol::None };
    if (source == ThingSource::Drawing)
        current.thing = thing;
    return current;
}

static Surface* LoadSymbolPicture(const std::string& strFile)
{
    static std::map<std::string, TRef<Surface>> pictures;   // null for one that isn't there

    if (strFile.empty())
        return nullptr;
    auto found = pictures.find(strFile);
    if (found == pictures.end()) {
        TRef<Surface> psurface;
        const ZString strPicture = ZString("flying/symbols/") + strFile.c_str() + ".png";
        const DWORD attributes = GetFileAttributesA(GetModeler()->GetArtPath() + "/" + strPicture);
        if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            TRef<ZFile> pfile = GetModeler()->GetFile(strPicture, "", false);
            if (pfile) {
                WinPoint size(64, 64);  // of all of them
                psurface = GetModeler()->GetEngine()->CreateSurfaceFromFile(&size, pfile, false, Color(0, 0, 0), strPicture);
            }
        }
        found = pictures.emplace(strFile, psurface).first;
    }
    return found->second;
}

Surface* GetSymbolPicture(const std::string& strFile)
{
    const std::string strPicture = GetCargoFile(GetWeaponFile(strFile));
    if (strPicture != strFile) {
        if (Surface* psurface = LoadSymbolPicture(strPicture))
            return psurface;
    }
    return LoadSymbolPicture(strFile);
}

std::string GetFleetFile(const RadarSymbolInfo& symbol)
{
    if (c_bSharpLightIcons && symbol.fleet >= 1 && symbol.fleet <= 12)
        return GetLightFile(symbol.fleet);
    if (c_bSharpStrikeIcons && symbol.fleet >= 101 && symbol.fleet <= 116)
        return GetStrikeFile(symbol.fleet);
    if (c_bSharpWorkIcons && symbol.fleet >= 201 && symbol.fleet <= 217)
        return GetWorkFile(symbol.fleet);
    if (c_bSharpHeavyIcons && symbol.fleet >= 301 && symbol.fleet <= 319)
        return GetHeavyFile(symbol.fleet);
    if (c_bSharpStarIcons && symbol.fleet >= 401 && symbol.fleet <= 416)
        return GetStarFile(symbol.fleet);
    if (c_bSharpPortIcons && symbol.fleet >= 501 && symbol.fleet <= 519)
        return GetPortFile(symbol.fleet);
    if (c_bSharpTowerIcons && symbol.fleet >= 601 && symbol.fleet <= 610)
        return GetTowerFile(symbol.fleet);
    if (c_bSharpDroneIcons && symbol.fleet >= 701 && symbol.fleet <= 708)
        return GetDroneFile(symbol.fleet);
    if (c_bSharpVariantIcons && symbol.fleet >= 801 && symbol.fleet <= 814)
        return GetVariantFile(symbol.fleet);
    return std::string();
}

Surface* GetSymbolPicture(const RadarSymbolInfo& symbol)
{
    const std::string fleet = GetFleetFile(symbol);
    if (!fleet.empty())
        return GetSymbolPicture(fleet);

    // The sector row counts all probes together.
    if (c_bSharpThingPictures && c_bSharpThingIcons && symbol.symbol == RadarSymbol::Probe && symbol.thing == ThingIcon::None) {
        Surface* picture = GetSymbolPicture(GetThingFile(ThingIcon::Probe));
        if (IsForScript(picture))
            return picture;
    }
    return GetSymbolPicture(GetRadarSymbolFile(symbol));
}

static Surface* GetFleetPicture(Surface* icon)
{
    const RadarSymbolInfo info = GetFleetSymbolFor(icon);
    if (info.fleet) {
        Surface* picture = GetSymbolPicture(info);
        if (IsForScript(picture))
            return picture;
        if (IsForScript(icon))
            return icon;
    }
    return nullptr;
}

Surface* GetThingPicture(Surface* icon, const RadarSymbolInfo& current)
{
    if (Surface* fleet = GetFleetPicture(icon))
        return fleet;

    if (!c_bSharpThingPictures || !c_bSharpThingIcons || current.symbol < RadarSymbol::Rock || current.symbol > RadarSymbol::Point)
        return GetSymbolPicture(current);

    const std::string file = GetThingFile(GetThingSymbol(icon, current, true).thing);
    if (!file.empty()) {
        Surface* picture = GetSymbolPicture(file);
        if (IsForScript(picture))
            return picture;
    }

    // Keep the original variant before trying the picture for the whole group.
    if (IsForScript(icon))
        return icon;
    Surface* picture = GetSymbolPicture(current);
    return IsForScript(picture) ? picture : icon;
}

Surface* GetSymbolPictureFor(Surface* psurfaceIcon)
{
    if (Surface* fleet = GetFleetPicture(psurfaceIcon))
        return fleet;

    const auto found = GetIconNames().find(psurfaceIcon);
    if (found == GetIconNames().end())
        return psurfaceIcon;
    Surface* psurface = GetSymbolPicture(GetRadarSymbol(found->second));
    return psurface ? psurface : psurfaceIcon;
}
