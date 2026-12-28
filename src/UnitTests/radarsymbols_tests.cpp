// The symbols of the Modern style for ships, bases and other things: that every name in the game's data gets the right one, and that a symbol says as much
// as the old picture did. They are in src/Inc/radarsymbols.h, and the client draws them (src/WinTrek/radarimage.cpp).
#include "radarsymbols.h"
#include "doctest/doctest.h"

#include <cmath>
#include <string>

namespace {
    const ShapeColor c_white{ 1.0f, 1.0f, 1.0f, 1.0f };
    const ShapeColor c_dark{ 0.0f, 0.0f, 0.0f, 0.6f };

    bool Is(const char* szIcon, RadarSymbol symbol, int level = 0, bool bSmall = false)
    {
        const RadarSymbolInfo info = GetRadarSymbol(szIcon);
        return info.symbol == symbol && info.level == level && info.bSmall == bSmall;
    }
}

TEST_SUITE("Radar symbols")
{
    TEST_CASE("The mark of a missile lies on its side")
    {
        const RadarSymbolInfo info = { RadarSymbol::Missile };
        float width = 0.0f, height = 0.0f;
        const AimShape shape = RadarSymbolShape::Make(info, 24.0f, c_white, c_dark);
        for (const ShapePoint& point : shape.GetPoints()) {
            width = std::fmax(width, std::fabs(point.x));
            height = std::fmax(height, std::fabs(point.y));
        }
        CHECK(width > 1.3f * height);
    }

    TEST_CASE("Ships of the usual data")
    {
        CHECK(Is("dn_hisct", RadarSymbol::Scout));
        CHECK(Is("dn_hiscthvy", RadarSymbol::Scout, 2));
        CHECK(Is("dn_hifig", RadarSymbol::Fighter));
        CHECK(Is("dn_hifigenh", RadarSymbol::Fighter, 1));
        CHECK(Is("dn_hifigadv", RadarSymbol::Fighter, 2));
        CHECK(Is("dn_hiintlt", RadarSymbol::Interceptor));
        CHECK(Is("dn_hiint", RadarSymbol::Interceptor, 1));
        CHECK(Is("dn_hiinthvy", RadarSymbol::Interceptor, 2));
        CHECK(Is("dn_histl", RadarSymbol::Stealth, 1));
        CHECK(Is("dn_hibmbhvy", RadarSymbol::Bomber, 2));
        CHECK(Is("dn_higns", RadarSymbol::Gunship));
        CHECK(Is("dn_hitrnhvy", RadarSymbol::Transport, 2));
        CHECK(Is("dn_himnradv", RadarSymbol::Miner, 2));
        CHECK(Is("dn_hicaratk", RadarSymbol::Carrier));
        CHECK(Is("dn_hidev", RadarSymbol::Capital, 1));
        CHECK(Is("ejectpod", RadarSymbol::Pod));
    }

    TEST_CASE("Constructors aren't taken for each other")
    {
        CHECK(Is("dn_hicon", RadarSymbol::Constructor));
        CHECK(Is("dn_hiconadv", RadarSymbol::Constructor, 2));
        CHECK(Is("dn_hicsm", RadarSymbol::Constructor, 0, true));
        CHECK(Is("dn_hicsmenh", RadarSymbol::Constructor, 1, true));
    }

    TEST_CASE("Bases, and whether they are the advanced ones")
    {
        CHECK(Is("dn_hsgar", RadarSymbol::Garrison));
        CHECK(Is("dn_hsgaradv", RadarSymbol::Garrison, 1));
        CHECK(Is("dn_hsout", RadarSymbol::Outpost));
        CHECK(Is("dn_hssup", RadarSymbol::Supremacy));
        CHECK(Is("dn_hstacadv", RadarSymbol::Tactical, 1));
        CHECK(Is("dn_hsexp", RadarSymbol::Expansion));
        CHECK(Is("ripstation", RadarSymbol::Teleport));
        CHECK(Is("refinery", RadarSymbol::Refinery));
        CHECK(Is("iconsy", RadarSymbol::Shipyard));
        CHECK(Is("iconshipyd", RadarSymbol::Shipyard, 1));
        CHECK(Is("iconspref", RadarSymbol::Special));
    }

    TEST_CASE("Capitals don't matter, and what nobody knows keeps its picture")
    {
        CHECK(Is("DN_HIFIG", RadarSymbol::Fighter));
        CHECK(Is("Ripstation", RadarSymbol::Teleport));
        CHECK(Is("", RadarSymbol::None));
        CHECK(Is("rtoutp", RadarSymbol::None));
    }

    TEST_CASE("Every symbol has a shape around its middle, and no two are the same")
    {
        const float size = 28.0f;
        std::vector<std::vector<ShapePoint>> seen;
        for (int i = 1; i < (int)RadarSymbol::Count; ++i)
        {
            CAPTURE(i);
            const AimShape shape = RadarSymbolShape::Make({ (RadarSymbol)i }, size, c_white, c_dark);
            REQUIRE(!shape.GetPoints().empty());
            CHECK(shape.GetPoints().size() % 3 == 0);
            for (const ShapePoint& point : shape.GetPoints())
            {
                CHECK(std::fabs(point.x) <= size * 0.62f);
                CHECK(std::fabs(point.y) <= size * 0.62f);
            }
            for (const auto& other : seen)
            {
                bool bSame = other.size() == shape.GetPoints().size();
                for (size_t j = 0; bSame && j < other.size(); ++j)
                    bSame = other[j].x == shape.GetPoints()[j].x && other[j].y == shape.GetPoints()[j].y;
                CHECK(!bSame);
            }
            seen.push_back(shape.GetPoints());
        }
        CHECK(RadarSymbolShape::Make({ RadarSymbol::None }, size, c_white, c_dark).GetPoints().empty());
    }

    TEST_CASE("Each step of an upgrade shows on a ship, and an advanced base is brighter")
    {
        const auto count = [](RadarSymbolInfo info) { return RadarSymbolShape::Make(info, 28.0f, c_white, c_dark).GetPoints().size(); };
        CHECK(count({ RadarSymbol::Fighter, 1 }) > count({ RadarSymbol::Fighter }));
        CHECK(count({ RadarSymbol::Fighter, 2 }) > count({ RadarSymbol::Fighter, 1 }));

        const auto brightness = [](RadarSymbolInfo info) {
            float sum = 0.0f;
            const AimShape shape = RadarSymbolShape::Make(info, 28.0f, c_white, c_dark);
            for (const ShapePoint& point : shape.GetPoints())
                sum += point.color.red * point.color.alpha;
            return sum;
        };
        for (const RadarSymbol symbol : { RadarSymbol::Garrison, RadarSymbol::Refinery, RadarSymbol::Supremacy, RadarSymbol::Tactical, RadarSymbol::Expansion, RadarSymbol::Shipyard })
        {
            CAPTURE((int)symbol);
            CHECK(brightness({ symbol, 1 }) > brightness({ symbol }));
        }
    }

    TEST_CASE("Every symbol has a picture with its own name")
    {
        CHECK(GetRadarSymbolFile({ RadarSymbol::None }).empty());
        CHECK(GetRadarSymbolFile({ RadarSymbol::Scout }) == "scout");
        CHECK(GetRadarSymbolFile({ RadarSymbol::Point }) == "point");
        CHECK(GetRadarSymbolFile({ RadarSymbol::Garrison, 1 }) == "garrison-1");
        CHECK(GetRadarSymbolFile({ RadarSymbol::Constructor, 2, true }) == "constructor-2-small");
    }

    TEST_CASE("Every order has a mark")
    {
        CHECK(GetOrderSymbol(-1) == RadarSymbol::None);
        CHECK(GetOrderSymbol(10) == RadarSymbol::None);
        for (int cid = 0; cid < 10; ++cid)
        {
            CAPTURE(cid);
            CHECK(GetOrderSymbol(cid) >= RadarSymbol::OrderAttack);
            CHECK(GetOrderSymbol(cid) <= RadarSymbol::OrderBuild);
        }
        CHECK(GetOrderSymbol(1) == RadarSymbol::OrderAttack);
        CHECK(GetOrderSymbol(9) == RadarSymbol::OrderBuild);
    }

    TEST_CASE("They grow with the window and are never smaller than the old pictures")
    {
        CHECK(GetRadarSymbolSize(0.75f) == 16.0f);
        CHECK(GetRadarSymbolSize(1.0f) == 16.0f);
        CHECK(GetRadarSymbolSize(2.0f) == 30.0f);
    }
}
