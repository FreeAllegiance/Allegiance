// Parts of the screen that didn't change are drawn again from what they gave the last time (Image::RenderKept). Here made-up groups of
// images, whose numbers change now and then, are drawn for some frames in two ways: with new images each frame, which are never kept,
// and with the same ones. Both have to draw the same, and the listener of the context has to hear the same.
//
// What waits is not put together here: a drawing that is kept is in fewer and larger parts, so what comes after it can find another draw
// to join. That the pixels are the same then too is what "kept drawings look the same" in panelspeed_tests.cpp finds out, on a real card.
//
// The tests run in the order of the files' names, and this one has to come after those of the texture calls: see wholescreens_tests.cpp.
#include <BackendDX9.h>
#include <D3DDevice9.h>
#include <DrawBatch.h>
#include <VBIBManager.h>
#include <VRAMManager.h>
#include <VertexGenerator.h>
#include <base.h>
#include <context.h>
#include <enginep.h>
#include <font.h>
#include <image.h>
#include <surface.h>
#include "calllog.h"
#include "enginedevice.h"
#include "fakedevice9.h"
#include "madeupimages.h"
#include "surfaceengine.h"
#include "twoplaces.h"
#include "doctest/doctest.h"

#include <cstdarg>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {
    const int c_width = 1280, c_height = 720;

    std::string Text(const char* szFormat, ...)
    {
        char sz[400];
        va_list arguments;
        va_start(arguments, szFormat);
        _vsnprintf_s(sz, _TRUNCATE, szFormat, arguments);
        va_end(arguments);
        return sz;
    }

    class Listener : public IDrawListener {
        MemoryLog& m_log;
        static std::string Get(const Rect& rect) { return Text("%g %g %g %g", rect.XMin(), rect.YMin(), rect.XMax(), rect.YMax()); }
        static std::string Get(const Color& color) { return Text("%g %g %g %g", color.R(), color.G(), color.B(), color.A()); }
    public:
        Listener(MemoryLog& log) : m_log(log) {}
        void OnDrawString(const Rect& rect, const Rect& visible, const Color& color, const ZString& str) override
        {
            m_log.Write("heard text: " + Get(rect) + " | " + Get(visible) + " | " + Get(color) + " | " + (const char*)(PCC)str);
        }
        void OnDrawImage(const Rect& rect, const Rect& visible) override { m_log.Write("heard picture: " + Get(rect) + " | " + Get(visible)); }
        void OnFillRect(const Rect& rect, const Rect& visible, const Color& color) override
        {
            m_log.Write("heard area: " + Get(rect) + " | " + Get(visible) + " | " + Get(color));
        }
    };

    // With something to draw on
    class ScreenDevice : public FakeDevice9 {
    public:
        ScreenDevice()
        {
            m_ptarget = m_pbackBuffer = Keep(new FakeSurface9(m_calls, this, c_width, c_height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, nullptr));
            m_pdepth = Keep(new FakeSurface9(m_calls, this, c_width, c_height, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, nullptr));
        }
    };

    // The engine with a pretend device, and a log of the calls that reach it
    class Work {
    public:
        std::shared_ptr<MemoryLog>      poutput = std::make_shared<MemoryLog>();
        ScreenDevice                    fake;
        DeviceLog                       log;
        IDirect3DDevice9*               pdevice;
        TRef<SurfaceEngine>             pengine = new SurfaceEngine();
        TRef<Surface>                   pscreen;
        std::vector<TRef<Surface>>      pictures;
        std::vector<TRef<IEngineFont>>  fonts;

        Work() : log(poutput, 1)
        {
            D3DPRESENT_PARAMETERS params = FakeDevice9::GetParameters();
            params.BackBufferWidth = c_width;
            params.BackBufferHeight = c_height;
            pdevice = log.Wrap(&fake, params);
            UseEngineDevice(pdevice, true);
            StartEngineDrawing(false);
            CVBIBManager::Get()->Shutdown();        // whatever another test left
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
            CVertexGenerator::Get()->Initialise();
            pscreen = pengine->CreateDummySurface(WinPoint(c_width, c_height), nullptr);
            for (int i = 0; i < 3; ++i)
                pictures.push_back(pengine->CreateSurface(WinPoint(16 + 8 * i, 32), SurfaceType2D(), nullptr));
            // Not those by name: they are for the whole program
            for (int size : { 17, 12 })
                fonts.push_back(CreateEngineFont(CreateFontA(size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Verdana")));
        }
        ~Work()
        {
            fonts.clear();
            pictures.clear();
            pscreen = nullptr;
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Shutdown();
            UseEngineDevice(nullptr, false);
        }
    };

    // What is drawn: each drawing call, all that it is drawn with (the log writes that below the call: the settings, the pictures and the
    // corners) and what the listener hears, in their order. Not the settings by themselves: one that is set again before anything is
    // drawn with it makes no difference. And not what Direct3D doesn't look at.
    class Drawn {
        bool    m_bPlaced = false;      // the corners are places on the screen, so Direct3D doesn't move or light them

        static void Cut(std::string& str, const char* szFrom, const char* szTo)
        {
            const size_t start = str.find(szFrom), end = start == std::string::npos ? start : str.find(szTo, start + 1);
            if (end != std::string::npos)
                str.erase(start, end - start);
        }

    public:
        std::vector<std::string> Get(const std::vector<std::string>& lines)
        {
            std::vector<std::string> drawn;
            for (std::string strLine : lines) {
                if (strLine.find("SetFVF(") != std::string::npos)
                    m_bPlaced = (strtoul(strLine.c_str() + strLine.find('(') + 1, nullptr, 16) & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW;
                if (strLine.find(".Set") != std::string::npos || strLine.find(".Get") != std::string::npos
                        || strLine.find(".Lock(") != std::string::npos || strLine.find(".Unlock(") != std::string::npos)
                    continue;
                if (strLine.find("with states=") != std::string::npos) {
                    if (m_bPlaced)
                        Cut(strLine, " world=", " stream0=");
                    Cut(strLine, " scissor=off(", " stage");
                    Cut(strLine, " scissor=off(", " stream0=");
                }
                drawn.push_back(strLine);
            }
            return drawn;
        }
    };

    // What Direct3D and the listener got in each frame
    std::vector<std::vector<std::string>> DrawFrames(uint32_t seed, bool bKeep, uint32_t& cKept)
    {
        const int c_cFrames = 30;
        Work work;
        std::vector<float> values;
        {
            MadeUp::Maker maker(work.pictures, work.fonts, seed, [](int) { return new Number(0.0f); });
            maker.MakeAll();
            values.resize(maker.cNumbers);
        }
        MadeUp::Dice dice(seed + 1000);
        for (float& value : values)
            value = (float)dice.Below(100);

        std::vector<TRef<ModifiableNumber>> numbers;
        for (float value : values)
            numbers.push_back(new ModifiableNumber(value));
        TRef<Image> pimage;
        if (bKeep)
            pimage = MadeUp::Maker(work.pictures, work.fonts, seed, [&](int i) { return (TRef<Number>)(Number*)numbers[i]; }).MakeAll();

        // A new surface sends its view before it is set, with whatever is in it. So this is not in the lists
        CD3DDevice9::Get()->BeginScene();
        TRef<Context> pcontextFirst = work.pscreen->GetContext();
        pcontextFirst->FillRect(Rect(0, 0, 10, 10), Color::White());
        work.pscreen->ReleaseContext(pcontextFirst);
        CD3DDevice9::Get()->EndScene();

        const uint32_t cBefore = DrawBatch::Get().GetKeptCount();
        Listener listener(*work.poutput);
        std::vector<std::vector<std::string>> frames;
        Drawn drawn;
        drawn.Get(work.poutput->lines);
        for (int frame = 0; frame < c_cFrames; ++frame) {
            // Nothing, one number, or a few. Sometimes to what it was already
            for (int i = dice.Is(60) ? 0 : 1 + dice.Below(3); i > 0; --i) {
                const int which = dice.Below((int)values.size());
                values[which] = dice.Is(20) ? values[which] : (float)dice.Below(100);
                numbers[which]->SetValue(values[which]);
            }
            const bool bListens = dice.Is(50), bMoved = dice.Is(10), bUpside = dice.Is(5);

            if (!bKeep)
                pimage = MadeUp::Maker(work.pictures, work.fonts, seed, [&](int i) { return new Number(values[i]); }).MakeAll();
            pimage->Update();
            work.poutput->lines.clear();
            CD3DDevice9::Get()->BeginScene();
            TRef<Context> pcontext = work.pscreen->GetContext();
            pcontext->Clip(Rect(0, 0, (float)c_width, (float)c_height));
            pcontext->SetBlendMode(BlendModeSourceAlpha);
            if (bMoved)
                pcontext->Translate(Point(7, 0));
            if (bUpside)
                pcontext->SetYAxisInversion(false);
            if (bListens)
                pcontext->SetDrawListener(&listener);
            pimage->Render(pcontext);
            if (bListens)
                pcontext->SetDrawListener(nullptr);
            if (bUpside)
                pcontext->SetYAxisInversion(true);
            work.pscreen->ReleaseContext(pcontext);
            CD3DDevice9::Get()->EndScene();
            frames.push_back(drawn.Get(work.poutput->lines));
        }
        cKept += DrawBatch::Get().GetKeptCount() - cBefore;
        return frames;
    }
}

TEST_CASE("kept drawings: Direct3D and the listener get what they get without")
{
    struct OneByOne {
        OneByOne() { DrawBatch::SetLookBack(0); }
        ~OneByOne() { DrawBatch::SetLookBack(DrawBatch::c_cLookBack); }
    } oneByOne;
    uint32_t cKept = 0, cOthers = 0;
    size_t cLines = 0;
    for (uint32_t seed = 1; seed <= 15; ++seed) {
        CAPTURE(seed);
        const auto without = DrawFrames(seed, false, cOthers);
        const auto with = DrawFrames(seed, true, cKept);
        REQUIRE(with.size() == without.size());
        for (size_t frame = 0; frame < with.size(); ++frame) {
            CAPTURE(frame);
            cLines += with[frame].size();
            size_t i = 0;
            while (i < with[frame].size() && i < without[frame].size() && with[frame][i] == without[frame][i])
                ++i;
            CAPTURE(i);
            std::string strNear;
            const bool bDiffer = i < with[frame].size() || i < without[frame].size();
            for (size_t j = i > 12 ? i - 12 : 0; bDiffer && j < i + 12; ++j)
                strNear += "\n  " + (j < with[frame].size() ? with[frame][j] : std::string()) + "\n      without: " + (j < without[frame].size() ? without[frame][j] : std::string());
            CAPTURE(strNear);
            const std::string strWith = i < with[frame].size() ? with[frame][i] : "(the end)";
            const std::string strWithout = i < without[frame].size() ? without[frame][i] : "(the end)";
            REQUIRE(strWith == strWithout);
        }
    }
    CHECK(cOthers == 0);                // new images are never kept
    CHECK(cKept > 300);                 // or nothing is tested here
    CHECK(cLines > 10000);
}

TEST_CASE("an image with two places is drawn in one of them, also when both were kept")
{
    Work work;
    Listener listener(*work.poutput);
    TRef<ModifiableNumber> pwidth = new ModifiableNumber(50.0f);
    TRef<Image> polder = new MadeUp::AreaImage(new Number(50.0f), new Number(10.0f), true);
    TRef<Image> pmoved = new MadeUp::AreaImage(pwidth, new Number(90.0f), true);
    TRef<ModifiableBoolean> pover = new ModifiableBoolean(false);
    // as ConsoleImage has them: in a group, the one that was added first lies over the others
    TRef<GroupImage> pgroup = new GroupImage(polder, new OneOfTwoPlaces(pmoved, pover, false));
    pgroup->AddImageToTop(new OneOfTwoPlaces(pmoved, pover, true));

    // The colors in the order in which they are drawn, so the last one is on top
    const auto draw = [&]() {
        work.poutput->lines.clear();
        pgroup->Update();
        CD3DDevice9::Get()->BeginScene();
        TRef<Context> pcontext = work.pscreen->GetContext();
        pcontext->SetDrawListener(&listener);
        pgroup->Render(pcontext);
        pcontext->SetDrawListener(nullptr);
        work.pscreen->ReleaseContext(pcontext);
        CD3DDevice9::Get()->EndScene();
        std::string order;
        for (const std::string& line : work.poutput->lines) {
            if (line.find("heard area") != std::string::npos)
                order += line.find(" 0.1 0.5") != std::string::npos ? "older " : line.find(" 0.9 0.5") != std::string::npos ? "moved " : "? ";
        }
        return order;
    };
    for (int round = 0; round < 3; ++round) {
        CAPTURE(round);
        for (bool bOver : { false, true }) {
            pover->SetValue(bOver);
            for (int frame = 0; frame < 5; ++frame) {
                CAPTURE(frame);
                if (frame == 3)
                    pwidth->SetValue(pwidth->GetValue() + 1.0f);
                CHECK(draw() == (bOver ? "older moved " : "moved older "));
            }
        }
    }
}
