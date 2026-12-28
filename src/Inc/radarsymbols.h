#ifndef _RADARSYMBOLS_H_
#define _RADARSYMBOLS_H_

#include "lineart.h"
#include "droneicons.h"
#include "heavyicons.h"
#include "lighticons.h"
#include "ordericons.h"
#include "porticons.h"
#include "staricons.h"
#include "strikeicons.h"
#include "thingicons.h"
#include "towericons.h"
#include "variantsicons.h"
#include "workicons.h"

#include <cctype>
#include <string>

// The symbols for ships, bases and other things in the Modern style, as triangles, instead of the old pictures of 16 by 16 pixels. They say the same: what
// it is, how far it is upgraded, and for a base also whether it is the advanced one. src/WinTrek/radarimage.cpp draws them.
// The shapes are those of the icons in the mockups of release-10-command, or close to them. They need only the standard library, so tests
// can call them.

enum class RadarSymbol
{
    None,           // there is no symbol for it, so the old picture stays
    Scout, Fighter, Interceptor, Stealth, Bomber, Gunship, Transport, Miner, Constructor, Capital, Carrier, Pod, Rescue, Derelict,
    Garrison, Outpost, Refinery, Teleport, Supremacy, Tactical, Expansion, Shipyard, Special, Base,
    Rock, Helium, SpecialRock, Aleph, Probe, Mine, Missile, Crate, Cash, Flag, Point,
    OrderAttack, OrderCapture, OrderDefend, OrderPickup, OrderGoto, OrderRepair, OrderJoin, OrderMine, OrderBuild,  // beside a name: what was ordered there
    Eye,            // beside a name: the enemy sees it
    Count
};

struct RadarSymbolInfo
{
    RadarSymbol symbol;
    int         level;      // 0, or 1 for enhanced and 2 for advanced and heavy ships; for a base 1 is the advanced one
    bool        bSmall;     // the small constructors
    ThingIcon   thing = ThingIcon::None;
    int         fleet = 0;
};

inline bool operator<(const RadarSymbolInfo& a, const RadarSymbolInfo& b)
{
    if (a.symbol != b.symbol)
        return a.symbol < b.symbol;
    if (a.level != b.level)
        return a.level < b.level;
    if (a.bSmall != b.bSmall)
        return a.bSmall < b.bSmall;
    if (a.thing != b.thing)
        return a.thing < b.thing;
    return a.fleet < b.fleet;
}

// What an old picture of a ship or a base stands for. The names come from the game's data (iconName in a hull type or a station type), and other
// versions of the data use more of them, so the start of a name decides. The first line that fits counts.
inline RadarSymbolInfo GetRadarSymbol(const std::string& strIcon)
{
    struct Line { const char* szStart; RadarSymbolInfo info; };
    static const Line lines[] = {
        { "dn_hisctadv",    { RadarSymbol::Scout, 1 } },
        { "dn_hiscthvy",    { RadarSymbol::Scout, 2 } },
        { "dn_hisct",       { RadarSymbol::Scout } },
        { "dn_hifigenh",    { RadarSymbol::Fighter, 1 } },
        { "dn_hifigenn",    { RadarSymbol::Fighter, 1 } },
        { "dn_hifigad",     { RadarSymbol::Fighter, 2 } },
        { "dn_hifig",       { RadarSymbol::Fighter } },
        { "dn_hipat",       { RadarSymbol::Fighter } },
        { "dn_hiintlt",     { RadarSymbol::Interceptor } },
        { "dn_hiinthv",     { RadarSymbol::Interceptor, 2 } },
        { "dn_hiint",       { RadarSymbol::Interceptor, 1 } },
        { "dn_histladv",    { RadarSymbol::Stealth, 2 } },
        { "dn_histllt",     { RadarSymbol::Stealth } },
        { "dn_histl",       { RadarSymbol::Stealth, 1 } },
        { "dn_hibmbhvy",    { RadarSymbol::Bomber, 2 } },
        { "dn_hibmbst",     { RadarSymbol::Bomber, 1 } },
        { "dn_hibmbfig",    { RadarSymbol::Bomber, 1 } },
        { "dn_hibmb",       { RadarSymbol::Bomber } },
        { "dn_higns",       { RadarSymbol::Gunship } },
        { "dn_hitrnhv",     { RadarSymbol::Transport, 2 } },
        { "dn_hitrn",       { RadarSymbol::Transport } },
        { "dn_hifrt",       { RadarSymbol::Transport } },
        { "dn_himnrenh",    { RadarSymbol::Miner, 1 } },
        { "dn_himnradv",    { RadarSymbol::Miner, 2 } },
        { "dn_himnr",       { RadarSymbol::Miner } },
        { "dn_hiconenh",    { RadarSymbol::Constructor, 1 } },
        { "dn_hiconadv",    { RadarSymbol::Constructor, 2 } },
        { "dn_hicon",       { RadarSymbol::Constructor } },
        { "dn_hicsmenh",    { RadarSymbol::Constructor, 1, true } },
        { "dn_hicsmadv",    { RadarSymbol::Constructor, 2, true } },
        { "dn_hicsm",       { RadarSymbol::Constructor, 0, true } },
        { "dn_hicar",       { RadarSymbol::Carrier } },
        { "dn_hiass",       { RadarSymbol::Carrier } },
        { "dn_hicrv",       { RadarSymbol::Capital } },
        { "dn_hifrg",       { RadarSymbol::Capital } },
        { "dn_hides",       { RadarSymbol::Capital, 1 } },
        { "dn_hidev",       { RadarSymbol::Capital, 1 } },
        { "dn_hicrs",       { RadarSymbol::Capital, 2 } },
        { "dn_hibt",        { RadarSymbol::Capital, 2 } },
        { "ejectpod",       { RadarSymbol::Pod } },
        { "irpdrone",       { RadarSymbol::Rescue } },
        { "dericon",        { RadarSymbol::Derelict } },
        // the ships of older data
        { "scout",          { RadarSymbol::Scout } },
        { "fighter",        { RadarSymbol::Fighter } },
        { "interceptor",    { RadarSymbol::Interceptor } },
        { "stealthftr",     { RadarSymbol::Stealth } },
        { "bomber",         { RadarSymbol::Bomber } },
        { "gunship",        { RadarSymbol::Gunship } },
        { "transport",      { RadarSymbol::Transport } },
        { "miner",          { RadarSymbol::Miner } },
        { "utility",        { RadarSymbol::Constructor } },
        { "capitol",        { RadarSymbol::Capital } },
        // the bases
        { "dn_hsgaradv",    { RadarSymbol::Garrison, 1 } },
        { "dn_hsgar",       { RadarSymbol::Garrison } },
        { "dn_hsout",       { RadarSymbol::Outpost } },
        { "dn_hssupadv",    { RadarSymbol::Supremacy, 1 } },
        { "dn_hssup",       { RadarSymbol::Supremacy } },
        { "dn_hsexpadv",    { RadarSymbol::Expansion, 1 } },
        { "dn_hsexp",       { RadarSymbol::Expansion } },
        { "dn_hstacadv",    { RadarSymbol::Tactical, 1 } },
        { "dn_hstac",       { RadarSymbol::Tactical } },
        { "ripstation",     { RadarSymbol::Teleport } },
        { "cc_sitelref",    { RadarSymbol::Refinery, 1 } },
        { "refinery",       { RadarSymbol::Refinery } },
        { "iconspref",      { RadarSymbol::Special } },
        { "iconshipyd",     { RadarSymbol::Shipyard, 1 } },
        { "iconddk",        { RadarSymbol::Shipyard, 1 } },
        { "iconsy",         { RadarSymbol::Shipyard } },
        { "iconadvsup",     { RadarSymbol::Supremacy, 1 } },
        { "iconsup",        { RadarSymbol::Supremacy } },
        { "iconadvexp",     { RadarSymbol::Expansion, 1 } },
        { "iconexp",        { RadarSymbol::Expansion } },
        { "iconadvtac",     { RadarSymbol::Tactical, 1 } },
        { "icontac",        { RadarSymbol::Tactical } },
        { "iconstar",       { RadarSymbol::Garrison, 1 } },
        { "icongarr",       { RadarSymbol::Garrison } },
        { "station",        { RadarSymbol::Base } },
    };

    std::string strLower(strIcon);
    for (char& c : strLower)
        c = (char)std::tolower((unsigned char)c);
    for (const Line& line : lines)
    {
        if (strLower.compare(0, std::char_traits<char>::length(line.szStart), line.szStart) == 0)
            return line.info;
    }
    return { RadarSymbol::None };
}

inline RadarSymbolInfo GetFleetSymbol(const std::string& name)
{
    RadarSymbolInfo info = {};
    const int light = GetLightId(name);
    if (light) {
        info.fleet = light;
        info.symbol = light <= 3 ? RadarSymbol::Scout : light <= 6 ? RadarSymbol::Fighter :
                      light <= 9 ? RadarSymbol::Interceptor : RadarSymbol::Stealth;
        return info;
    }

    const int work = GetWorkId(name);
    if (work) {
        info.fleet = work;
        info.symbol = work >= 204 && work <= 211 ? RadarSymbol::Constructor : RadarSymbol::Miner;
        return info;
    }

    const int heavy = GetHeavyId(name);
    if (heavy) {
        info.fleet = heavy;
        info.symbol = heavy <= 305 ? RadarSymbol::Carrier : RadarSymbol::Capital;
        return info;
    }

    const int star = GetStarId(name);
    if (star) {
        static const RadarSymbol symbols[] = {
            RadarSymbol::Garrison, RadarSymbol::Garrison, RadarSymbol::Outpost,
            RadarSymbol::Supremacy, RadarSymbol::Supremacy, RadarSymbol::Expansion, RadarSymbol::Expansion,
            RadarSymbol::Tactical, RadarSymbol::Tactical, RadarSymbol::Base, RadarSymbol::Base, RadarSymbol::Base,
            RadarSymbol::Garrison, RadarSymbol::Supremacy, RadarSymbol::Expansion, RadarSymbol::Tactical
        };
        info.fleet = star;
        info.symbol = symbols[star - 401];
        return info;
    }

    const int port = GetPortId(name);
    if (port) {
        static const RadarSymbol symbols[] = {
            RadarSymbol::Teleport, RadarSymbol::Refinery, RadarSymbol::Refinery, RadarSymbol::Special,
            RadarSymbol::Shipyard, RadarSymbol::Shipyard, RadarSymbol::Shipyard,
            RadarSymbol::Base, RadarSymbol::Base, RadarSymbol::Base, RadarSymbol::Outpost,
            RadarSymbol::Garrison, RadarSymbol::Garrison, RadarSymbol::Supremacy, RadarSymbol::Supremacy,
            RadarSymbol::Expansion, RadarSymbol::Expansion, RadarSymbol::Tactical, RadarSymbol::Tactical
        };
        info.fleet = port;
        info.symbol = symbols[port - 501];
        return info;
    }

    const int tower = GetTowerId(name);
    if (tower) {
        info.fleet = tower;
        info.symbol = RadarSymbol::Probe;
        return info;
    }

    const int drone = GetDroneId(name);
    if (drone) {
        info.fleet = drone;
        info.symbol = drone == 701 ? RadarSymbol::Pod : drone == 702 ? RadarSymbol::Rescue :
                      drone == 708 ? RadarSymbol::Derelict : RadarSymbol::Probe;
        return info;
    }

    const int variant = GetVariantId(name);
    if (variant) {
        info.fleet = variant;
        info.symbol = variant <= 808 ? RadarSymbol::Fighter : variant <= 810 ? RadarSymbol::Interceptor : RadarSymbol::Stealth;
        return info;
    }

    const int id = GetStrikeId(name);
    if (!id)
        return { RadarSymbol::None };

    info.fleet = id;
    info.symbol = id <= 106 ? RadarSymbol::Bomber : id == 107 ? RadarSymbol::Gunship :
                  id == 111 ? RadarSymbol::Fighter : id <= 112 ? RadarSymbol::Transport : RadarSymbol::Scout;
    return info;
}

// The name of its picture in ../Artwork/flying/symbols, without ".png", for the panels that show it beside a text. An empty text for None.
// tools/symbol-pictures.py makes them from the shapes below.
inline std::string GetRadarSymbolFile(const RadarSymbolInfo& info)
{
    static const char* const names[] = {
        "",
        "scout", "fighter", "interceptor", "stealth", "bomber", "gunship", "transport", "miner", "constructor", "capital", "carrier", "pod", "rescue", "derelict",
        "garrison", "outpost", "refinery", "teleport", "supremacy", "tactical", "expansion", "shipyard", "special", "base",
        "rock", "helium", "specialrock", "aleph", "probe", "mine", "missile", "crate", "cash", "flag", "point",
        "", "", "", "", "", "", "", "", "", "",     // only the radar has these
    };
    static_assert(sizeof(names) / sizeof(names[0]) == (size_t)RadarSymbol::Count, "every symbol has a name");
    std::string strName = names[(size_t)info.symbol];
    if (!strName.empty() && info.level > 0)
        strName += "-" + std::to_string(info.level);
    if (!strName.empty() && info.bSmall)
        strName += "-small";
    return strName;
}

// The mark beside a name, for the number of an order (CommandID), which starts at 0 with the order that has no name of its own
inline RadarSymbol GetOrderSymbol(int cid)
{
    static const RadarSymbol symbols[] = {
        RadarSymbol::OrderGoto, RadarSymbol::OrderAttack, RadarSymbol::OrderCapture, RadarSymbol::OrderDefend, RadarSymbol::OrderPickup, RadarSymbol::OrderGoto,
        RadarSymbol::OrderRepair, RadarSymbol::OrderJoin, RadarSymbol::OrderMine, RadarSymbol::OrderBuild
    };
    return cid >= 0 && cid < (int)(sizeof(symbols) / sizeof(symbols[0])) ? symbols[cid] : RadarSymbol::None;
}

// How wide a symbol is in a window of this scale (GetAimScale). The old pictures had 16 pixels in every window.
inline float GetRadarSymbolSize(float scale)
{
    return std::fmax(16.0f, 15.0f * scale);
}

class RadarSymbolShape : private LineArt
{
private:
    static LineArt GetArt(RadarSymbol symbol)
    {
        if (c_bSharpOrderIcons && symbol >= RadarSymbol::OrderAttack && symbol <= RadarSymbol::OrderBuild)
            return GetOrderArt(1 + int(symbol) - int(RadarSymbol::OrderAttack));

        const Points hexagon = { { 12, 2 }, { 21, 7 }, { 21, 17 }, { 12, 22 }, { 3, 17 }, { 3, 7 } };
        const Points rock = { { 7, 4 }, { 15, 3 }, { 21, 10 }, { 19, 18 }, { 11, 21 }, { 4, 16 }, { 5, 9 } };
        const Points diamond = { { 12, 2 }, { 22, 12 }, { 12, 22 }, { 2, 12 } };

        switch (symbol)
        {
            case RadarSymbol::Scout:
                return { { Solid({ { 12, 2 }, { 17, 15 }, { 12, 21 }, { 7, 15 } }), Line({ { 7, 14 }, { 2, 18 } }), Line({ { 17, 14 }, { 22, 18 } }) } };
            case RadarSymbol::Fighter:
                return { { Solid({ { 12, 1 }, { 15, 11 }, { 22, 17 }, { 22, 19 }, { 15, 17 }, { 12, 21 }, { 9, 17 }, { 2, 19 }, { 2, 17 }, { 9, 11 } }) } };
            case RadarSymbol::Interceptor:
                return { { Solid({ { 12, 1 }, { 14.5f, 12 }, { 21, 7 }, { 18, 20 }, { 12, 17 }, { 6, 20 }, { 3, 7 }, { 9.5f, 12 } }) } };
            case RadarSymbol::Stealth:
                return { { Solid({ { 12, 4 }, { 22, 18 }, { 16, 17 }, { 12, 21 }, { 8, 17 }, { 2, 18 } }) } };
            case RadarSymbol::Bomber:
                return { { Solid({ { 12, 2 }, { 15, 8 }, { 22, 10 }, { 22, 15 }, { 15, 16 }, { 12, 22 }, { 9, 16 }, { 2, 15 }, { 2, 10 }, { 9, 8 } }), Line({ { 12, 8 }, { 12, 16 } }) } };
            case RadarSymbol::Gunship:
                return { { Solid({ { 12, 2 }, { 16, 8 }, { 16, 20 }, { 8, 20 }, { 8, 8 } }), Line({ { 3, 5 }, { 3, 15 }, { 8, 15 } }), Line({ { 21, 5 }, { 21, 15 }, { 16, 15 } }) } };
            case RadarSymbol::Transport:
                return { { Solid({ { 12, 2 }, { 16, 7 }, { 16, 19 }, { 12, 22 }, { 8, 19 }, { 8, 7 } }), Line({ { 2, 9 }, { 8, 9 } }), Line({ { 2, 13.5f }, { 8, 13.5f } }),
                           Line({ { 2, 18 }, { 8, 18 } }), Line({ { 16, 9 }, { 22, 9 } }), Line({ { 16, 13.5f }, { 22, 13.5f } }), Line({ { 16, 18 }, { 22, 18 } }) } };
            case RadarSymbol::Miner:
                return { { Solid({ { 6, 9 }, { 18, 9 }, { 22, 14 }, { 18, 20 }, { 6, 20 }, { 2, 14 } }), Line({ { 7.5f, 9 }, { 12, 3 }, { 16.5f, 9 } }), Line({ { 8, 14.5f }, { 16, 14.5f } }) } };
            case RadarSymbol::Constructor:
                return { { Solid({ { 3, 10 }, { 21, 10 }, { 21, 20 }, { 3, 20 } }), Line({ { 8, 10 }, { 8, 4 }, { 16, 4 }, { 16, 10 } }), Line({ { 12, 12.5f }, { 12, 17.5f } }),
                           Line({ { 9.5f, 15 }, { 14.5f, 15 } }) } };
            case RadarSymbol::Capital:
                return { { Solid({ { 12, 1 }, { 15, 7 }, { 15, 16 }, { 19, 21 }, { 5, 21 }, { 9, 16 }, { 9, 7 } }), Line({ { 9, 11 }, { 4, 11 }, { 4, 17 } }), Line({ { 15, 11 }, { 20, 11 }, { 20, 17 } }) } };
            case RadarSymbol::Carrier:
                return { { Solid({ { 4, 7 }, { 20, 7 }, { 23, 12 }, { 20, 17 }, { 4, 17 }, { 1, 12 } }), Line({ { 7, 12 }, { 17, 12 } }), Line({ { 13.5f, 9 }, { 17, 12 }, { 13.5f, 15 } }) } };
            case RadarSymbol::Pod:
                return { { Line({ { 9, 12 }, { 15, 12 } }) }, { Circle(12, 12, 6.5f) } };
            case RadarSymbol::Rescue:
                return { { Line({ { 12, 7.5f }, { 12, 16.5f } }), Line({ { 7.5f, 12 }, { 16.5f, 12 } }) }, { Circle(12, 12, 9) } };
            case RadarSymbol::Derelict:
                return { { Closed({ { 12, 6 }, { 18, 12 }, { 12, 18 }, { 6, 12 } }) } };

            case RadarSymbol::Garrison:
                return { { Solid(hexagon), Closed({ { 12, 7 }, { 17, 9.8f }, { 17, 14.2f }, { 12, 17 }, { 7, 14.2f }, { 7, 9.8f } }) } };
            case RadarSymbol::Outpost:
                return { { Solid(diamond), Line({ { 12, 8 }, { 12, 16 } }), Line({ { 8, 12 }, { 16, 12 } }) } };
            case RadarSymbol::Refinery:
                return { { Closed({ { 3, 21 }, { 3, 10 }, { 9, 14 }, { 9, 10 }, { 15, 14 }, { 15, 3 }, { 21, 3 }, { 21, 21 } }), Solid({ { 3, 15.5f }, { 21, 15.5f }, { 21, 21 }, { 3, 21 } }) } };
            case RadarSymbol::Teleport:
                return { {}, { Circle(12, 12, 10, true), Circle(12, 12, 4.5f) } };
            // the letters that these three have always had
            case RadarSymbol::Supremacy:
                return { { Solid(hexagon), Line({ { 15.2f, 8.6f }, { 13.8f, 7.2f }, { 10.2f, 7.2f }, { 8.8f, 8.6f }, { 8.8f, 10.6f }, { 15.2f, 13.4f }, { 15.2f, 15.4f }, { 13.8f, 16.8f },
                           { 10.2f, 16.8f }, { 8.8f, 15.4f } }) } };
            case RadarSymbol::Tactical:
                return { { Solid(hexagon), Line({ { 8, 7.4f }, { 16, 7.4f } }), Line({ { 12, 7.4f }, { 12, 17 } }) } };
            case RadarSymbol::Expansion:
                return { { Solid(hexagon), Line({ { 15.4f, 7.2f }, { 9, 7.2f }, { 9, 16.8f }, { 15.4f, 16.8f } }), Line({ { 9, 12 }, { 14.4f, 12 } }) } };
            case RadarSymbol::Shipyard:
                return { { Line({ { 2, 5 }, { 22, 5 } }), Line({ { 2, 19 }, { 22, 19 } }), Line({ { 5, 5 }, { 5, 19 } }), Line({ { 19, 5 }, { 19, 19 } }),
                           Solid({ { 12, 7.5f }, { 15, 16.5f }, { 9, 16.5f } }) } };
            case RadarSymbol::Special:
                return { { Solid(hexagon), Line({ { 8, 16 }, { 16, 8 } }), Line({ { 10.5f, 7 }, { 17, 7 }, { 17, 13.5f } }) } };
            case RadarSymbol::Base:
                return { { Solid(hexagon) }, { Circle(12, 12, 2.5f) } };

            case RadarSymbol::Rock:
                return { { Closed(rock) } };
            case RadarSymbol::Helium:
                return { { Closed(rock), Line({ { 9, 8 }, { 9, 16 } }), Line({ { 15, 8 }, { 15, 16 } }), Line({ { 9, 12 }, { 15, 12 } }) } };
            case RadarSymbol::SpecialRock:
                return { { Closed(rock), Solid({ { 12, 8 }, { 16, 12 }, { 12, 16 }, { 8, 12 } }) } };
            case RadarSymbol::Aleph:
                return { {}, { Circle(12, 12, 10), { 12, 12, 5.5f, 0, 110, false }, { 12, 12, 5.5f, 180, 110, false } } };
            case RadarSymbol::Probe:
                return { { Line({ { 12, 8 }, { 12, 1 } }), Line({ { 12, 16 }, { 12, 23 } }), Line({ { 8, 12 }, { 3, 12 } }), Line({ { 16, 12 }, { 21, 12 } }) }, { Circle(12, 12, 4) } };
            case RadarSymbol::Mine:
                return { { Line({ { 12, 7 }, { 12, 2 } }), Line({ { 12, 17 }, { 12, 22 } }), Line({ { 7, 12 }, { 2, 12 } }), Line({ { 17, 12 }, { 22, 12 } }), Line({ { 8.5f, 8.5f }, { 5, 5 } }),
                           Line({ { 15.5f, 8.5f }, { 19, 5 } }), Line({ { 8.5f, 15.5f }, { 5, 19 } }), Line({ { 15.5f, 15.5f }, { 19, 19 } }) }, { Circle(12, 12, 5, true) } };
            // lying on its side with its fins, like the old picture. Upright it looked like an obelisk
            case RadarSymbol::Missile:
                return { { Solid({ { 2, 9.5f }, { 15, 9.5f }, { 22, 12 }, { 15, 14.5f }, { 2, 14.5f } }), Line({ { 6, 9.5f }, { 3, 5.5f }, { 2, 5.5f }, { 2, 9.5f } }),
                           Line({ { 6, 14.5f }, { 3, 18.5f }, { 2, 18.5f }, { 2, 14.5f } }) } };
            case RadarSymbol::Crate:
                return { { Closed({ { 12, 3 }, { 20, 7.5f }, { 20, 16.5f }, { 12, 21 }, { 4, 16.5f }, { 4, 7.5f } }), Line({ { 4, 7.5f }, { 12, 12 }, { 20, 7.5f } }), Line({ { 12, 12 }, { 12, 21 } }) } };
            case RadarSymbol::Cash:
                return { { Solid(diamond), Line({ { 15, 9.2f }, { 9, 9.2f }, { 9, 12 }, { 15, 12 }, { 15, 14.8f }, { 9, 14.8f } }), Line({ { 12, 7 }, { 12, 17 } }) } };
            case RadarSymbol::Flag:
                return { { Line({ { 6, 22 }, { 6, 3 } }), Solid({ { 6, 3 }, { 20, 3 }, { 16, 8 }, { 20, 13 }, { 6, 13 } }) } };
            case RadarSymbol::Point:
                return { { Line({ { 12, 4 }, { 12, 20 } }), Line({ { 4, 12 }, { 20, 12 } }) } };

            case RadarSymbol::OrderAttack:
                return { { Line({ { 12, 1 }, { 12, 8 } }), Line({ { 12, 16 }, { 12, 23 } }), Line({ { 1, 12 }, { 8, 12 } }), Line({ { 16, 12 }, { 23, 12 } }) }, { Circle(12, 12, 7.5f) } };
            case RadarSymbol::OrderCapture:
                return { { Line({ { 5, 22 }, { 5, 3 }, { 18, 3 }, { 15, 8 }, { 18, 13 }, { 5, 13 } }), Line({ { 12, 16 }, { 15, 20 }, { 21, 14 } }) } };
            case RadarSymbol::OrderDefend:
                return { { Solid({ { 12, 2 }, { 20, 5 }, { 20, 12 }, { 17, 18 }, { 12, 22 }, { 7, 18 }, { 4, 12 }, { 4, 5 } }) } };
            case RadarSymbol::OrderPickup:
                return { { Line({ { 12, 2 }, { 12, 14 } }), Line({ { 7, 9 }, { 12, 14 }, { 17, 9 } }), Line({ { 3, 14 }, { 3, 21 }, { 21, 21 }, { 21, 14 } }) } };
            case RadarSymbol::OrderGoto:
                return { { Line({ { 3, 12 }, { 20, 12 } }), Line({ { 13, 5 }, { 20, 12 }, { 13, 19 } }) } };
            case RadarSymbol::OrderRepair:
                return { { Line({ { 4, 20 }, { 14, 10 } }), Line({ { 20.5f, 7 }, { 17, 10.5f }, { 13.5f, 7 }, { 17, 3.5f } }) } };
            case RadarSymbol::OrderJoin:
                return { { Line({ { 2, 20 }, { 3.5f, 15 }, { 8, 13 }, { 12.5f, 15 }, { 14, 20 } }), Line({ { 16, 13 }, { 20.5f, 15 }, { 22, 20 } }) }, { Circle(8, 7, 3.5f), Circle(16, 7, 3.5f) } };
            case RadarSymbol::OrderMine:
                return { { Line({ { 3, 9 }, { 7, 5.5f }, { 12, 4 }, { 17, 5.5f }, { 21, 9 } }), Line({ { 12, 4 }, { 12, 22 } }) } };
            case RadarSymbol::OrderBuild:
                return { { Solid({ { 5, 3 }, { 16, 3 }, { 20, 7 }, { 20, 10 }, { 5, 10 } }), Line({ { 11, 10 }, { 11, 22 } }) } };
            case RadarSymbol::Eye:
                return { { Closed({ { 2, 12 }, { 7, 7.5f }, { 12, 6 }, { 17, 7.5f }, { 22, 12 }, { 17, 16.5f }, { 12, 18 }, { 7, 16.5f } }) }, { Circle(12, 12, 2.8f, true) } };
            default:
                return {};
        }
    }

    static bool IsBase(RadarSymbol symbol)
    {
        return symbol >= RadarSymbol::Garrison && symbol <= RadarSymbol::Base;
    }

public:
    // size is how wide the square of the drawing is. A dark edge lies behind the lines, so that they can be read on a bright sky and on ships.
    static AimShape Make(const RadarSymbolInfo& info, float size, const ShapeColor& color, const ShapeColor& colorEdge)
    {
        AimShape shape;
        const float width = std::fmax(1.3f, size / 24.0f * 1.7f);
        const float edgeWidth = width + std::fmax(1.6f, width * 0.9f);
        const bool strike = c_bSharpStrikeIcons && info.fleet >= 101 && info.fleet <= 116;
        const bool work = c_bSharpWorkIcons && info.fleet >= 201 && info.fleet <= 217;
        const bool heavy = c_bSharpHeavyIcons && info.fleet >= 301 && info.fleet <= 319;
        const bool star = c_bSharpStarIcons && info.fleet >= 401 && info.fleet <= 416;
        const bool port = c_bSharpPortIcons && info.fleet >= 501 && info.fleet <= 519;
        const bool tower = c_bSharpTowerIcons && info.fleet >= 601 && info.fleet <= 610;
        const bool drone = c_bSharpDroneIcons && info.fleet >= 701 && info.fleet <= 707;
        const bool variant = c_bSharpVariantIcons && info.fleet >= 801 && info.fleet <= 814;
        if (variant || drone || tower || port || star || heavy || work || strike || (c_bSharpLightIcons && info.fleet >= 1 && info.fleet <= 12)) {
            const LineArt art = variant ? GetVariantArt(info.fleet) :
                                drone ? GetDroneArt(info.fleet) : tower ? GetTowerArt(info.fleet) :
                                port ? GetPortArt(info.fleet) : star ? GetStarArt(info.fleet) :
                                heavy ? GetHeavyArt(info.fleet) : work ? GetWorkArt(info.fleet) :
                                strike ? GetStrikeArt(info.fleet) : GetLightArt(info.fleet);
            const float unit = size / 24.0f;
            art.AddLines(shape, unit, edgeWidth, colorEdge);
            art.AddInsides(shape, unit, color);
            art.AddLines(shape, unit, width, color);
            return shape;
        }

        const float unit = size / 24.0f * (info.bSmall ? 0.8f : 1.0f);
        if (c_bSharpThingIcons && info.thing != ThingIcon::None) {
            DrawThingArt(shape, info.thing, unit, width, edgeWidth, GetThingColor(info.thing, color), colorEdge);
            return shape;
        }

        const LineArt art = GetArt(info.symbol);
        // the advanced base is a bright one, as the filled star was
        ShapeColor inside = color;
        inside.alpha *= IsBase(info.symbol) ? (info.level > 0 ? 0.55f : 0.12f) : 0.4f;

        const auto drawLines = [&](float widthLine, const ShapeColor& colorLine) {
            art.AddLines(shape, unit, widthLine, colorLine);
            // how far it is upgraded: a dot for each step, under the ship
            for (int i = 0; !IsBase(info.symbol) && i < info.level; ++i)
                shape.AddDot((widthLine + 0.6f * width) / 2.0f, colorLine, (i - (info.level - 1) / 2.0f) * 6.5f * unit, -13.5f * unit);
        };

        drawLines(edgeWidth, colorEdge);
        art.AddInsides(shape, unit, inside);
        drawLines(width, color);
        return shape;
    }
};

#endif
