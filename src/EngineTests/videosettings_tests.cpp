// What the game makes of a graphics card before anything is on the screen: PromptUserForVideoSettings (which asks nobody anything)
// lists what each card can do and picks from it. Made-up cards, against a log of what the code picked before it moved behind the
// doorway (logs/videosettings.txt, recorded at f96a0b20): every setting it leaves for the start, and the questions it asked the card.
// One line differs since: that code took the number of the card's sizes from the wrong list, so the second card has 3 now, not 2.
//
// The IDirect3D9 it asks may be made and released more or less often, and at other times, so those lines are left out. One that is
// never released fails.
//
// The settings also depend on this PC's screen, in two places:
// - Rates above the screen's own are passed over (GetMaxRate). The made-up rates are 1 to 3, which every screen reaches, and 100000,
//   which none does. Not tested: a rate just below or above that of the real screen.
// - Where the monitor is. The log leaves that out; it is compared with what Windows says of the monitor.
//
// Not tested, because today's code can't do it safely:
// - A first card without a usable mode: a message box opens. A second one without any: it reads past its lists.
// - More than 8x: GetModeParams would read past its list of names. The configuration can only ask for 2x.
// - RegisterSoftwareDevice, which is only called on a PC with rgb9rast.dll.
//
// If a change here is meant to change the choices: see meshcalls_tests.cpp.
#include <BackendDX9.h>
#include <D3DDevice9.h>
#include <EngineSettings.h>
#include <GameScreen.h>
#include <LogFile.h>
#include <VideoSettingsDX9.h>
#include "calllog.h"
#include "fakedirect3d9.h"
#include "doctest/doctest.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {
    const D3DFORMAT c_32 = D3DFMT_X8R8G8B8, c_16 = D3DFMT_R5G6B5;       // 22 and 23 in the log

    // A configuration that is on no disk and in no registry
    class MemoryStore : public IConfigurationStore {
    public:
        std::map<std::string, int> values;

        template<class T>
        T Read(const std::string& key, T valueDefault)
        {
            const auto it = values.find(key);
            return it == values.end() ? valueDefault : (T)it->second;
        }
        bool ReadBool(std::string key, bool valueDefault) override { return values.count(key) ? values[key] != 0 : valueDefault; }
        float ReadFloat(std::string key, float valueDefault) override { return Read(key, valueDefault); }
        int ReadInt(std::string key, int valueDefault) override { return Read(key, valueDefault); }
        std::string ReadString(std::string, std::string valueDefault) override { return valueDefault; }
        void SetBool(std::string, bool) override { FAIL("nothing is to be written"); }
        void SetFloat(std::string, float) override { FAIL("nothing is to be written"); }
        void SetInt(std::string, int) override { FAIL("nothing is to be written"); }
        void SetString(std::string, std::string) override { FAIL("nothing is to be written"); }
    };

    struct Choice {
        std::shared_ptr<MemoryLog>              poutput;
        FakeDevice9                             fake;       // only for what the cards can do
        FakeDirect3D9                           d3d;
        std::shared_ptr<MemoryStore>            pstore = std::make_shared<MemoryStore>();
        CD3DDevice9::SD3DDeviceSetupParams&     params;
        const CD3DDevice9::SD3DDeviceSetupParams paramsBefore;
        const CDX9EngineSettings                settingsBefore;
        int                                     adapter = 0;
        bool                                    bFullscreen = false;

        Choice(const std::shared_ptr<MemoryLog>& poutputArg) :
            poutput(poutputArg), d3d(poutput, fake), params(*CD3DDevice9::Get()->GetDeviceSetupParams()), paramsBefore(params), settingsBefore(g_DX9Settings)
        {
            memset(&params, 0, sizeof(params));
            g_DX9Settings = CDX9EngineSettings();
            fake.m_caps.TextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFPOINT |
                D3DPTFILTERCAPS_MAGFLINEAR | D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR;
            d3d.m_cards[0] = Card();
        }
        ~Choice()
        {
            delete[] params.pFullScreenResArray;
            params = paramsBefore;
            g_DX9Settings = settingsBefore;
        }

        static FakeCard Card()
        {
            FakeCard card;
            for (const D3DFORMAT format : { c_32, c_16 })
                card.modes[format] = { { 640, 480, 1, format }, { 800, 600, 1, format }, { 1024, 768, 1, format }, { 1920, 1080, 1, format } };
            return card;
        }
        FakeCard& First() { return d3d.m_cards[0]; }
        FakeCard& Second()
        {
            d3d.m_cards.resize(2, Card());
            adapter = 1;
            return d3d.m_cards[1];
        }
        void Size(int width, int height)
        {
            pstore->values["Graphics.ResolutionX"] = width;
            pstore->values["Graphics.ResolutionY"] = height;
        }

        void Say(const std::string& str) { poutput->Write("-- " + str); }
        void Say(const char* szWhat, const CD3DDevice9::SD3DDeviceMode& mode)
        {
            Say(std::string(szWhat) + ": " + std::to_string(mode.mode.Width) + "x" + std::to_string(mode.mode.Height) + " at " +
                std::to_string(mode.mode.RefreshRate) + ", format " + std::to_string(mode.mode.Format) + ", depth " +
                std::to_string(mode.fmtDepthStencil) + ", smoothing " + std::to_string(mode.d3dMultiSampleSetting));
        }

        void Pick()
        {
            PathString strArtPath("");
            REQUIRE(PromptUserForVideoSettings(bFullscreen, adapter, nullptr, strArtPath, new UpdatingConfiguration(pstore)));
            DeleteFileA((LogBesideProgram("").substr(0, LogBesideProgram("").size() - 5) + "VideoSettings.log").c_str());
            CHECK(d3d.m_refs == 0);

            const auto number = [](long long value) { return std::to_string(value); };
            Say("card " + number(params.iAdapterID) + ", windowed " + number(params.bRunWindowed) + ", window possible " +
                number(params.bWindowModeValid) + ", smoothed " + number(params.bAntiAliased) + " (" + params.szAAType + "), VSync " +
                number(params.bWaitForVSync) + ", device type \"" + params.szDevType + "\"");
            Say("window", params.sWindowedMode);
            Say("fullscreen", params.sFullScreenMode);
            Say("filters " + number(params.d3dMinFilter) + " " + number(params.d3dMagFilter) + " " + number(params.d3dMipFilter) +
                ", largest texture " + number(params.maxTextureSize) + "/" + number(params.dwMaxTextureSize) + ", small versions " +
                number(params.bAutoGenMipmap));
            std::string str = number(params.iNumRes) + " sizes, now " + number(params.iCurrentRes) + ":";
            for (int i = 0; i < params.iNumRes; ++i) {
                const CD3DDevice9::SD3DVideoResolution& size = params.pFullScreenResArray[i];
                str += " " + number(size.iWidth) + "x" + number(size.iHeight) + " at " + number(size.iFreq);
            }
            Say(str);
            Say("settings: rate " + number(g_DX9Settings.m_refreshrate) + ", largest texture " + number(g_DX9Settings.m_iMaxTextureSize) +
                ", small versions " + number(g_DX9Settings.m_bAutoGenMipmaps) + ", dither " + number(g_DX9Settings.m_bDither) + ", VSync " +
                number(g_DX9Settings.m_bVSync) + ", smoothing " + number(g_DX9Settings.m_dwAA) + "/" + number(g_DX9Settings.m_dwAAQual));

            MONITORINFOEX info;
            info.cbSize = sizeof(info);
            REQUIRE(GetMonitorInfo(params.hMonitor, &info));
            CHECK(params.iWindowOffsetX == info.rcMonitor.left);
            CHECK(params.iWindowOffsetY == info.rcMonitor.top);
            CHECK(params.monitorInfo.cbSize == sizeof(info));
            CHECK(memcmp(&params.monitorInfo.rcMonitor, &info.rcMonitor, sizeof(RECT)) == 0);
        }
    };

    bool IsSize(const D3DDISPLAYMODE& mode, UINT width, UINT height, D3DFORMAT format)
    {
        return mode.Width == width && mode.Height == height && mode.Format == format;
    }

    void PickWith(const std::shared_ptr<MemoryLog>& poutput, const char* szName, const std::function<void(Choice&)>& prepare,
        const std::function<void(const CD3DDevice9::SD3DDeviceSetupParams&)>& check)
    {
        CAPTURE(szName);
        Choice choice(poutput);
        choice.Say(std::string("---- ") + szName);
        prepare(choice);
        choice.Pick();
        check(choice.params);
    }
}

TEST_SUITE_BEGIN("Video settings");

TEST_CASE("video settings: made-up cards give the same choices, from the same questions, as before the move")
{
    typedef const CD3DDevice9::SD3DDeviceSetupParams& Params;
    const auto poutput = std::make_shared<MemoryLog>();

    PickWith(poutput, "32 and 16 bits, a size it has", [](Choice& c) { c.Size(1024, 768); }, [](Params p) {
        CHECK(IsSize(p.sWindowedMode.mode, 1024, 768, c_32));
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));
        CHECK(p.sFullScreenMode.fmtDepthStencil == D3DFMT_D24X8);
        CHECK(p.iNumRes == 3);                                      // 640x480 is left out
        CHECK(p.bRunWindowed);
        CHECK_FALSE(p.bAntiAliased);
    });
    PickWith(poutput, "the same, for fullscreen", [](Choice& c) { c.Size(1024, 768); c.bFullscreen = true; }, [](Params p) {
        CHECK_FALSE(p.bRunWindowed);
    });
    PickWith(poutput, "a size it doesn't have", [](Choice& c) { c.Size(1234, 567); }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 800, 600, c_32));      // the first
    });
    PickWith(poutput, "a size below 800x600", [](Choice& c) { c.Size(640, 480); }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 800, 600, c_32));
    });
    PickWith(poutput, "nothing in the configuration", [](Choice& c) {
        for (const D3DFORMAT format : { c_32, c_16 })
            c.First().modes[format].push_back({ 1366, 768, 1, format });
    }, [](Params p) { CHECK(IsSize(p.sFullScreenMode.mode, 1366, 768, c_32)); });
    PickWith(poutput, "sizes of 0 in the configuration", [](Choice& c) { c.Size(0, 0); }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 800, 600, c_32));
    });
    PickWith(poutput, "the older names in the configuration", [](Choice& c) {
        c.pstore->values = { { "CombatFullscreenXSize", 1920 }, { "CombatFullscreenYSize", 1080 }, { "UseAntialiasing", 1 }, { "UseVSync", 1 }, { "MaxTextureSize", 2 } };
    }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 1920, 1080, c_32));
        CHECK(p.bAntiAliased);
        CHECK(p.bWaitForVSync);
        CHECK(p.dwMaxTextureSize == 1024);
    });
    PickWith(poutput, "the newer names win", [](Choice& c) {
        c.pstore->values = { { "CombatFullscreenXSize", 1920 }, { "CombatFullscreenYSize", 1080 }, { "UseAntialiasing", 1 }, { "UseVSync", 1 }, { "MaxTextureSize", 2 },
            { "Graphics.UseAntialiasing", 0 }, { "Graphics.UseVSync", 0 }, { "Graphics.MaxTextureSizeLevel", 3 } };
        c.Size(1024, 768);
    }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));
        CHECK_FALSE(p.bAntiAliased);
        CHECK_FALSE(p.bWaitForVSync);
        CHECK(p.dwMaxTextureSize == 2048);
    });
    PickWith(poutput, "a desktop with 16 bits", [](Choice& c) { c.First().desktop.Format = c_16; c.Size(1024, 768); }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));     // the desktop's bits don't matter
    });
    PickWith(poutput, "a size that was picked before wins", [](Choice& c) {
        c.params.sFullScreenMode.mode = { 1920, 1080, 1, c_32 };
        c.Size(1024, 768);
    }, [](Params p) { CHECK(IsSize(p.sFullScreenMode.mode, 1920, 1080, c_32)); });

    const auto rates = [](Choice& c) {
        for (const D3DFORMAT format : { c_32, c_16 }) {
            c.First().modes[format] = { { 800, 600, 1, format }, { 1024, 768, 1, format }, { 1024, 768, 3, format }, { 1024, 768, 2, format },
                { 1024, 768, 100000, format }, { 1920, 1080, 2, format }, { 1920, 1080, 3, format }, { 1920, 1080, 100000, format } };
        }
    };
    PickWith(poutput, "several rates", [=](Choice& c) { rates(c); c.Size(1024, 768); }, [](Params p) {
        CHECK(p.sFullScreenMode.mode.RefreshRate == 2);             // the last one that fits, not the highest
    });
    PickWith(poutput, "several rates, another size", [=](Choice& c) { rates(c); c.Size(1920, 1080); }, [](Params p) {
        CHECK(p.sFullScreenMode.mode.RefreshRate == 3);
    });
    PickWith(poutput, "several rates, a size it doesn't have", [=](Choice& c) { rates(c); c.Size(1234, 567); }, [](Params p) {
        CHECK(p.sFullScreenMode.mode.RefreshRate == 1);
    });
    PickWith(poutput, "a size with only a rate that is too high", [](Choice& c) {
        c.First().modes[c_32].push_back({ 2560, 1440, 100000, c_32 });
        c.Size(2560, 1440);
    }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 800, 600, c_32));
        CHECK(p.sFullScreenMode.mode.RefreshRate == 100000);        // the rate is taken from the size all the same
    });
    PickWith(poutput, "sizes in no order", [](Choice& c) {
        c.First().modes[c_32] = { { 1920, 1200, 1, c_32 }, { 1280, 1024, 1, c_32 }, { 1920, 1080, 1, c_32 }, { 800, 600, 1, c_32 }, { 1280, 720, 1, c_32 } };
        c.Size(1280, 720);
    }, [](Params p) { CHECK(IsSize(p.sFullScreenMode.mode, 1280, 720, c_32)); });

    PickWith(poutput, "the second of two cards", [](Choice& c) {
        c.Second().modes[c_16].pop_back();
        c.Size(1920, 1080);
    }, [](Params p) {
        CHECK(p.iAdapterID == 1);
        CHECK(IsSize(p.sFullScreenMode.mode, 1920, 1080, c_32));
        CHECK(p.iNumRes == 3);                                      // however many it has with 16 bits
    });
    PickWith(poutput, "the first of two cards", [](Choice& c) { c.Second(); c.adapter = 0; c.Size(1024, 768); }, [](Params p) {
        CHECK(p.iAdapterID == 0);
        CHECK(p.iNumRes == 3);
    });
    PickWith(poutput, "a second card with 16 bits alone", [](Choice& c) {
        c.Second().modes[c_32].clear();
        c.Second().desktop.Format = c_16;
        c.Size(1024, 768);
    }, [](Params p) {
        CHECK(IsSize(p.sWindowedMode.mode, 1024, 768, c_16));
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_16));
        CHECK(p.iNumRes == 3);
    });

    PickWith(poutput, "no hardware, but software", [](Choice& c) { c.First().refusedTypes = { D3DDEVTYPE_HAL }; c.Size(1024, 768); }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));
        CHECK(p.bWindowModeValid);
    });
    PickWith(poutput, "no hardware and no software, but the slow device for tests", [](Choice& c) {
        c.First().refusedTypes = { D3DDEVTYPE_HAL, D3DDEVTYPE_SW };
        c.Size(1024, 768);
    }, [](Params p) {
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));
        CHECK_FALSE(p.bWindowModeValid);
    });
    PickWith(poutput, "no 32 bits in hardware or software: those modes are left out", [](Choice& c) {
        c.Second().refusedScreenFormats = { c_32 };
        c.Second().desktop.Format = c_16;
        c.Size(1024, 768);
    }, [](Params p) { CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_16)); });
    PickWith(poutput, "D24X8 doesn't fit", [](Choice& c) { c.First().refusedFormats = { D3DFMT_D24X8 }; c.Size(1024, 768); }, [](Params p) {
        CHECK(p.sFullScreenMode.fmtDepthStencil == D3DFMT_D16);
        CHECK(p.sWindowedMode.fmtDepthStencil == D3DFMT_D16);
    });
    PickWith(poutput, "nothing in a window", [](Choice& c) { c.First().bWindows = false; c.Size(1024, 768); }, [](Params p) {
        CHECK_FALSE(p.bWindowModeValid);
        CHECK_FALSE(p.bRunWindowed);
        CHECK(IsSize(p.sFullScreenMode.mode, 1024, 768, c_32));
        CHECK(p.sWindowedMode.mode.Width == 0);
    });

    for (const bool bFullscreen : { false, true }) {
        const auto smooth = [=](Choice& c) { c.pstore->values["Graphics.UseAntialiasing"] = 1; c.Size(1024, 768); c.bFullscreen = bFullscreen; };
        const std::string strEnd = bFullscreen ? ", fullscreen" : ", in a window";
        PickWith(poutput, ("smoothing, which the card can do" + strEnd).c_str(), smooth, [](Params p) {
            CHECK(p.bAntiAliased);
            CHECK(p.sFullScreenMode.d3dMultiSampleSetting == D3DMULTISAMPLE_2_SAMPLES);
            CHECK(p.sWindowedMode.d3dMultiSampleSetting == D3DMULTISAMPLE_2_SAMPLES);
            CHECK(std::string(p.szAAType) == "2xFSAA");
            CHECK(g_DX9Settings.m_dwAA == 2);
        });
        PickWith(poutput, ("smoothing, which the card can't do" + strEnd).c_str(), [=](Choice& c) {
            smooth(c);
            c.First().refusedSmoothing = { D3DMULTISAMPLE_2_SAMPLES, D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_6_SAMPLES, D3DMULTISAMPLE_8_SAMPLES, D3DMULTISAMPLE_16_SAMPLES };
        }, [](Params p) {
            CHECK_FALSE(p.bAntiAliased);
            CHECK(std::string(p.szAAType) == "No AA");
            CHECK(g_DX9Settings.m_dwAA == 0);
        });
        PickWith(poutput, ("smoothing, of which the card can do 4x but not 2x" + strEnd).c_str(), [=](Choice& c) {
            smooth(c);
            c.First().refusedSmoothing = { D3DMULTISAMPLE_2_SAMPLES };
        }, [](Params p) { CHECK_FALSE(p.bAntiAliased); });
    }
    PickWith(poutput, "smoothing on the second card, with 16 bits alone", [](Choice& c) {
        c.Second().modes[c_32].clear();
        c.Second().desktop.Format = c_16;
        c.First().refusedSmoothing = { D3DMULTISAMPLE_2_SAMPLES };
        c.pstore->values["Graphics.UseAntialiasing"] = 1;
        c.Size(1024, 768);
    }, [](Params p) { CHECK(p.bAntiAliased); });

    PickWith(poutput, "every filter", [](Choice& c) { c.fake.m_caps.TextureFilterCaps = 0xFFFFFFFF; c.Size(1024, 768); }, [](Params p) {
        CHECK(p.d3dMinFilter == D3DTEXF_GAUSSIANQUAD);
        CHECK(p.d3dMipFilter == D3DTEXF_LINEAR);
    });
    PickWith(poutput, "no filter", [](Choice& c) { c.fake.m_caps.TextureFilterCaps = 0; c.Size(1024, 768); }, [](Params p) {
        CHECK(p.d3dMinFilter == D3DTEXF_NONE);
    });

    CHECK(FakeDirect3D9::Current() == nullptr);
    std::vector<std::string> lines;
    for (const std::string& str : poutput->lines) {
        if (str.find("Direct3DCreate9(") != 0 && str.find("d3d.AddRef(") != 0 && str.find("d3d.Release(") != 0)
            lines.push_back(str);
    }
    CheckAgainstLog("videosettings", lines);
}

TEST_CASE("video settings: as many modes are looked at as there are with the desktop's format")
{
    // 16 bits: only one mode has that format, so only the first is looked at. 10 bits for each color: none has it
    for (const D3DFORMAT desktop : { c_16, D3DFMT_A2R10G10B10 }) {
        CAPTURE(desktop);
        Choice choice(std::make_shared<MemoryLog>());
        choice.First().desktop.Format = desktop;
        choice.First().modes[c_16].resize(2);
        choice.Size(1024, 768);
        choice.Pick();
        CHECK(IsSize(choice.params.sFullScreenMode.mode, 800, 600, c_32));
        CHECK(choice.params.iNumRes == 3);
    }
}

TEST_CASE("video settings: every card gets its own sizes, whatever its number and formats")
{
    // Windows 11 offers no 16 bits. The game crashed on a second card like that: it wrote one size into an empty list
    for (const int adapter : { 0, 1, 2 }) {
        for (const D3DFORMAT missing : { D3DFMT_UNKNOWN, c_16, c_32 }) {
            CAPTURE(adapter);
            CAPTURE(missing);
            Choice choice(std::make_shared<MemoryLog>());
            choice.d3d.m_cards.assign(3, Choice::Card());
            FakeCard& card = choice.d3d.m_cards[adapter];
            card.modes[missing].clear();
            card.modes[c_32].resize(card.modes[c_32].empty() ? 0 : 3);      // so the two formats have not the same number
            card.desktop.Format = missing == c_32 ? c_16 : c_32;
            choice.adapter = adapter;
            choice.Size(1024, 768);
            choice.Pick();

            CHECK(IsSize(choice.params.sFullScreenMode.mode, 1024, 768, card.desktop.Format));
            const std::vector<ScreenMode> sizes = GetScreenSizes();
            REQUIRE(sizes.size() == (missing == c_32 ? 3u : 2u));             // 640x480 is left out
            CHECK((sizes[0].width == 800 && sizes[0].height == 600 && sizes[0].refreshRate == 1));
            CHECK((sizes[1].width == 1024 && sizes[1].height == 768 && sizes[1].refreshRate == 1));
        }
    }
}

TEST_CASE("video settings: all sizes of a card are listed, however many they are")
{
    // There was room for 256, and nothing stopped at the last one
    Choice choice(std::make_shared<MemoryLog>());
    std::vector<D3DDISPLAYMODE>& modes = choice.First().modes[c_32];
    modes.clear();
    for (UINT i = 0; i < 300; ++i)
        modes.push_back({ 800 + 8 * i, 600 + i, 1, c_32 });
    choice.Size(800 + 8 * 299, 600 + 299);
    choice.Pick();

    CHECK(IsSize(choice.params.sFullScreenMode.mode, 800 + 8 * 299, 600 + 299, c_32));
    const std::vector<ScreenMode> sizes = GetScreenSizes();
    REQUIRE(sizes.size() == 300);
    CHECK((sizes[0].width == 800 && sizes[0].height == 600));
    CHECK((sizes[299].width == 800 + 8 * 299 && sizes[299].height == 600 + 299));
}

TEST_CASE("video settings: a mode that a card doesn't have gives no sizes")
{
    FakeDevice9 fake;
    FakeDirect3D9 d3d(std::make_shared<MemoryLog>(), fake);
    d3d.m_cards = { Choice::Card(), Choice::Card() };
    d3d.m_cards[1].modes.clear();
    const std::string strLog = LogBesideProgram("").substr(0, LogBesideProgram("").size() - 5) + "NoSizes.log";
    {
        CLogFile log("NoSizes.log");
        BackendDX9::Get()->StartChoosing(log);
        std::vector<ScreenMode> sizes(5);
        BackendDX9::Get()->GetSizes(0, 6, sizes);       // it has 3 with 32 bits and 3 with 16
        CHECK(sizes.empty());
        BackendDX9::Get()->GetSizes(0, 5, sizes);       // the last one
        CHECK(sizes.size() == 3);
        BackendDX9::Get()->GetSizes(1, 0, sizes);       // a card without any
        CHECK(sizes.empty());
        BackendDX9::Get()->EndChoosing();
    }
    CHECK(d3d.m_refs == 0);
    DeleteFileA(strLog.c_str());
}

TEST_CASE("video settings: the doorway says what a card can show")
{
    const auto poutput = std::make_shared<MemoryLog>();
    FakeDevice9 fake;
    FakeDirect3D9 d3d(poutput, fake);
    d3d.m_cards = { Choice::Card(), Choice::Card(), Choice::Card() };
    d3d.m_cards[0].modes[c_16].pop_back();
    d3d.m_cards[0].modes[c_32][3].RefreshRate = 144;
    d3d.m_cards[1].desktop.Format = c_16;
    d3d.m_cards[1].refusedScreenFormats = { c_32 };
    d3d.m_cards[2].refusedFormats = { D3DFMT_D24X8, D3DFMT_D16 };
    ScreenBackend* pscreen = BackendDX9::Get();

    const auto text = [](const ScreenChoices& choices) {
        std::string str = "desktop " + std::to_string((int)choices.desktopFormat) + ":";
        for (const ScreenMode& mode : choices.modes) {
            str += " " + std::to_string(mode.width) + "x" + std::to_string(mode.height) + "@" + std::to_string(mode.refreshRate) +
                (mode.format == TextureFormat::X8R8G8B8 ? "/32" : mode.format == TextureFormat::R5G6B5 ? "/16" : "/?");
        }
        return str;
    };
    ScreenChoices choices;
    CHECK(pscreen->GetChoices(0, choices));
    CHECK(text(choices) == "desktop 5: 800x600@1/32 1024x768@1/32 1920x1080@144/32 800x600@1/16 1024x768@1/16");
    CHECK(pscreen->GetChoices(1, choices));
    CHECK(text(choices) == "desktop 1: 800x600@1/16 1024x768@1/16 1920x1080@1/16");
    CHECK_FALSE(pscreen->GetChoices(2, choices));       // no depth buffer fits
    CHECK(choices.modes.empty());
    CHECK_FALSE(pscreen->GetChoices(3, choices));       // no such card
    CHECK(d3d.m_refs == 0);
    DeleteFileA((LogBesideProgram("").substr(0, LogBesideProgram("").size() - 5) + "ScreenChoices.log").c_str());
}

TEST_CASE("video settings: the doorway asks for smoothing with one question, and lists no modes for it")
{
    const auto poutput = std::make_shared<MemoryLog>();
    FakeDevice9 fake;
    FakeDirect3D9 d3d(poutput, fake);
    d3d.m_cards.resize(2);
    d3d.m_cards[1].refusedSmoothing = { D3DMULTISAMPLE_8_SAMPLES };
    ScreenBackend* pscreen = BackendDX9::Get();
    const auto question = [&]() {
        std::vector<std::string> lines;
        for (const std::string& str : poutput->lines) {
            if (str.find("d3d.") == 0 && str.find("d3d.Release(") != 0)
                lines.push_back(str);
        }
        poutput->lines.clear();
        return lines.size() == 1 ? lines[0] : std::to_string(lines.size()) + " questions";
    };
    CHECK(pscreen->CanSmooth(0, TextureFormat::X8R8G8B8, true, 8));
    CHECK(question() == "d3d.CheckDeviceMultiSampleType(0, type=1, format=22, windowed=1, smoothing=8) -> S_OK");
    CHECK_FALSE(pscreen->CanSmooth(1, TextureFormat::R5G6B5, false, 8));
    CHECK(question() == "d3d.CheckDeviceMultiSampleType(1, type=1, format=23, windowed=0, smoothing=8) -> 0x8876086a");
    CHECK(d3d.m_refs == 0);
}

TEST_SUITE_END();
