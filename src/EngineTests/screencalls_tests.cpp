// The Direct3D calls the engine makes to start, to change the screen, to show a frame, when the card is lost, and to end, against a log
// of the same work done by the code before it moved into BackendDX9 (logs/screencalls-*.txt, recorded at 00df3e1b). A pretend
// Direct3D and a pretend device take the calls. Both write to the same log, in the order the calls come.
//
// Making or resetting a device sets 351 settings to their defaults. The log has them once, and then only says that they came again.
//
// Not tested:
// - No device at all, not even in the last chance: the engine then opens a message box and crashes on purpose.
// - What EngineWindow does (its constructor, UpdateSurfacePointer, RenderFrame, DoIdle): it needs a window.
// - RegisterSoftwareDevice, which is only called on a PC with rgb9rast.dll. The log leaves it out.
//
// Two things differ from that code since: the one-frame buffers are dynamic from the start, and the last chance notes a card that moves the
// corners itself as one.
//
// If a change here is meant to change the calls: see meshcalls_tests.cpp.
#include <BackendDX9.h>
#include <D3DDevice9.h>
#include <EngineSettings.h>
#include <GameScreen.h>
#include <LogFile.h>
#include <VBIBManager.h>
#include <VRAMManager.h>
#include <UIVertexDefn.h>
#include <VertexGenerator.h>
#include <base.h>
#include <engine.h>
#include <geometry.h>
#include <pixelformat.h>
#include "calllog.h"
#include "clearmemory.h"
#include "enginedevice.h"
#include "fakedirect3d9.h"
#include "doctest/doctest.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {
    const HWND c_hwnd = (HWND)0x4711;       // only passed on

    std::string BesideProgram(const char* szFile)
    {
        char szProgram[MAX_PATH];
        GetModuleFileNameA(nullptr, szProgram, MAX_PATH);
        const std::string str = szProgram;
        return str.substr(0, str.rfind('\\') + 1) + szFile;
    }

    // Remembers the brightness, and fails the next resets if told to
    class ScreenDevice : public FakeDevice9 {
    public:
        std::vector<HRESULT>        m_resets;
        std::vector<D3DGAMMARAMP>   m_ramps;

        ScreenDevice()
        {
            m_caps.MaxSimultaneousTextures = 8;
            m_caps.MaxActiveLights = 8;
            m_caps.Caps2 = D3DCAPS2_CANAUTOGENMIPMAP;
        }
        STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* p)
        {
            if (!m_resets.empty()) {
                const HRESULT hr = m_resets.front();
                m_resets.erase(m_resets.begin());
                if (FAILED(hr))
                    return hr;
            }
            if (p->Windowed && p->BackBufferWidth == 0) {       // as Direct3D does: the size of the window
                p->BackBufferWidth = 640;
                p->BackBufferHeight = 480;
            }
            return FakeDevice9::Reset(p);
        }
        STDMETHOD_(void, SetGammaRamp)(UINT chain, DWORD flags, CONST D3DGAMMARAMP* pramp)
        {
            FakeDevice9::SetGammaRamp(chain, flags, pramp);
            m_ramps.push_back(*pramp);
        }
    };

    // The engine before it has a device, with a card for it. Everything is put back at the end.
    class Screen {
    public:
        std::shared_ptr<MemoryLog>          poutput;
        ScreenDevice                        fake;
        FakeDirect3D9                       d3d;
        CD3DDevice9*                        pdev = CD3DDevice9::Get();
        CD3DDevice9::SD3DDeviceSetupParams& params;
        const CD3DDevice9::SD3DDeviceSetupParams paramsBefore;
        const CDX9EngineSettings            settingsBefore;
        CD3DDevice9::SD3DVideoResolution    modes[3];
        std::vector<TEXHANDLE>              textures;

        Screen(const std::shared_ptr<MemoryLog>& poutputArg, const std::string& strName) :
            poutput(poutputArg), d3d(poutput, fake), params(*pdev->GetDeviceSetupParams()), paramsBefore(params), settingsBefore(g_DX9Settings)
        {
            Say("---- " + strName);
            UseEngineDevice(nullptr, false);
            memset(&params, 0, sizeof(params));
            params.bRunWindowed = true;
            params.sWindowedMode.mode = { 800, 600, 0, D3DFMT_X8R8G8B8 };
            params.sWindowedMode.fmtDepthStencil = D3DFMT_D24X8;
            params.sFullScreenMode.mode = { 1024, 768, 60, D3DFMT_X8R8G8B8 };
            params.sFullScreenMode.fmtDepthStencil = D3DFMT_D24X8;
            params.dwMaxTextureSize = 256;
            strcpy_s(params.szAAType, "No AA");
            modes[0] = { 800, 600, 60 };
            modes[1] = { 1024, 768, 75 };
            modes[2] = { 1280, 1024, 85 };
            params.iNumRes = 3;
            params.pFullScreenResArray = modes;
            g_DX9Settings = CDX9EngineSettings();
        }
        ~Screen()
        {
            if (pdev->IsDeviceValid())
                pdev->Shutdown();
            for (TEXHANDLE htexture : textures)
                CVRAMManager::Get()->ReleaseHandle(htexture);
            UseEngineDevice(nullptr, false);
            CVRAMManager::Get()->SetEnableMipMapGeneration(false);
            params = paramsBefore;
            g_DX9Settings = settingsBefore;
        }

        void Say(const std::string& str) { poutput->Write("-- " + str); }

        void Smooth(D3DMULTISAMPLE_TYPE smoothing)      // before the start
        {
            params.bAntiAliased = smoothing != D3DMULTISAMPLE_NONE;
            params.sWindowedMode.d3dMultiSampleSetting = params.sFullScreenMode.d3dMultiSampleSetting = smoothing;
            g_DX9Settings.m_dwAA = smoothing;
        }

        // What the rest of the game can see of it
        void SayState(HRESULT hr)
        {
            const WinPoint size = pdev->GetCurrentResolution();
            const auto* pmode = pdev->GetCurrentMode();
            const auto yes = [](bool b) { return std::string(b ? "yes" : "no"); };
            Say("result " + std::to_string(hr) + ", hardware vertices: " + yes(pdev->IsHardwareVP()) + ", windowed: " + yes(pdev->IsWindowed()) +
                ", in a frame: " + yes(pdev->IsInScene()) + ", size " + std::to_string(size.X()) + "x" + std::to_string(size.Y()) +
                ", its mode: " + (pmode == &params.sWindowedMode ? "window" : "fullscreen") + " " + std::to_string(pmode->mode.Width) + "x" +
                std::to_string(pmode->mode.Height) + " format " + std::to_string(pmode->mode.Format) + " smoothing " +
                std::to_string(pmode->d3dMultiSampleSetting) + ", smoothed: " + yes(pdev->IsAntiAliased()) + ", VSync: " + yes(params.bWaitForVSync) +
                ", small versions: " + yes(params.bAutoGenMipmap) + "/" + yes(pdev->GetDevFlags()->bCanAutoGenMipMaps) + ", 16-bit textures: " +
                yes(pdev->GetDevFlags()->bSupportsA1R5G6B6Format) + ", largest texture " + std::to_string(params.maxTextureSize) + "/" +
                std::to_string(pdev->GetMaxTextureSize()) + ", depth buffers: " + yes(pdev->GetBackBufferDepthStencil() != nullptr) + "/" +
                yes(pdev->GetRTDepthStencil() != nullptr) + ", name: " + pdev->GetDeviceSetupString());
        }

        // As EngineWindow does, with what comes after the device
        HRESULT Start()
        {
            HRESULT hr;
            {
                CLogFile log("screencalls.log");
                pdev->Initialise(&log);
                REQUIRE(pdev->CreateD3D9(&log) == S_OK);
                hr = pdev->CreateDevice(c_hwnd, &log);
            }
            DeleteFileA(BesideProgram("screencalls.log").c_str());
            SayState(hr);
            CVBIBManager::Get()->Shutdown();        // whatever another test left
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
            CVertexGenerator::Get()->Initialise();
            return hr;
        }

        void Change(const char* szWhat, bool bWindowed, DWORD width, DWORD height, int rate = 60)
        {
            Say(szWhat);
            SayState(pdev->ResetDevice(bWindowed, width, height, rate));
        }

        TEXHANDLE MakeTexture()
        {
            const TEXHANDLE htexture = CVRAMManager::Get()->AllocateHandle();
            CHECK(CVRAMManager::Get()->CreateTexture(htexture, D3DFMT_A8R8G8B8, 64, 32, false) == S_OK);
            textures.push_back(htexture);
            return htexture;
        }
        TEXHANDLE MakeTarget(int width, int height)
        {
            const TEXHANDLE htarget = CVRAMManager::Get()->AllocateHandle();
            CHECK(CVRAMManager::Get()->CreateRenderTarget(htarget, width, height) == S_OK);
            textures.push_back(htarget);
            return htarget;
        }
        // From memory that is filled again for each frame
        void DrawFrameVertices()
        {
            auto* phandle = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(CVertexGenerator::ePDBT_UIFillVB);
            void* p = nullptr;
            REQUIRE(CVBIBManager::Get()->LockDynamicVertexBuffer(phandle, 4, &p));
            memset(p, 0, 4 * sizeof(UICOLOURFILLVERTEX));
            CHECK(CVBIBManager::Get()->UnlockDynamicVertexBuffer(phandle));
            CHECK(CVBIBManager::Get()->SetVertexStream(phandle) == S_OK);
            CHECK(pdev->SetFVF(phandle->dwBufferFormat) == S_OK);
            CHECK(pdev->DrawPrimitive(D3DPT_TRIANGLESTRIP, phandle->dwFirstElementOffset, 2) == S_OK);
        }
        void DrawOnTarget(TEXHANDLE htarget)
        {
            CHECK(CVRAMManager::Get()->PushRenderTarget(htarget) == S_OK);
            DrawFrameVertices();
            CHECK(CVRAMManager::Get()->PopRenderTarget() == S_OK);
        }
    };

    // A run of settings that was there before becomes one line
    std::vector<std::string> Shorten(const std::vector<std::string>& lines)
    {
        const auto isSetting = [](const std::string& str) {
            for (const char* sz : { ".SetRenderState(", ".SetTextureStageState(", ".SetSamplerState(" }) {
                if (str.find(sz) != std::string::npos)
                    return true;
            }
            return false;
        };
        std::map<std::vector<std::string>, size_t> known;
        std::vector<std::string> result;
        for (size_t i = 0; i < lines.size(); ) {
            std::vector<std::string> run;
            for (size_t j = i; j < lines.size() && isSetting(lines[j]); ++j)
                run.push_back(lines[j]);
            if (run.size() < 20) {
                result.push_back(lines[i++]);
                continue;
            }
            i += run.size();
            const auto it = known.find(run);
            if (it != known.end()) {
                result.push_back("the " + std::to_string(run.size()) + " settings of list " + std::to_string(it->second) + " again");
                continue;
            }
            const size_t number = known.size() + 1;
            known[run] = number;
            result.push_back("list " + std::to_string(number) + " of settings:");
            result.insert(result.end(), run.begin(), run.end());
        }
        return result;
    }

    void Check(const std::string& strLog, const std::shared_ptr<MemoryLog>& poutput)
    {
        CHECK(FakeDirect3D9::Current() == nullptr);
        CheckAgainstLog(strLog, Shorten(poutput->lines));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Starting
    //
    //////////////////////////////////////////////////////////////////////////////

    void StartWith(const std::shared_ptr<MemoryLog>& poutput, const char* szName, bool bHardware, const std::function<void(Screen&)>& prepare)
    {
        CAPTURE(szName);
        Screen screen(poutput, szName);
        prepare(screen);
        CHECK(screen.Start() == S_OK);
        CHECK(screen.pdev->IsHardwareVP() == bHardware);
        CHECK(screen.pdev->IsDeviceValid());
        CHECK(screen.d3d.m_results.empty());
        screen.Say("end");
        screen.pdev->Shutdown();
        CHECK_FALSE(screen.pdev->IsDeviceValid());
        CHECK(screen.d3d.m_refs == 0);
        CHECK(screen.fake.m_refs == 0);
    }

    void StartEveryWay(const std::shared_ptr<MemoryLog>& poutput)
    {
        const HRESULT no = D3DERR_NOTAVAILABLE, bad = D3DERR_INVALIDCALL;

        StartWith(poutput, "a window", true, [](Screen&) {});
        StartWith(poutput, "fullscreen, 75 Hz", true, [](Screen& s) { s.params.bRunWindowed = false; g_DX9Settings.m_refreshrate = 75; });
        StartWith(poutput, "a window, 4x", true, [](Screen& s) { s.Smooth(D3DMULTISAMPLE_4_SAMPLES); });
        StartWith(poutput, "fullscreen, 4x", true, [](Screen& s) { s.params.bRunWindowed = false; s.Smooth(D3DMULTISAMPLE_4_SAMPLES); });
        StartWith(poutput, "VSync", true, [](Screen& s) { s.params.bWaitForVSync = true; });
        StartWith(poutput, "small versions", true, [](Screen& s) { s.params.bAutoGenMipmap = true; });
        StartWith(poutput, "small versions, which the card can't do", true, [](Screen& s) { s.params.bAutoGenMipmap = true; s.fake.m_caps.Caps2 = 0; });
        StartWith(poutput, "the second card", true, [](Screen& s) { s.d3d.m_cards.resize(2); s.params.iAdapterID = 1; });
        StartWith(poutput, "16 bits", true, [](Screen& s) { s.params.sWindowedMode.mode.Format = D3DFMT_R5G6B5; s.params.sWindowedMode.fmtDepthStencil = D3DFMT_D16; });
        StartWith(poutput, "a card without 16-bit textures", true, [](Screen& s) { s.d3d.m_cards[0].refusedFormats = { D3DFMT_A1R5G5B5 }; });
        StartWith(poutput, "a mode with no size", true, [](Screen& s) { s.params.sWindowedMode.mode = {}; s.params.sWindowedMode.fmtDepthStencil = D3DFMT_D16; });
        StartWith(poutput, "PerfHUD", true, [](Screen& s) { s.d3d.m_cards[0].strName = "NVIDIA PerfHUD"; });

        StartWith(poutput, "not pure", true, [=](Screen& s) { s.d3d.m_results = { no }; });
        StartWith(poutput, "software vertices", false, [=](Screen& s) { s.d3d.m_results = { bad, no }; });
        StartWith(poutput, "a software device", false, [=](Screen& s) { s.d3d.m_results = { no, bad, no }; });
        // The device has hardware vertices, but the engine says it doesn't
        StartWith(poutput, "last chance", true, [=](Screen& s) { s.d3d.m_results = { no, no, no, no }; });
        StartWith(poutput, "last chance, fullscreen and 4x, with software vertices and formats further down the list", false, [=](Screen& s) {
            s.params.bRunWindowed = false;
            s.Smooth(D3DMULTISAMPLE_4_SAMPLES);
            s.d3d.m_results = { no, no, no, no, no };
            s.d3d.m_cards[0].refusedScreenFormats = { D3DFMT_A2R10G10B10, D3DFMT_X8R8G8B8 };
            s.d3d.m_cards[0].refusedFormats = { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1 };
        });
        StartWith(poutput, "last chance, with no format that fits", true, [=](Screen& s) {
            s.d3d.m_results = { no, no, no, no };
            s.d3d.m_cards[0].refusedTypes = { D3DDEVTYPE_HAL };
            s.d3d.m_cards[0].refusedFormats = { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16 };
        });

        StartWith(poutput, "the ATI card that gets software vertices", false, [](Screen& s) { s.d3d.m_cards[0].vendor = 0x1002; s.d3d.m_cards[0].device = 0x4151; });
        StartWith(poutput, "the SiS card that gets software vertices", false, [](Screen& s) { s.d3d.m_cards[0].vendor = 0x1039; s.d3d.m_cards[0].device = 0x6330; });
        StartWith(poutput, "another ATI card", true, [](Screen& s) { s.d3d.m_cards[0].vendor = 0x1002; s.d3d.m_cards[0].device = 0x6330; });
        // After its own first try it is treated as any other
        StartWith(poutput, "the ATI card, whose first device fails", true, [=](Screen& s) {
            s.d3d.m_cards[0].vendor = 0x1002;
            s.d3d.m_cards[0].device = 0x4151;
            s.d3d.m_results = { no };
        });
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Changing
    //
    //////////////////////////////////////////////////////////////////////////////

    void ChangeInEveryWay(const std::shared_ptr<MemoryLog>& poutput)
    {
        {
            Screen screen(poutput, "sizes");
            screen.Start();
            screen.Change("to no size, before there was one", true, 0, 0);
            screen.Change("to 800x600", true, 800, 600);
            screen.Change("to what it is: nothing happens", true, 800, 600, 85);
            screen.Change("wider", true, 900, 600);
            screen.Change("higher", true, 900, 700);
            screen.Change("to no size", true, 0, 0);
            screen.Change("to no height", true, 1000, 0);
            screen.Change("fullscreen in the same size: the rate stays", false, 900, 700, 75);
            screen.Change("fullscreen in another size", false, 1024, 768, 75);
            screen.Change("another rate alone: nothing happens", false, 1024, 768, 85);
            screen.Change("fullscreen, to no size", false, 0, 0, 85);
            screen.Change("to a window, with no size", true, 0, 0);
            screen.Change("fullscreen, with no size", false, 0, 0, 85);
            screen.Change("to a window in another size", true, 640, 480, 85);
        }
        for (const D3DMULTISAMPLE_TYPE smoothing : { D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_4_SAMPLES }) {
            Screen screen(poutput, smoothing ? "settings, 4x" : "settings");
            screen.Smooth(smoothing);
            screen.Start();
            screen.Change("to 800x600", true, 800, 600);
            screen.MakeTexture();
            const auto change = [&](const char* szWhat) {
                screen.Change(szWhat, true, 800, 600);
                screen.MakeTexture();
            };
            g_DX9Settings.m_bVSync = true;
            change("VSync on");
            g_DX9Settings.m_bVSync = false;
            change("VSync off");
            g_DX9Settings.m_iMaxTextureSize = 3;
            change("larger textures");
            g_DX9Settings.m_iMaxTextureSize = 0;
            change("smaller textures");
            g_DX9Settings.m_bAutoGenMipmaps = true;
            change("small versions on");
            g_DX9Settings.m_bVSync = true;
            change("and only the next reset really switches them on");
            g_DX9Settings.m_bVSync = false;
            g_DX9Settings.m_bAutoGenMipmaps = false;
            change("small versions off");
            g_DX9Settings.m_dwAA = 2;
            change("2x");
            g_DX9Settings.m_dwAA = 0;
            change("no smoothing");
            g_DX9Settings.m_dwAA = 4;
            change("4x");
            screen.Change("fullscreen, 4x", false, 1024, 768);
            g_DX9Settings.m_dwAA = 0;
            screen.Change("no smoothing", false, 1024, 768);
            screen.Change("back to the window, which was 4x", true, 800, 600);
        }
        {
            Screen screen(poutput, "small versions, which the card can't do");
            screen.fake.m_caps.Caps2 = 0;
            screen.Start();
            screen.Change("to 800x600", true, 800, 600);
            g_DX9Settings.m_bAutoGenMipmaps = true;
            screen.Change("on", true, 800, 600);
            screen.Change("again, as they still differ", true, 800, 600);
            screen.MakeTexture();
        }
        for (const D3DMULTISAMPLE_TYPE smoothing : { D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_4_SAMPLES }) {
            Screen screen(poutput, smoothing ? "with everything in use, 4x" : "with everything in use");
            screen.Smooth(smoothing);
            screen.Start();
            screen.Change("to 800x600", true, 800, 600);
            const TEXHANDLE htexture = screen.MakeTexture(), hfirst = screen.MakeTarget(200, 100), hsecond = screen.MakeTarget(64, 128);
            const auto draw = [&]() {
                screen.Say("draw");
                CVRAMManager::Get()->SetTexture(htexture, 0);
                screen.DrawFrameVertices();
                screen.DrawOnTarget(hfirst);
                screen.DrawOnTarget(hsecond);
            };
            draw();
            screen.Change("another size", true, 900, 700);
            draw();
            screen.fake.m_resets = { D3DERR_DEVICELOST };
            screen.Change("another size, which fails", true, 1000, 800);
            screen.Change("the same size again: nothing happens", true, 1000, 800);
            screen.Change("no size, which works", true, 0, 0);
            draw();
            screen.fake.m_resets = { D3DERR_INVALIDCALL };
            screen.Change("fullscreen, which fails", false, 1024, 768, 75);
            screen.Change("back to the window", true, 1000, 800);
            draw();
            screen.Say("while a target is drawn on");
            CHECK(CVRAMManager::Get()->PushRenderTarget(hfirst) == S_OK);
            screen.Change("another size", true, 800, 600);
            draw();
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Frames, and the end
    //
    //////////////////////////////////////////////////////////////////////////////

    void ShowFrames(const std::shared_ptr<MemoryLog>& poutput)
    {
        {
            Screen screen(poutput, "frames");
            CD3DDevice9* pdev = screen.pdev;
            screen.Start();
            screen.Change("to 800x600", true, 800, 600);
            for (int i = 0; i < 3; ++i) {
                CHECK(pdev->BeginScene() == S_OK);
                CHECK(pdev->IsInScene());
                CHECK(pdev->ClearScreen() == S_OK);
                screen.DrawFrameVertices();
                CHECK(pdev->EndScene() == S_OK);
                CHECK_FALSE(pdev->IsInScene());
                CHECK(pdev->RenderFinished() == S_OK);
            }
            for (const char* szMethod : { "BeginScene", "Clear", "EndScene", "Present" }) {
                screen.Say(std::string("fails: ") + szMethod);
                screen.fake.m_calls.failures[szMethod] = D3DERR_DEVICELOST;
                for (const HRESULT hr : { pdev->BeginScene(), pdev->ClearScreen(), pdev->EndScene(), pdev->RenderFinished() })
                    screen.Say("result " + std::to_string(hr));
                screen.fake.m_calls.failures.clear();
                CHECK(pdev->IsInScene() == (std::string(szMethod) == "EndScene"));
                if (pdev->IsInScene()) {
                    CHECK(pdev->EndScene() == S_OK);
                    CHECK_FALSE(pdev->IsInScene());
                }
            }
            for (const HRESULT hr : { S_OK, D3DERR_DEVICELOST, D3DERR_DEVICENOTRESET, D3DERR_DRIVERINTERNALERROR }) {
                screen.fake.m_calls.failures["TestCooperativeLevel"] = hr;
                CHECK(pdev->TestCooperativeLevel() == hr);
            }
        }
        for (const D3DMULTISAMPLE_TYPE smoothing : { D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_4_SAMPLES }) {
            Screen screen(poutput, smoothing ? "the end with everything in use, 4x" : "the end with everything in use");
            screen.Smooth(smoothing);
            screen.Start();
            screen.Change("to 800x600", true, 800, 600);
            const TEXHANDLE htexture = screen.MakeTexture(), htarget = screen.MakeTarget(200, 100);
            BYTE vertices[4 * sizeof(D3DVertex)] = {};
            CVBIBManager::SVBIBHandle hvertices, hindices;
            WORD indices[6] = { 0, 1, 2, 2, 1, 3 };
            CHECK(CVBIBManager::Get()->AddVerticesToBuffer(&hvertices, vertices, 4, sizeof(D3DVertex), D3DFVF_VERTEX));
            CHECK(CVBIBManager::Get()->AddIndicesToBuffer(&hindices, (BYTE*)indices, 6, D3DFMT_INDEX16));
            screen.pdev->BeginScene();
            CVRAMManager::Get()->SetTexture(htexture, 0);
            screen.DrawFrameVertices();
            CHECK(CVBIBManager::Get()->SetVertexAndIndexStreams(&hvertices, &hindices) == S_OK);
            CHECK(CVRAMManager::Get()->PushRenderTarget(htarget) == S_OK);
            screen.Say("end");
            screen.pdev->Shutdown();
            CHECK_FALSE(screen.pdev->IsDeviceValid());
            CHECK(screen.d3d.m_refs == 0);
            screen.Say("textures released later");
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // The engine
    //
    //////////////////////////////////////////////////////////////////////////////

    class EngineScreen : public Screen {
    public:
        TRef<Engine> pengine;

        EngineScreen(const std::shared_ptr<MemoryLog>& poutput, const std::string& strName) : Screen(poutput, strName)
        {
            Start();
            pengine = CreateEngine(true, true, 0, c_hwnd);
        }

        bool Ask(const char* szWhat, HRESULT hrCard = S_OK)
        {
            Say(szWhat);
            fake.m_calls.failures["TestCooperativeLevel"] = hrCard;
            bool bChanges = false;
            const bool bReady = pengine->IsDeviceReady(bChanges);
            const WinPoint size = pengine->GetFullscreenSize();
            Say(std::string("ready: ") + (bReady ? "yes" : "no") + ", changes: " + (bChanges ? "yes" : "no") + ", fullscreen size " +
                std::to_string(size.X()) + "x" + std::to_string(size.Y()) + " at " + std::to_string(g_DX9Settings.m_refreshrate));
            SayState(S_OK);
            return bReady;
        }
        template<class Change>
        void Set(const char* szWhat, Change change)
        {
            Say(szWhat);
            change(pengine);
            SayState(S_OK);
        }
    };

    void UseTheEngine(const std::shared_ptr<MemoryLog>& poutput)
    {
        {
            EngineScreen screen(poutput, "the menu's settings");
            CHECK(screen.Ask("the first time"));
            CHECK(screen.Ask("the second time: nothing happens"));
            screen.Set("VSync on", [](Engine* p) { p->SetVSync(true); });
            screen.Set("VSync on again: nothing happens", [](Engine* p) { p->SetVSync(true); });
            screen.Set("VSync off", [](Engine* p) { p->SetVSync(false); });
            screen.Set("textures of 2048", [](Engine* p) { p->SetMaxTextureSize(3); });
            screen.Set("too large: back to 256", [](Engine* p) { p->SetMaxTextureSize(4); });
            screen.Set("too large again: two black frames, but no reset", [](Engine* p) { p->SetMaxTextureSize(4); });
            screen.Set("small versions on", [](Engine* p) { p->SetAutoGenMipMaps(true); });
            screen.pdev->BeginScene();
            screen.Set("small versions off, in a frame", [](Engine* p) { p->SetAutoGenMipMaps(false); });
            CHECK(screen.Ask("ready"));

            screen.Set("fullscreen: nothing happens yet", [](Engine* p) { p->SetFullscreen(true); });
            CHECK(screen.pengine->IsFullscreen());
            CHECK(screen.Ask("now it does"));
            CHECK(screen.Ask("ready"));
            screen.Set("fullscreen in 1280x1024 at 85", [](Engine* p) { p->SetFullscreenSize(Vector(1280, 1024, 85)); });
            CHECK(screen.Ask("now it does"));
            screen.Set("another rate alone", [](Engine* p) { p->SetFullscreenSize(Vector(1280, 1024, 60)); });
            CHECK(screen.Ask("nothing happens, as the size is the same"));
            screen.Set("VSync on", [](Engine* p) { p->SetVSync(true); });
            screen.Set("a window", [](Engine* p) { p->SetFullscreen(false); });
            CHECK(screen.Ask("now it does"));
        }
        {
            EngineScreen screen(poutput, "fullscreen sizes that fail");
            CHECK(screen.Ask("the first time"));
            screen.fake.m_resets = { D3DERR_INVALIDCALL, D3DERR_INVALIDCALL };
            screen.Set("fullscreen in 1280x1024", [](Engine* p) { p->SetFullscreen(true); p->SetFullscreenSize(Vector(1280, 1024, 85)); });
            CHECK(screen.Ask("the third size works"));
            CHECK(screen.pengine->GetFullscreenSize() == WinPoint(800, 600));
        }
        for (const bool bFullscreen : { false, true }) {
            EngineScreen screen(poutput, bFullscreen ? "a lost card, fullscreen" : "a lost card, in a window");
            screen.pengine->SetFullscreen(bFullscreen);
            CHECK(screen.Ask("fine"));
            CHECK_FALSE(screen.Ask("another error: nothing changes", D3DERR_DRIVERINTERNALERROR));
            CHECK(screen.Ask("and it is fine: nothing happens"));
            CHECK_FALSE(screen.Ask("lost", D3DERR_DEVICELOST));
            CHECK_FALSE(screen.Ask("still lost", D3DERR_DEVICELOST));
            screen.fake.m_resets = { D3DERR_DEVICELOST };
            CHECK_FALSE(screen.Ask("returned, but the reset fails", D3DERR_DEVICENOTRESET));
            CHECK(screen.Ask("returned", D3DERR_DEVICENOTRESET));
            CHECK(screen.Ask("fine"));
            CHECK_FALSE(screen.Ask("lost", D3DERR_DEVICELOST));
            CHECK(screen.Ask("fine again, without having to return"));
            CHECK(screen.Ask("returned, without having been lost", D3DERR_DEVICENOTRESET));
        }
        {
            EngineScreen screen(poutput, "brightness");
            for (const float level : { 1.0f, 1.5f, 2.0f, 0.5f, 3.0f }) {
                screen.Say("level " + std::to_string(level));
                screen.pengine->SetGammaLevel(level);
                screen.Say("is " + std::to_string(screen.pengine->GetGammaLevel()));
            }
            REQUIRE(screen.fake.m_ramps.size() == 5);
            for (int i = 0; i < 3; ++i) {
                const D3DGAMMARAMP& ramp = screen.fake.m_ramps[i];
                const std::pair<const char*, const WORD*> colors[] = { { "red", ramp.red }, { "green", ramp.green }, { "blue", ramp.blue } };
                for (const auto& color : colors) {
                    for (int first = 0; first < 256; first += 16) {
                        std::string str = std::string(color.first) + " from " + std::to_string(first) + ":";
                        for (int j = first; j < first + 16; ++j)
                            str += " " + std::to_string(color.second[j]);
                        screen.Say(str);
                    }
                }
            }
            CHECK(memcmp(&screen.fake.m_ramps[3], &screen.fake.m_ramps[0], sizeof(D3DGAMMARAMP)) == 0);
            CHECK(memcmp(&screen.fake.m_ramps[4], &screen.fake.m_ramps[2], sizeof(D3DGAMMARAMP)) == 0);

            screen.Say("the end of the engine");
            screen.pengine->TerminateEngine(true);
            CHECK_FALSE(screen.pengine->IsValid());
            bool bChanges = false;
            CHECK_FALSE(screen.pengine->IsDeviceReady(bChanges));
            screen.pengine->SetGammaLevel(1.25f);           // no device: only remembered
            CHECK(screen.fake.m_ramps.size() == 5);
        }
    }
}

TEST_SUITE_BEGIN("Screen calls");

TEST_CASE("screen: starting makes the same calls as before the move")
{
    ClearedMemory cleared;
    const auto poutput = std::make_shared<MemoryLog>();
    StartEveryWay(poutput);
    Check("screencalls-start", poutput);
}

TEST_CASE("screen: changing the size and the settings makes the same calls as before the move")
{
    ClearedMemory cleared;
    const auto poutput = std::make_shared<MemoryLog>();
    ChangeInEveryWay(poutput);
    Check("screencalls-change", poutput);
}

TEST_CASE("screen: frames and the end make the same calls as before the move")
{
    ClearedMemory cleared;
    const auto poutput = std::make_shared<MemoryLog>();
    ShowFrames(poutput);
    Check("screencalls-frames", poutput);
}

TEST_CASE("screen: the engine's settings, a lost card and brightness make the same calls as before the move")
{
    ClearedMemory cleared;
    const auto poutput = std::make_shared<MemoryLog>();
    UseTheEngine(poutput);
    // One call is newer than the move and was added to the log by hand: ClearScreen sets the whole area before it clears
    Check("screencalls-engine", poutput);
}

TEST_CASE("screen: -d3dlog's stand-in is there from the first call, and -d3dpictures saves a frame before it is shown")
{
    ClearedMemory cleared;
    const std::string strLog = BesideProgram("screencalls-d3dlog.txt"), strPictures = BesideProgram("screencalls-picture");
    {
        Screen screen(std::make_shared<MemoryLog>(), "options");
        screen.d3d.m_bWrap = false;
        REQUIRE(CD3DDevice9::LogCallsTo(strLog.c_str(), 1));
        CHECK(screen.Start() == S_OK);

        std::vector<std::string>& calls = screen.fake.m_calls.calls;
        const auto find = [&](const char* szStart, size_t from) {
            while (from < calls.size() && calls[from].compare(0, strlen(szStart), szStart) != 0)
                ++from;
            return from;
        };
        calls.clear();
        screen.pdev->RenderFinished();
        CHECK(calls.size() == 1);                               // Present alone
        calls.clear();
        CD3DDevice9::SavePicturesTo(strPictures.c_str(), 1);
        screen.pdev->RenderFinished();
        CD3DDevice9::SavePicturesTo("", 1);
        CHECK(find("GetRenderTargetData", 0) < find("Present", 0));
        CHECK(find("Present", 0) == calls.size() - 1);

        screen.pdev->Shutdown();
        CD3DDevice9::LogCallsTo(nullptr, 1);
    }
    const std::vector<std::string> lines = ReadLogLines(strLog);
    DeleteFileA(strLog.c_str());
    REQUIRE(lines.size() > 8);
    CHECK(lines[2].compare(0, 18, "device1 = 800x600 ") == 0);
    CHECK(lines[3].find("device1.GetDeviceCaps(") == 0);
    CHECK(lines[4].find("device1.Clear(") == 0);
    CHECK(lines[6].find("device1.Present(") == 0);
    for (const std::string& str : lines)
        CHECK(str.find("GetRenderTargetData") == std::string::npos);        // the picture's own calls aren't in the log

    // The number of the picture goes on from other tests' pictures
    WIN32_FIND_DATAA found;
    const HANDLE hfind = FindFirstFileA((strPictures + "*.bmp").c_str(), &found);
    REQUIRE(hfind != INVALID_HANDLE_VALUE);
    CHECK_FALSE(FindNextFileA(hfind, &found));
    FindClose(hfind);
    CHECK(found.nFileSizeLow == 54 + 800 * 600 * 4);
    DeleteFileA(BesideProgram(found.cFileName).c_str());
}

TEST_CASE("screen: the doorway starts, changes and ends it with the same calls as the older code")
{
    ClearedMemory cleared;
    BackendDX9* pbackend = BackendDX9::Get();
    ScreenSettings settings;
    settings.adapter = 1;
    settings.width = 1280;
    settings.height = 1024;
    settings.bWindowed = false;
    settings.refreshRate = 85;
    settings.bVSync = true;
    settings.smoothing = 4;
    settings.largestTexture = 1024;
    settings.bSmallVersions = true;

    std::vector<std::string> lines[2];
    for (const bool bDoorway : { false, true }) {
        const auto poutput = std::make_shared<MemoryLog>();
        Screen screen(poutput, "the same");
        screen.d3d.m_cards.resize(2);
        if (bDoorway) {
            CHECK(pbackend->Start(c_hwnd, settings));       // what the older code picked before is something else
            DeleteFileA(BesideProgram("DeviceCreation.log").c_str());
            screen.SayState(S_OK);
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
            CVertexGenerator::Get()->Initialise();
        } else {
            screen.params.iAdapterID = 1;
            screen.params.bRunWindowed = false;
            screen.params.sFullScreenMode.mode.Width = 1280;
            screen.params.sFullScreenMode.mode.Height = 1024;
            screen.params.sFullScreenMode.d3dMultiSampleSetting = D3DMULTISAMPLE_4_SAMPLES;
            screen.params.bAntiAliased = screen.params.bWaitForVSync = screen.params.bAutoGenMipmap = true;
            screen.params.maxTextureSize = CD3DDevice9::eMTS_1024;
            screen.params.dwMaxTextureSize = 1024;
            g_DX9Settings.m_refreshrate = 85;
            CHECK(screen.Start() == S_OK);
        }
        CHECK(screen.pdev->IsAntiAliased());
        CHECK(screen.pdev->GetMaxTextureSize() == 1024);

        g_DX9Settings.m_dwAA = 2;
        g_DX9Settings.m_iMaxTextureSize = 1;
        ScreenSettings next;
        next.width = 900;
        next.height = 700;
        next.smoothing = 2;
        next.largestTexture = 512;
        screen.Say("change");
        if (bDoorway)
            CHECK(pbackend->Resize(next));
        else
            CHECK(screen.pdev->ResetDevice(true, 900, 700) == S_OK);
        screen.SayState(S_OK);
        screen.fake.m_resets = { D3DERR_DEVICELOST };
        next.width = next.height = 0;
        if (bDoorway)
            CHECK_FALSE(pbackend->Resize(next));
        else
            CHECK(screen.pdev->ResetDevice(true) == D3DERR_DEVICELOST);
        screen.Say("end");
        if (bDoorway)
            pbackend->Stop();
        else
            screen.pdev->Shutdown();
        CHECK_FALSE(screen.pdev->IsDeviceValid());
        lines[bDoorway] = poutput->lines;
    }
    CHECK(lines[0].size() > 700);
    CHECK(lines[0] == lines[1]);
}

TEST_CASE("screen: what the doorway says about frames and the card")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "answers");
    screen.Start();
    BackendDX9* pbackend = BackendDX9::Get();
    std::map<std::string, HRESULT>& failures = screen.fake.m_calls.failures;

    failures["BeginScene"] = D3DERR_INVALIDCALL;
    CHECK_FALSE(pbackend->BeginFrame());
    CHECK_FALSE(screen.pdev->IsInScene());
    failures.clear();
    CHECK(pbackend->BeginFrame());
    failures["EndScene"] = D3DERR_DEVICELOST;
    CHECK_FALSE(pbackend->EndFrame());
    CHECK(screen.pdev->IsInScene());
    failures.clear();
    CHECK(pbackend->EndFrame());
    CHECK_FALSE(screen.pdev->IsInScene());
    screen.fake.m_calls.calls.clear();
    pbackend->ShowFrame();
    CHECK(screen.fake.m_calls.calls == std::vector<std::string>{ "Present null null null null" });

    CHECK(pbackend->GetCardState() == CardState::Working);
    failures["TestCooperativeLevel"] = D3DERR_DEVICELOST;
    CHECK(pbackend->GetCardState() == CardState::Lost);
    failures["TestCooperativeLevel"] = D3DERR_DEVICENOTRESET;
    CHECK(pbackend->GetCardState() == CardState::Returned);
    failures["TestCooperativeLevel"] = D3DERR_DRIVERINTERNALERROR;
    CHECK(pbackend->GetCardState() == CardState::Unknown);

    uint16_t ramp[3 * 256];
    for (int i = 0; i < 3 * 256; ++i)
        ramp[i] = (uint16_t)(i * 80);
    pbackend->SetBrightness(ramp);
    REQUIRE(screen.fake.m_ramps.size() == 1);
    CHECK(memcmp(&screen.fake.m_ramps[0], ramp, sizeof(ramp)) == 0);
}

TEST_CASE("screen: without the pretend Direct3D, the real one is there")
{
    CHECK(FakeDirect3D9::Current() == nullptr);
    IDirect3D9* pd3d = Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(pd3d != nullptr);
    CHECK(pd3d->Release() == 0);
}

TEST_CASE("screen: the smoothing the menu asks for, on cards that can do all, none or some of it")
{
    ClearedMemory cleared;
    struct Answer {
        uint32_t    setting;
        const char* szText;
    };
    struct Kind {
        const char*                     szName;
        std::set<D3DMULTISAMPLE_TYPE>   refused;
        Answer                          answers[18];        // for the numbers 0 to 17
    };
    const Answer none = { 0, "No AA" }, x2 = { 2, "2xFSAA" }, x4 = { 4, "4xFSAA" }, x6 = { 6, "6xFSAA" }, x8 = { 8, "8xFSAA" }, x16 = { 16, "16xFSAA" };
    const Answer kept = { 0, "before" };                    // 11 to 15 leave the text as it was
    const D3DMULTISAMPLE_TYPE s2 = D3DMULTISAMPLE_2_SAMPLES, s4 = D3DMULTISAMPLE_4_SAMPLES, s6 = D3DMULTISAMPLE_6_SAMPLES,
        s8 = D3DMULTISAMPLE_8_SAMPLES, s16 = D3DMULTISAMPLE_16_SAMPLES;
    const Kind kinds[] = {
        { "all",        {},                       { none, x2, x2, x4, x4, x6, x6, x8, x8, x16, none, kept, kept, kept, kept, kept, x16, none } },
        { "nothing",    { s2, s4, s6, s8, s16 },  { none, none, none, none, none, none, none, none, none, none, none, kept, kept, kept, kept, kept, none, none } },
        { "only 2x",    { s4, s6, s8, s16 },      { none, x2, x2, none, none, none, none, none, none, none, none, kept, kept, kept, kept, kept, none, none } },
        { "4x, not 2x", { s2, s6, s8, s16 },      { none, none, none, none, none, none, none, none, none, none, none, kept, kept, kept, kept, kept, none, none } },
    };
    for (const Kind& kind : kinds) {
        CAPTURE(kind.szName);
        EngineScreen screen(std::make_shared<MemoryLog>(), kind.szName);
        screen.d3d.m_cards[0].refusedSmoothing = kind.refused;
        for (uint32_t number = 0; number < 18; ++number) {
            CAPTURE(number);
            g_DX9Settings.m_dwAA = 99;                      // none of the numbers
            strcpy_s(screen.params.szAAType, "before");
            const int refsBefore = screen.d3d.m_refs;
            screen.poutput->lines.clear();
            screen.pengine->SetAA(number);
            CHECK(g_DX9Settings.m_dwAA == kind.answers[number].setting);
            CHECK(std::string(screen.params.szAAType) == kind.answers[number].szText);
            CHECK(screen.d3d.m_refs == refsBefore);
            CHECK_FALSE(screen.poutput->lines.empty());

            // The same number again changes nothing
            const uint32_t setting = g_DX9Settings.m_dwAA;
            strcpy_s(screen.params.szAAType, "again");
            screen.poutput->lines.clear();
            screen.pengine->SetAA(setting);
            CHECK(screen.poutput->lines.empty());
            CHECK(std::string(screen.params.szAAType) == "again");
        }
    }
}

TEST_CASE("screen: what the menu's smoothing asks the card, and that it takes effect at once")
{
    ClearedMemory cleared;
    // Making and releasing the IDirect3D9 for the questions is left out: that may change
    const auto questions = [](const MemoryLog& log) {
        std::vector<std::string> result;
        for (const std::string& str : log.lines) {
            if (str.find("d3d.") == 0 && str.find("d3d.AddRef(") != 0 && str.find("d3d.Release(") != 0)
                result.push_back(str);
        }
        return result;
    };
    typedef std::vector<std::string> Lines;
    EngineScreen screen(std::make_shared<MemoryLog>(), "questions");
    screen.d3d.m_cards.resize(2);
    const auto ask = [&](uint32_t number) {
        screen.poutput->lines.clear();
        screen.pengine->SetAA(number);
        return questions(*screen.poutput);
    };
    CHECK(ask(4) == Lines{ "d3d.CheckDeviceMultiSampleType(0, type=1, format=22, windowed=1, smoothing=2) -> S_OK",
        "d3d.CheckDeviceMultiSampleType(0, type=1, format=22, windowed=1, smoothing=4) -> S_OK" });
    CHECK(screen.pdev->GetCurrentMode()->d3dMultiSampleSetting == D3DMULTISAMPLE_4_SAMPLES);
    CHECK(ask(2) == Lines{ "d3d.CheckDeviceMultiSampleType(0, type=1, format=22, windowed=1, smoothing=2) -> S_OK" });
    CHECK(screen.pdev->GetCurrentMode()->d3dMultiSampleSetting == D3DMULTISAMPLE_2_SAMPLES);
    CHECK(ask(0).empty());
    CHECK_FALSE(screen.pdev->IsAntiAliased());

    // Fullscreen, in 16 bits, on the second card
    screen.pengine->SetFullscreen(true);
    CHECK(screen.Ask("fullscreen"));
    // Both, as today the engine still takes the format of the mode it started with, the window's
    screen.params.sWindowedMode.mode.Format = screen.params.sFullScreenMode.mode.Format = D3DFMT_R5G6B5;
    screen.params.iAdapterID = 1;
    CHECK(ask(16) == Lines{ "d3d.CheckDeviceMultiSampleType(1, type=1, format=23, windowed=0, smoothing=2) -> S_OK",
        "d3d.CheckDeviceMultiSampleType(1, type=1, format=23, windowed=0, smoothing=16) -> S_OK" });
    CHECK(screen.pdev->IsAntiAliased());
    screen.d3d.m_cards[1].refusedSmoothing = { D3DMULTISAMPLE_2_SAMPLES };
    CHECK(ask(8) == Lines{ "d3d.CheckDeviceMultiSampleType(1, type=1, format=23, windowed=0, smoothing=2) -> 0x8876086a" });
    CHECK_FALSE(screen.pdev->IsAntiAliased());
}

TEST_CASE("screen: the engine's pixel format, and which of the card's modes it keeps")
{
    ClearedMemory cleared;
    for (const D3DFORMAT format : { D3DFMT_X8R8G8B8, D3DFMT_R5G6B5 }) {
        const bool b32 = format == D3DFMT_X8R8G8B8;
        CAPTURE(b32);
        Screen screen(std::make_shared<MemoryLog>(), "formats");
        screen.params.sWindowedMode.mode.Format = format;
        // 640x480, 1366x768 and so on have a name in the engine, the others don't
        CD3DDevice9::SD3DVideoResolution sizes[] = {
            { 640, 480, 1 }, { 720, 576, 2 }, { 800, 600, 3 }, { 1024, 768, 4 }, { 1152, 864, 5 }, { 1280, 720, 6 }, { 1280, 1024, 7 }, { 1366, 768, 8 },
            { 1400, 1050, 9 }, { 1440, 900, 10 }, { 1600, 900, 11 }, { 1600, 1200, 12 }, { 1680, 1050, 13 }, { 1920, 1080, 14 }, { 1920, 1200, 15 },
            { 1920, 1440, 16 }, { 2560, 1080, 17 }, { 2560, 1440, 18 }, { 3840, 2160, 19 }
        };
        screen.params.pFullScreenResArray = sizes;
        screen.params.iNumRes = (int)(sizeof(sizes) / sizeof(sizes[0]));
        REQUIRE(screen.Start() == S_OK);
        const TRef<Engine> pengine = CreateEngine(true, true, 0, c_hwnd);

        const PixelFormat* ppf = pengine->GetPrimaryPixelFormat();
        CHECK(ppf->PixelBits() == (b32 ? 32 : 16));
        CHECK(ppf->RedMask() == (b32 ? 0x00FF0000 : 0xF800));
        CHECK(ppf->GreenMask() == (b32 ? 0x0000FF00 : 0x07E0));
        CHECK(ppf->BlueMask() == (b32 ? 0x000000FF : 0x001F));
        CHECK(ppf->AlphaMask() == (b32 ? 0xFF000000 : 0));
        CHECK(std::string((PCC)pengine->GetPixelFormatName()) == (b32 ? "Bits per pixel = 32" : "Bits per pixel = 16"));

        // Of two with the same width, going up finds the first and going down the last
        const auto walk = [&](bool bLarger, int count) {
            std::string str;
            for (int i = 0; i < count; ++i) {
                pengine->ChangeFullscreenSize(bLarger);
                const WinPoint size = pengine->GetFullscreenSize();
                str += std::to_string(size.X()) + "x" + std::to_string(size.Y()) + "@" + std::to_string(g_DX9Settings.m_refreshrate) + " ";
            }
            return str;
        };
        pengine->SetFullscreenSize(Vector(1, 1, 60));
        CHECK(walk(true, 12) == "640x480@1 800x600@3 1024x768@4 1280x1024@7 1366x768@8 1400x1050@9 1440x900@10 1600x1200@12 1680x1050@13 1920x1080@14 "
            "2560x1440@18 2560x1440@18 ");
        CHECK(walk(false, 12) == "1920x1200@15 1680x1050@13 1600x1200@12 1440x900@10 1400x1050@9 1366x768@8 1280x1024@7 1024x768@4 800x600@3 640x480@1 "
            "640x480@1 640x480@1 ");
    }
}

TEST_CASE("screen: the card's name for the log, with the smoothing once it is in effect")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "name");
    screen.d3d.m_cards[0].strName = "A card";
    screen.Start();
    const TRef<Engine> pengine = CreateEngine(true, true, 0, c_hwnd);
    const auto name = [&]() { return std::string((PCC)pengine->GetDeviceName()); };
    CHECK(name() == "A card [Pure HWVP, No AA]");
    pengine->SetAA(4);
    CHECK(name() == "A card [Pure HWVP, 4xFSAA]");
    screen.fake.m_resets = { D3DERR_DEVICELOST };
    pengine->SetAA(0);                                      // the change fails, so the name stays
    CHECK(name() == "A card [Pure HWVP, 4xFSAA]");
}

TEST_CASE("screen: the first picture with a see-through color changes the engine's pixel format, if that has no room for one")
{
    ClearedMemory cleared;
    struct Kind {
        D3DFORMAT   format;
        bool        bRefused;               // the card has no textures of 16 bits with one for see-through
        int         bits;
        DWORD       alpha;
    };
    for (const Kind& kind : { Kind{ D3DFMT_X8R8G8B8, false, 32, 0xFF000000 }, Kind{ D3DFMT_R5G6B5, false, 16, 0x8000 }, Kind{ D3DFMT_R5G6B5, true, 32, 0xFF000000 } }) {
        CAPTURE(kind.bits);
        CAPTURE(kind.bRefused);
        Screen screen(std::make_shared<MemoryLog>(), "see-through");
        screen.params.sWindowedMode.mode.Format = kind.format;
        if (kind.bRefused)
            screen.d3d.m_cards[0].refusedFormats = { D3DFMT_A1R5G5B5 };
        screen.Start();
        const TRef<Engine> pengine = CreateEngine(true, true, 0, c_hwnd);
        const auto isFormat = [&](int bits, DWORD alpha) {
            const PixelFormat* ppf = pengine->GetPrimaryPixelFormat();
            return ppf->PixelBits() == bits && ppf->AlphaMask() == alpha;
        };
        const bool b32 = kind.format == D3DFMT_X8R8G8B8;
        CHECK(isFormat(b32 ? 32 : 16, b32 ? 0xFF000000 : 0));
        TRef<Surface> psurface = pengine->CreateSurface(WinPoint(16, 16), SurfaceType2D());
        CHECK(isFormat(b32 ? 32 : 16, b32 ? 0xFF000000 : 0));
        psurface = pengine->CreateSurface(WinPoint(16, 16), SurfaceTypeColorKey());
        CHECK(isFormat(kind.bits, kind.alpha));
        CHECK(psurface->GetPixelFormat()->PixelBits() == kind.bits);
    }
}

TEST_CASE("screen: the game's side of it tells what CD3DDevice9 has, at once")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "the game's side");
    CHECK(GetScreen() == BackendDX9::Get());
    screen.params.iAdapterID = 1;
    screen.d3d.m_cards.resize(2);
    screen.params.monitorInfo.rcMonitor = { -1280, 10, 0, 1034 };
    CHECK_FALSE(GetGameScreen().bStarted);
    CHECK(GetGameScreen().bStartWindowed);
    CHECK(GetGameScreen().colorBits == 16);                 // no mode yet

    screen.Start();
    GameScreen now = GetGameScreen();
    CHECK(now.bStarted);
    CHECK_FALSE(now.bInFrame);
    CHECK(now.bWindowed);
    CHECK((now.width == 800 && now.height == 600));
    CHECK((now.fullscreenWidth == 1024 && now.fullscreenHeight == 768));
    CHECK(now.format == TextureFormat::X8R8G8B8);
    CHECK(now.colorBits == 32);
    CHECK(now.largestTexture == 256);
    CHECK(now.adapter == 1);
    CHECK((now.monitor.left == -1280 && now.monitor.top == 10 && now.monitor.right == 0 && now.monitor.bottom == 1034));

    g_DX9Settings.m_iMaxTextureSize = 2;
    CHECK(ResizeScreen(false, 1280, 1024, 85));
    now = GetGameScreen();
    CHECK_FALSE(now.bWindowed);
    CHECK(now.bStartWindowed);
    CHECK((now.width == 1280 && now.height == 1024));
    CHECK(now.largestTexture == 1024);
    screen.fake.m_resets = { D3DERR_DEVICELOST };
    CHECK_FALSE(ResizeScreen(true));

    CHECK(GetScreen()->BeginFrame());
    CHECK(GetGameScreen().bInFrame);
    screen.fake.m_calls.failures["EndScene"] = D3DERR_DEVICELOST;
    CHECK_FALSE(GetScreen()->EndFrame());
    CHECK(GetGameScreen().bInFrame);
    screen.fake.m_calls.failures.clear();
    CHECK(GetScreen()->EndFrame());
    CHECK_FALSE(GetGameScreen().bInFrame);

    for (const D3DFORMAT format : { D3DFMT_A8R8G8B8, D3DFMT_A8B8G8R8, D3DFMT_X8B8G8R8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5 }) {
        CAPTURE(format);
        screen.pdev->GetCurrentMode()->mode.Format = format;
        CHECK(GetGameScreen().colorBits == (format == D3DFMT_R5G6B5 || format == D3DFMT_X1R5G5B5 ? 16 : 32));
    }

    GetScreen()->Stop();
    CHECK_FALSE(GetGameScreen().bStarted);
}

TEST_CASE("screen: the settings for the start and for a change, each from its own place")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "settings");
    screen.params.iAdapterID = 3;
    screen.params.bWaitForVSync = true;
    screen.params.sFullScreenMode.d3dMultiSampleSetting = D3DMULTISAMPLE_4_SAMPLES;
    SetStartTextures(3, true);
    CHECK(screen.params.maxTextureSize == CD3DDevice9::eMTS_2048);
    g_DX9Settings.m_refreshrate = 75;
    g_DX9Settings.m_dwAA = 2;
    g_DX9Settings.m_iMaxTextureSize = 1;

    ScreenSettings start = GetStartSettings();
    CHECK((start.width == 800 && start.height == 600 && start.bWindowed && start.smoothing == 0));
    screen.params.bRunWindowed = false;
    start = GetStartSettings();
    CHECK((start.width == 1024 && start.height == 768 && !start.bWindowed && start.smoothing == 4));
    CHECK((start.adapter == 3 && start.refreshRate == 75 && start.bVSync && start.largestTexture == 2048 && start.bSmallVersions));

    const ScreenSettings change = GetResizeSettings(true, 900, 700, 60);
    CHECK((change.width == 900 && change.height == 700 && change.bWindowed && change.smoothing == 2));
    CHECK((change.adapter == 3 && change.refreshRate == 60 && !change.bVSync && change.largestTexture == 512 && !change.bSmallVersions));

    std::vector<ScreenMode> sizes(2);
    sizes[0].width = 800;
    sizes[0].height = 600;
    sizes[0].refreshRate = 60;
    sizes[1].width = 1920;
    sizes[1].height = 1080;
    sizes[1].refreshRate = 144;
    SetScreenSizes(sizes);
    const std::unique_ptr<CD3DDevice9::SD3DVideoResolution[]> made(screen.params.pFullScreenResArray);
    CHECK(screen.params.iNumRes == 2);
    const std::vector<ScreenMode> kept = GetScreenSizes();
    REQUIRE(kept.size() == 2);
    CHECK((kept[0].width == 800 && kept[0].height == 600 && kept[0].refreshRate == 60));
    CHECK((kept[1].width == 1920 && kept[1].height == 1080 && kept[1].refreshRate == 144));
    SetScreenSizes({});
    delete[] screen.params.pFullScreenResArray;
    CHECK(GetScreenSizes().empty());
}

TEST_CASE("screen: the black screen, the card's textures and the counts, through the doorway")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "answers");
    screen.d3d.m_cards[0].refusedFormats = { D3DFMT_A4R4G4B4 };
    screen.Start();
    ScreenBackend* pscreen = GetScreen();
    std::vector<std::string>& calls = screen.fake.m_calls.calls;

    calls.clear();
    screen.pdev->ClearScreen();
    const std::vector<std::string> before = calls;
    calls.clear();
    ClearScreen();
    // the same clear, but over the whole screen: before it the drawing area can still be the small one of the last draw
    REQUIRE(before.size() == 1);
    REQUIRE(calls.size() >= 2);
    CHECK(calls.size() <= 3);
    CHECK(calls[calls.size() - 2].find("SetViewport") != std::string::npos);
    CHECK(calls.back() == before.back());

    screen.poutput->lines.clear();
    CHECK(pscreen->HasTextureFormat(TextureFormat::A1R5G5B5));
    CHECK(screen.poutput->lines.empty());                   // it was asked at the start
    CHECK(pscreen->HasTextureFormat(TextureFormat::A8R8G8B8));
    CHECK_FALSE(pscreen->HasTextureFormat(TextureFormat::A4R4G4B4));
    CHECK(screen.poutput->lines.size() == 2);

    FrameCounts counts;
    pscreen->GetFrameCounts(counts, true);
    screen.DrawFrameVertices();
    screen.DrawFrameVertices();
    for (const bool bStartOver : { false, true }) {
        pscreen->GetFrameCounts(counts, bStartOver);
        CHECK(counts.draws == 2);
        CHECK(counts.shapes == 4);
    }
    pscreen->GetFrameCounts(counts, false);
    CHECK((counts.draws == 0 && counts.shapes == 0 && counts.settings == 0 && counts.textures == 0 && counts.shaders == 0));
    int number = 1;
    for (const auto stat : { CD3DDevice9::eD9S_NumDrawPrims, CD3DDevice9::eD9S_NumPrimsRendered, CD3DDevice9::eD9S_NumStateChanges,
            CD3DDevice9::eD9S_NumTextureChanges, CD3DDevice9::eD9S_NumShaderChanges })
        screen.pdev->m_pPerformanceCounters[stat] = number++;
    pscreen->GetFrameCounts(counts, true);
    CHECK((counts.draws == 1 && counts.shapes == 2 && counts.settings == 3 && counts.textures == 4 && counts.shaders == 5));
}

TEST_CASE("screen: the start writes to the log it is given, after what is in it")
{
    ClearedMemory cleared;
    Screen screen(std::make_shared<MemoryLog>(), "log");
    const std::string strLog = BesideProgram("screencalls.log"), strOwn = BesideProgram("DeviceCreation.log");
    DeleteFileA(strOwn.c_str());
    {
        CLogFile log("screencalls.log");
        CHECK(GetScreen()->Start(c_hwnd, GetStartSettings(), &log));
        log.OutputString("and on\n");
    }
    CHECK(GetFileAttributesA(strOwn.c_str()) == INVALID_FILE_ATTRIBUTES);
    std::vector<std::string> lines = ReadLogLines(strLog);
    DeleteFileA(strLog.c_str());
    lines.erase(lines.begin());                             // the time
    std::string str;
    for (const std::string& strLine : lines) {
        if (strLine.find("SW Rasterizer") == std::string::npos)     // it depends on the PC
            str += strLine + "/";
    }
    CHECK(str == "/CD3DDevice9 initialised./Direct3DCreate9 succeeded./Pure HWVP device created./wasit wiDevice supports A1R5G5B5 format./and on//Log closed./");
}

TEST_SUITE_END();
