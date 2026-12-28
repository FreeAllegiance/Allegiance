// A round gauge paints only the segments that fill or empty (GaugeNamespace::Arc::FindPart and DrawnImage::PaintPart). The picture that
// leaves has to be the one that painting all of it gives, in every pixel.
#include <ui.h>
#include <ns_gauge.hpp>
#include "doctest/doctest.h"

#include <cstring>
#include <map>
#include <vector>

namespace {
    struct Painting {
        int width, height;
        std::vector<DWORD> pixels;
        Painting(int widthArg, int heightArg) : width(widthArg), height(heightArg), pixels((size_t)widthArg * heightArg) {}

        // Paints a part of it
        void Paint(const GaugeNamespace::Arc& arc, const std::vector<float>& values, const Gdiplus::Rect& part)
        {
            bool bDone = false;
            DrawnImage::PaintPart([&](Gdiplus::Graphics& graphics, const std::vector<float>& each) { arc.Paint(graphics, each); }, values, part,
                [&](const Gdiplus::BitmapData& data) {
                    for (int y = 0; y < part.Height; ++y)
                        memcpy(&pixels[(size_t)(part.Y + y) * width + part.X], (const BYTE*)data.Scan0 + y * data.Stride, part.Width * 4);
                    bDone = true;
                });
            REQUIRE(bDone);
        }
    };

    // Hundreds of millions of pixels are compared, so the compiler makes it quick, unlike the rest of these tests
#pragma runtime_checks("", off)
#pragma optimize("gt", on)
    int CountDifferent(const DWORD* pone, const DWORD* pother, size_t cPixels)
    {
        int count = 0;
        for (size_t i = 0; i < cPixels; ++i)
            count += pone[i] != pother[i];
        return count;
    }
#pragma optimize("", on)
#pragma runtime_checks("", restore)
    int CountDifferent(const Painting& one, const Painting& other)
    {
        REQUIRE(one.pixels.size() == other.pixels.size());
        return CountDifferent(one.pixels.data(), other.pixels.data(), one.pixels.size());
    }
}

TEST_CASE("a gauge that paints only what is new looks like one that paints everything")
{
    static ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput input;
    REQUIRE(Gdiplus::GdiplusStartup(&token, &input, NULL) == Gdiplus::Ok);

    // As in flying/gauges.lua: outside, inside, and one the other way around
    const struct { float radius, thickness, start, sweep; int segments; bool bLeft, bTop; } gauges[] = {
        { 114, 3.6f, 188, 70, 9, true, true }, { 114, 3.6f, 172, -70, 9, true, false }, { 114, 3.6f, -8, -70, 9, false, true },
        { 64.5f, 4.8f, 126, 108, 7, true, false }, { 64.5f, 4.8f, 54, -108, 7, false, false }
    };
    int cParts = 0;
    // The size of the window, and how wide the bars are (GetBarWidth in arcgauge.h)
    const struct { float scale, width; } sizes[] = {
        { 0.82f, 1.0f }, { 1.0f, 1.0f }, { 1.35f, 1.0f }, { 2.0f, 1.0f }, { 2.8125f, 1.0f },
        { 0.82f, 0.35f }, { 1.35f, 0.55f }, { 2.8125f, 0.55f }, { 2.8125f, 0.35f }
    };
    for (const auto& size : sizes) {
        const float scale = size.scale;
        for (const auto& gauge : gauges) {
            GaugeNamespace::Arc arc;
            arc.start = gauge.start;
            arc.sweep = gauge.sweep;
            arc.gap = 1;
            arc.cSegments = gauge.segments;
            arc.colorFill = Gdiplus::Color(255, 90, 220, 230);
            arc.colorTrack = Gdiplus::Color(230, 13, 65, 71);
            const float radius = floorf(gauge.radius * scale + 0.5f);
            const bool bInner = gauge.segments == 7;
            const float height = bInner ? 2 * floorf(53 * scale + 0.5f) : radius;
            std::vector<float> values = { radius, height, gauge.bLeft ? radius : 0, bInner ? height / 2 : gauge.bTop ? radius : 0, radius,
                std::max(1.0f, floorf(gauge.thickness * size.width * scale + 0.5f)), 0 };
            const Gdiplus::Rect all(0, 0, (int)radius, (int)height);
            CAPTURE(scale);
            CAPTURE(size.width);
            CAPTURE(gauge.start);

            Painting kept(all.Width, all.Height);
            kept.Paint(arc, values, all);
            std::map<int, Painting> wholes;     // what painting all of it gives, by percent. Most of them come twice
            // Slowly up, slowly down, and in jumps
            std::vector<int> percents;
            for (int i = 1; i <= 100; i += 1) percents.push_back(i);
            for (int i = 98; i >= 0; i -= 3) percents.push_back(i);
            for (int i = 0; i < 25; ++i) percents.push_back(i * 37 % 101);
            for (const int percent : percents) {
                CAPTURE(percent);
                const std::vector<float> before = values;
                values.back() = percent / 100.0f;
                Gdiplus::Rect part;
                REQUIRE(arc.FindPart(before, values, part));
                if (part.Intersect(all)) {
                    kept.Paint(arc, values, part);
                    ++cParts;
                }
                auto found = wholes.find(percent);
                if (found == wholes.end()) {
                    found = wholes.emplace(percent, Painting(all.Width, all.Height)).first;
                    found->second.Paint(arc, values, all);
                }
                REQUIRE(CountDifferent(kept, found->second) == 0);
            }

            // Another size is painted whole
            std::vector<float> larger = values;
            larger[4] += 1;
            Gdiplus::Rect part;
            CHECK_FALSE(arc.FindPart(values, larger, part));
            CHECK_FALSE(arc.FindPart({}, values, part));
        }
    }
    CHECK(cParts > 1000);
    Gdiplus::GdiplusShutdown(token);
}

TEST_CASE("the track of a gauge fades by itself, and the bar stays")
{
    static ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput input;
    REQUIRE(Gdiplus::GdiplusStartup(&token, &input, NULL) == Gdiplus::Ok);
    GaugeNamespace::Arc arc;
    arc.start = 188;
    arc.sweep = 70;
    arc.gap = 1;
    arc.cSegments = 9;
    arc.colorFill = Gdiplus::Color(255, 90, 220, 230);
    arc.colorTrack = Gdiplus::Color(200, 13, 65, 71);
    const Gdiplus::Rect all(0, 0, 200, 200);
    // with the share of the track before the fraction, and without it
    const auto fnPaint = [&](float fraction, float share) {
        Painting painting(all.Width, all.Height);
        std::vector<float> values = { 200, 200, 200, 200, 200, 8 };
        if (share >= 0)
            values.push_back(share);
        values.push_back(fraction);
        painting.Paint(arc, values, all);
        return painting;
    };
    const auto fnMost = [](const Painting& painting) {
        int most = 0;
        for (const DWORD pixel : painting.pixels)
            most = std::max(most, (int)(pixel >> 24));
        return most;
    };
    CHECK(CountDifferent(fnPaint(0.4f, 1), fnPaint(0.4f, -1)) == 0);
    CHECK(fnMost(fnPaint(0, 1)) == 200);
    CHECK(fnMost(fnPaint(0, 0.5f)) == 100);
    CHECK(fnMost(fnPaint(0, 0)) == 0);
    CHECK(fnMost(fnPaint(1, 0)) == 255);
    CHECK(CountDifferent(fnPaint(1, 0.05f), fnPaint(1, 0.05f)) == 0);

    // A new fraction still paints only the segments that fill, and another share all of it
    const std::vector<float> before = { 200, 200, 200, 200, 200, 8, 0.5f, 0.2f };
    std::vector<float> after = before;
    after.back() = 0.6f;
    Gdiplus::Rect part;
    REQUIRE(arc.FindPart(before, after, part));
    Painting kept(all.Width, all.Height);
    kept.Paint(arc, before, all);
    if (part.Intersect(all))
        kept.Paint(arc, after, part);
    CHECK(CountDifferent(kept, fnPaint(0.6f, 0.5f)) == 0);
    std::vector<float> paler = before;
    paler[6] = 0.4f;
    CHECK_FALSE(arc.FindPart(before, paler, part));
    Gdiplus::GdiplusShutdown(token);
}
