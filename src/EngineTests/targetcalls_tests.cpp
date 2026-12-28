// The Direct3D calls the engine makes to draw on something else than the screen, to keep drawing inside an area, and to clear and
// fill, against a log of the same work done by the code before it moved into BackendDX9 (logs/targetcalls*.txt, recorded at da4161b0).
// A pretend device takes the calls.
//
// At every draw the log also has all settings at that moment: the target, the depth buffer, the drawing area, the cut-off, the
// textures, the matrices, and every state by a short name that stands for all of them ("with states=...").
//
// Everything is done with smoothing off and again with it on (4x), when the targets need a depth buffer of their own.
//
// If a change here is meant to change the calls: see meshcalls_tests.cpp.
#include <BackendDX9.h>
#include <D3DDevice9.h>
#include <DrawBatch.h>
#include <VBIBManager.h>
#include <VRAMManager.h>
#include <VertexGenerator.h>
#include <base.h>
#include <camera.h>
#include <context.h>
#include <enginep.h>
#include <image.h>
#include <pane.h>
#include <paneimage.h>
#include <surface.h>
#include "calllog.h"
#include "clearmemory.h"
#include "enginedevice.h"
#include "fakedevice9.h"
#include "surfaceengine.h"
#include "doctest/doctest.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {
    const int c_width = 800, c_height = 600;

    // Remembers where it draws, and with a new target draws on all of it, as Direct3D does
    class AreaDevice : public FakeDevice9 {
    public:
        D3DVIEWPORT9 viewport;
        RECT         cutOff;

        AreaDevice(bool bSmoothed)
        {
            const D3DMULTISAMPLE_TYPE smoothing = bSmoothed ? D3DMULTISAMPLE_4_SAMPLES : D3DMULTISAMPLE_NONE;
            m_ptarget = m_pbackBuffer = Keep(new FakeSurface9(m_calls, this, c_width, c_height, D3DFMT_X8R8G8B8, smoothing, nullptr));
            m_pdepth = Keep(new FakeSurface9(m_calls, this, c_width, c_height, D3DFMT_D24X8, smoothing, nullptr));
            UseWholeTarget();
        }

        D3DSURFACE_DESC GetTargetDesc() { return static_cast<FakeSurface9*>(m_ptarget)->m_desc; }
        bool IsArea(DWORD x, DWORD y, DWORD width, DWORD height)
        {
            return viewport.X == x && viewport.Y == y && viewport.Width == width && viewport.Height == height;
        }

        STDMETHOD(SetRenderTarget)(DWORD index, IDirect3DSurface9* p)
        {
            if (!p)
                return D3DERR_INVALIDCALL;      // for the first target
            const HRESULT hr = FakeDevice9::SetRenderTarget(index, p);
            if (SUCCEEDED(hr))
                UseWholeTarget();
            return hr;
        }
        STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* p)
        {
            const HRESULT hr = FakeDevice9::SetViewport(p);
            if (SUCCEEDED(hr))
                viewport = *p;
            return hr;
        }
        STDMETHOD(GetViewport)(D3DVIEWPORT9* p)
        {
            const HRESULT hr = FakeDevice9::GetViewport(p);
            *p = viewport;
            return hr;
        }
        STDMETHOD(SetScissorRect)(CONST RECT* p)
        {
            const HRESULT hr = FakeDevice9::SetScissorRect(p);
            if (SUCCEEDED(hr))
                cutOff = *p;
            return hr;
        }

    private:
        void UseWholeTarget()
        {
            const D3DSURFACE_DESC desc = GetTargetDesc();
            viewport = { 0, 0, desc.Width, desc.Height, 0, 1 };
            cutOff = { 0, 0, (LONG)desc.Width, (LONG)desc.Height };
        }
    };

    // The engine with a pretend device, and a log of the calls that reach it
    class Work {
    public:
        std::shared_ptr<MemoryLog>  poutput;
        AreaDevice                  fake;
        DeviceLog                   log;
        TRef<SurfaceEngine>         pengine = new SurfaceEngine();
        TRef<Surface>               ppicture;
        IDirect3DDevice9*           pdevice;
        std::vector<TEXHANDLE>      targets;

        Work(const std::shared_ptr<MemoryLog>& poutputArg, bool bSmoothed) : poutput(poutputArg), fake(bSmoothed), log(poutput, 1)
        {
            D3DPRESENT_PARAMETERS params = FakeDevice9::GetParameters();
            params.BackBufferWidth = c_width;
            params.BackBufferHeight = c_height;
            params.MultiSampleType = bSmoothed ? D3DMULTISAMPLE_4_SAMPLES : D3DMULTISAMPLE_NONE;
            pdevice = log.Wrap(&fake, params);
            UseEngineDevice(pdevice, true);
            StartEngineDrawing(bSmoothed);
            CVBIBManager::Get()->Shutdown();        // whatever another test left
            CVRAMManager::Get()->Initialise();
            CVBIBManager::Get()->Initialise();
            CVertexGenerator::Get()->Initialise();
            ppicture = pengine->CreateSurface(WinPoint(16, 8), SurfaceType2D(), nullptr);
        }
        ~Work()
        {
            ppicture = nullptr;
            CVBIBManager::Get()->Shutdown();
            CVRAMManager::Get()->Shutdown();
            for (TEXHANDLE htarget : targets)
                CVRAMManager::Get()->ReleaseHandle(htarget);
            UseEngineDevice(nullptr, false);
        }

        void Say(const std::string& str) { poutput->Write("-- " + str); }

        TEXHANDLE MakeTarget(int width, int height)
        {
            const TEXHANDLE htarget = CVRAMManager::Get()->AllocateHandle();
            REQUIRE(CVRAMManager::Get()->CreateRenderTarget(htarget, width, height) == S_OK);
            targets.push_back(htarget);
            return htarget;
        }
        // Each draw writes all settings to the log
        void Draw() { CD3DDevice9::Get()->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1); }
        HRESULT Push(TEXHANDLE htarget)
        {
            const HRESULT hr = CVRAMManager::Get()->PushRenderTarget(htarget);
            Say("pushed: " + std::to_string(hr));
            Draw();
            return hr;
        }
        void Pop()
        {
            const HRESULT hr = CVRAMManager::Get()->PopRenderTarget();
            Say("popped: " + std::to_string(hr));
            Draw();
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // Targets by themselves
    //
    //////////////////////////////////////////////////////////////////////////////

    void UseTheManager(Work& work)
    {
        CVRAMManager* pmanager = CVRAMManager::Get();
        const TEXHANDLE hfirst = work.MakeTarget(200, 100), hsecond = work.MakeTarget(64, 128), hthird = work.MakeTarget(33, 7);

        work.Say("one");
        CHECK(work.Push(hfirst) == S_OK);
        CHECK(work.fake.IsArea(0, 0, 200, 100));
        work.Pop();
        CHECK(work.fake.IsArea(0, 0, c_width, c_height));

        work.Say("inside each other, and one twice");
        work.Push(hfirst);
        work.Push(hsecond);
        work.Push(hthird);
        work.Push(hsecond);
        for (int i = 0; i < 4; ++i)
            work.Pop();
        CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);

        work.Say("with a drawing area and a cut-off of before");
        const D3DVIEWPORT9 part = { 10, 20, 30, 40, 0.25f, 0.5f };
        const RECT cutOff = { 1, 2, 300, 400 };
        CD3DDevice9::Get()->SetViewport(&part);
        CD3DDevice9::Get()->SetScissorRect(&cutOff);
        CD3DDevice9::Get()->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
        work.Draw();
        work.Push(hfirst);
        CD3DDevice9::Get()->SetViewport(&part);
        work.Push(hsecond);
        work.Pop();
        work.Pop();
        CD3DDevice9::Get()->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

        work.Say("fills, of the target in use and of another");
        work.Push(hfirst);
        pmanager->FillRenderTarget(hfirst, { 1, 2, 30, 40 }, 0);
        pmanager->FillRenderTarget(hsecond, { 0, 0, 64, 128 }, 0x80FF0000);
        work.Pop();

        work.Say("the screen changes size");
        for (int i = 0; i < 2; ++i) {
            pmanager->EvictDefaultPoolResources();
            work.Push(hfirst);
            work.Push(hthird);
            work.Pop();
            work.Pop();
        }
        work.Say("and while one is drawn on");
        work.Push(hfirst);
        pmanager->EvictDefaultPoolResources();
        work.Draw();
        work.Say("and while one is drawn on inside another: only the inner one is taken off");
        work.Push(hfirst);
        work.Push(hsecond);
        pmanager->EvictDefaultPoolResources();
        work.Draw();
        work.Pop();

        for (const char* szMethod : { "GetRenderTarget", "GetSurfaceLevel", "SetRenderTarget", "SetDepthStencilSurface", "SetViewport", "Clear" }) {
            work.Say(std::string("fails: ") + szMethod);
            work.fake.m_calls.failures[szMethod] = D3DERR_INVALIDCALL;
            work.Push(hfirst);
            work.fake.m_calls.failures.clear();
            if (szMethod != std::string("GetRenderTarget")) {
                work.Say("and the next, inside it");
                work.Push(hsecond);
                work.Pop();
                work.Pop();
            }
            CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);
        }
        work.Say("fails on the way back");
        IDirect3DSurface9* pscreen;
        REQUIRE(work.pdevice->GetRenderTarget(0, &pscreen) == S_OK);
        for (const char* szMethod : { "SetDepthStencilSurface", "SetViewport", "SetRenderTarget" }) {
            work.Push(hfirst);
            work.fake.m_calls.failures[szMethod] = D3DERR_INVALIDCALL;
            work.Pop();
            work.fake.m_calls.failures.clear();
        }
        work.pdevice->SetRenderTarget(0, pscreen);      // it was never put back
        pscreen->Release();
        CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);

        work.Say("released while it is drawn on");
        work.Push(hfirst);
        work.Push(hthird);
        CHECK(pmanager->ReleaseHandle(hthird));
        work.Pop();
        work.Pop();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // As the game draws a frame
    //
    //////////////////////////////////////////////////////////////////////////////

    class PainterPane : public Pane {
    public:
        std::function<void(Surface*)> paint;

        PainterPane(const WinPoint& size, const std::function<void(Surface*)>& paintArg) : Pane(nullptr, size), paint(paintArg) {}
        void Paint(Surface* psurface) { paint(psurface); }
        void UpdateLayout() {}
    };

    TRef<Camera> MakeCamera()
    {
        TRef<Camera> pcamera = new Camera();
        pcamera->SetZClip(1, 1000);
        pcamera->SetPerspective(2);
        pcamera->SetPosition(Vector(0, 0, 10));
        return pcamera;
    }

    void DrawTriangle(Context* pcontext)
    {
        const VertexL corners[3] = {
            VertexL(0, 0, 0, 1, 0.5f, 0, 1, 0, 0), VertexL(5, 0, 0, 0, 1, 0, 1, 1, 0), VertexL(0, 5, 0, 0, 0, 1, 1, 0, 1)
        };
        const MeshIndex order[3] = { 0, 1, 2 };
        pcontext->DrawTriangles(corners, 3, order, 3);
    }

    void DrawView(Context* pcontext, bool bDepth, const std::function<void()>& inside = nullptr)
    {
        pcontext->Begin3DLayer(MakeCamera(), bDepth);
        DrawTriangle(pcontext);
        if (inside)
            inside();
        DrawTriangle(pcontext);
        pcontext->End3DLayer();
    }

    void DrawFlat(Work& work, Context* pcontext)
    {
        pcontext->FillRect(Rect(2, 3, 40, 50), Color(1, 0.5f, 0.25f));
        pcontext->DrawImage3D(work.ppicture, Color(1, 1, 1));
        DrawTriangle(pcontext);
    }

    void DrawOnPane(Work& work, Surface* psurface)
    {
        psurface->FillRect(WinRect(1, 1, 20, 10), Color(1, 0, 0));
        psurface->FillRect(WinRect(3, 3, 9, 9), Color(0, 0, 0));        // black: a clear of the target
        psurface->BitBlt(WinPoint(5, 4), work.ppicture);
    }

    // On the inside of an area, and of one inside that. All around it, the one of before is back
    void DrawCutOff(Work& work, Context* pcontext, const std::function<void()>& inside)
    {
        pcontext->BeginScissor(Rect(50, 60, 450, 360));
        DrawFlat(work, pcontext);
        pcontext->BeginScissor(Rect(-20, 100, 300, 1000));
        inside();
        pcontext->BeginScissor(Rect(500, 500, 510, 510));               // nothing left
        DrawFlat(work, pcontext);
        pcontext->EndScissor();
        DrawFlat(work, pcontext);
        pcontext->EndScissor();
        DrawFlat(work, pcontext);
        pcontext->EndScissor();
        DrawFlat(work, pcontext);
    }

    // A frame on the screen, of which a part is cut off by Clip
    void DrawFrame(Work& work, Surface* pscreen, const std::function<void(Context*)>& draw)
    {
        CD3DDevice9::Get()->ClearScreen();
        CD3DDevice9::Get()->BeginScene();
        TRef<Context> pcontext = pscreen->GetContext();
        REQUIRE(pcontext);
        pcontext->Clip(Rect(0, 0, c_width, c_height));
        pcontext->SetBlendMode(BlendModeSourceAlpha);
        draw(pcontext);
        pscreen->ReleaseContext(pcontext);
        CD3DDevice9::Get()->EndScene();
        work.Draw();
    }

    void DrawFrames(Work& work)
    {
        TRef<Surface> pscreen = work.pengine->CreateDummySurface(WinPoint(c_width, c_height), nullptr);

        work.Say("a view with depth in a part of the screen, and one without");
        DrawFrame(work, pscreen, [&](Context* pcontext) {
            DrawFlat(work, pcontext);
            pcontext->PushState();
            pcontext->Clip(Rect(100, 50, 500, 450));
            DrawView(pcontext, true);
            CHECK(work.fake.IsArea(100, 150, 400, 400));
            pcontext->PushState();
            pcontext->Clip(Rect(-50, 200, 300, 900));
            DrawView(pcontext, false);
            pcontext->PopState();
            DrawFlat(work, pcontext);
            pcontext->PopState();
            DrawFlat(work, pcontext);
        });

        work.Say("cut-offs inside each other");
        DrawFrame(work, pscreen, [&](Context* pcontext) {
            DrawCutOff(work, pcontext, [&] { DrawView(pcontext, true); });
        });

        // Panes that draw with a surface, some past its edges, and one that draws a view with a context of its own
        int paints = 0;
        std::function<void(Surface*)> plain = [&](Surface* psurface) { ++paints; DrawOnPane(work, psurface); };
        TRef<PainterPane> proot = new PainterPane(WinPoint(200, 120), plain);
        TRef<PainterPane> pmiddle = new PainterPane(WinPoint(100, 80), plain);
        TRef<PainterPane> pinner = new PainterPane(WinPoint(60, 200), plain);
        TRef<PainterPane> pleft = new PainterPane(WinPoint(50, 50), plain);
        TRef<PainterPane> poutside = new PainterPane(WinPoint(20, 20), plain);
        TRef<PainterPane> pempty = new PainterPane(WinPoint(0, 10), plain);
        TRef<PainterPane> phidden = new PainterPane(WinPoint(20, 20), plain);

        // A target inside the target: a pane image drawn by a pane
        TRef<PainterPane> plittle = new PainterPane(WinPoint(40, 30), [&](Surface* psurface) {
            ++paints;
            CHECK(work.fake.GetTargetDesc().Width == 40);
            CHECK(work.fake.IsArea(0, 0, 40, 30));
            DrawOnPane(work, psurface);
        });
        TRef<Image> plittleImage = CreatePaneImage(work.pengine, false, plittle);

        TRef<PainterPane> pview = new PainterPane(WinPoint(90, 70), [&](Surface* psurface) {
            ++paints;
            CHECK(work.fake.GetTargetDesc().Width == 200);
            TRef<Context> pcontext = psurface->GetContext();
            pcontext->Clip(Rect(10, 5, 80, 60));
            DrawView(pcontext, true);
            DrawCutOff(work, pcontext, [&] { DrawView(pcontext, true); });
            plittleImage->Update();
            pcontext->BeginScissor(Rect(15, 10, 60, 50));
            plittleImage->Render(pcontext);
            DrawFlat(work, pcontext);
            pcontext->EndScissor();
            psurface->ReleaseContext(pcontext);
            DrawOnPane(work, psurface);
        });

        pmiddle->InsertAtBottom(pinner);
        for (Pane* ppane : { (Pane*)pmiddle, (Pane*)pleft, (Pane*)poutside, (Pane*)pempty, (Pane*)phidden, (Pane*)pview })
            proot->InsertAtBottom(ppane);
        pmiddle->SetOffset(WinPoint(30, 20));
        pinner->SetOffset(WinPoint(10, 15));
        pleft->SetOffset(WinPoint(-10, -20));
        poutside->SetOffset(WinPoint(250, 10));
        pempty->SetOffset(WinPoint(5, 5));
        phidden->SetHidden(true);
        pview->SetOffset(WinPoint(100, 40));
        TRef<Image> pimage = CreatePaneImage(work.pengine, false, proot);
        TRef<Image> pnothing = CreatePaneImage(work.pengine, false, new PainterPane(WinPoint(0, 0), plain));

        work.Say("panes on a target");
        DrawFrame(work, pscreen, [&](Context* pcontext) {
            DrawFlat(work, pcontext);
            pimage->Update();
            pimage->Render(pcontext);
            CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);
            DrawFlat(work, pcontext);
            pnothing->Update();
            pnothing->Render(pcontext);
            DrawFlat(work, pcontext);
        });
        CHECK(paints > 0);

        work.Say("the same inside a cut-off inside a view of a part of the screen, then once more after the screen changed");
        for (int i = 0; i < 2; ++i) {
            paints = 0;
            DrawFrame(work, pscreen, [&](Context* pcontext) {
                pcontext->PushState();
                pcontext->Clip(Rect(100, 50, 500, 450));
                DrawCutOff(work, pcontext, [&] {
                    pcontext->Translate(Point(70, 90));
                    pimage->Render(pcontext);
                    DrawView(pcontext, true, [&] {
                        pimage->Render(pcontext);
                        CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);
                        CHECK(work.fake.IsArea(100, 150, 400, 400));
                    });
                });
                pcontext->PopState();
                DrawFlat(work, pcontext);
            });
            CHECK(paints >= 8);
            CVRAMManager::Get()->EvictDefaultPoolResources();
            CVBIBManager::Get()->EvictDefaultPoolResources();
        }
    }

    void CompareCalls(const char* szName, bool bSmoothed, bool bWait)
    {
        struct Batch {
            Batch(bool bOn) { DrawBatch::SetOn(bOn); }
            ~Batch() { DrawBatch::SetOn(true); }
        } batch(bWait);
        // Device3D and the rasterizer have a few members that nobody fills in at first, such as whether light comes from both sides
        // and the view matrix. With whatever was in the memory, two runs would differ.
        ClearedMemory cleared;
        const std::shared_ptr<MemoryLog> poutput = std::make_shared<MemoryLog>();
        try {
            Work work(poutput, bSmoothed);
            UseTheManager(work);
            DrawFrames(work);
            work.Say("the game ends while a target is drawn on");
            work.Push(work.MakeTarget(50, 60));
        } catch (...) {
            SaveLogLines(szName, poutput->lines);           // shows how far it came
            throw;
        }
        CheckAgainstLog(szName, poutput->lines);
    }
}

TEST_SUITE_BEGIN("Target calls");

TEST_CASE("targets: the calls and settings are those of the code before it moved")
{
    CompareCalls("targetcalls", false, false);
}

TEST_CASE("targets: the calls and settings are those of the code before it moved, with smoothing")
{
    CompareCalls("targetcalls-smoothed", true, false);
}

TEST_CASE("targets: with areas and pictures that wait to be drawn together, the calls and settings are those of when that was made")
{
    CompareCalls("targetcalls-waiting", false, true);
}

TEST_CASE("targets: with areas and pictures that wait to be drawn together, the calls and settings are those of when that was made, with smoothing")
{
    CompareCalls("targetcalls-waiting-smoothed", true, true);
}

TEST_CASE("targets: the doorway says whether there is something to take off")
{
    ClearedMemory cleared;
    Work work(std::make_shared<MemoryLog>(), true);
    BackendDX9* pbackend = BackendDX9::Get();
    const TEXHANDLE htarget = work.MakeTarget(40, 30);

    const size_t cCalls = work.fake.m_calls.calls.size();
    pbackend->PopTarget();                                      // nothing was pushed
    CHECK(FAILED(CVRAMManager::Get()->PopRenderTarget()));
    CHECK(work.fake.m_calls.calls.size() == cCalls);

    work.fake.m_calls.failures["GetRenderTarget"] = D3DERR_INVALIDCALL;
    CHECK_FALSE(pbackend->PushTarget(htarget));
    work.fake.m_calls.failures = { { "SetRenderTarget", D3DERR_INVALIDCALL } };
    CHECK(pbackend->PushTarget(htarget));                       // its depth buffer has to go again
    work.fake.m_calls.failures.clear();
    pbackend->PopTarget();

    CHECK(pbackend->PushTarget(htarget));
    CHECK(work.fake.IsArea(0, 0, 40, 30));
    pbackend->PopTarget();
    CHECK(work.fake.m_ptarget == work.fake.m_pbackBuffer);
}

TEST_CASE("targets: what waits is drawn before somebody else gets its corners' space, so the handle says where the new ones are")
{
    ClearedMemory cleared;
    Work work(std::make_shared<MemoryLog>(), false);
    CVBIBManager::SVBIBHandle* const phandle = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(CVertexGenerator::ePDBT_UIFontVB);
    const auto fill = [&](DWORD count) {
        void* p = nullptr;
        REQUIRE(CVBIBManager::Get()->LockDynamicVertexBuffer(phandle, count, &p));
        memset(p, 0, count * sizeof(BatchCorner));
        CVBIBManager::Get()->UnlockDynamicVertexBuffer(phandle);
    };
    fill(30);

    BatchState state = {};
    state.texture = INVALID_TEX_HANDLE;
    state.width = state.height = 100;
    memset(DrawBatch::Get().Open(6), 0, 6 * sizeof(BatchCorner));
    DrawBatch::Get().Close(state, nullptr, 6, { 0, 0, 1, 1 });

    const size_t cLines = work.poutput->lines.size();
    fill(3);
    CHECK(phandle->dwFirstElementOffset == 36);
    CVBIBManager::Get()->SetVertexStream(phandle);
    CHECK(phandle->dwFirstElementOffset == 36);
    CD3DDevice9::Get()->DrawPrimitive(D3DPT_TRIANGLELIST, phandle->dwFirstElementOffset, 1);

    std::vector<std::string> draws;
    for (size_t i = cLines; i < work.poutput->lines.size(); ++i) {
        const size_t at = work.poutput->lines[i].find("DrawPrimitive(");
        if (at != std::string::npos)
            draws.push_back(work.poutput->lines[i].substr(at));
    }
    REQUIRE(draws.size() == 2);
    CHECK(draws[0] == "DrawPrimitive(TRIANGLELIST, primitives=2, start=30) -> S_OK");
    CHECK(draws[1] == "DrawPrimitive(TRIANGLELIST, primitives=1, start=36) -> S_OK");
}

TEST_CASE("targets: areas, pictures and text are left out while the device can't make their corners")
{
    for (const bool bWait : { false, true }) {
        CAPTURE(bWait);
        DrawBatch::SetOn(bWait);
        ClearedMemory cleared;
        Work work(std::make_shared<MemoryLog>(), false);
        TRef<Surface> pscreen = work.pengine->CreateDummySurface(WinPoint(c_width, c_height), nullptr);
        TRef<IEngineFont> pfont = CreateEngineFont("Verdana", 12, 0, false, false, false);
        const auto countDraws = [&] {
            const size_t cBefore = work.fake.m_calls.calls.size();
            int paints = 0;
            TRef<Pane> ppane = new PainterPane(WinPoint(64, 32), [&](Surface* psurface) { ++paints; DrawOnPane(work, psurface); });
            TRef<Image> pimage = CreatePaneImage(work.pengine, false, ppane);
            DrawFrame(work, pscreen, [&](Context* pcontext) {
                pcontext->FillRect(Rect(2, 3, 40, 50), Color(1, 0.5f, 0.25f));
                pcontext->DrawImage3D(work.ppicture, Color(1, 1, 1));
                pcontext->DrawString(pfont, Color(1, 1, 1), Point(5, 5), "text");
                pimage->Update();
                pimage->Render(pcontext);
            });
            CHECK(paints == 1);
            int cDraws = -1;                                    // DrawFrame ends with one of its own
            for (size_t i = cBefore; i < work.fake.m_calls.calls.size(); ++i)
                cDraws += work.fake.m_calls.calls[i].find("DrawPrimitive ") == 0;
            return cDraws;
        };

        const int cDraws = countDraws();
        CHECK(cDraws >= 5);
        CVBIBManager::Get()->EvictDefaultPoolResources();
        work.fake.m_calls.failures["CreateVertexBuffer"] = D3DERR_DEVICELOST;
        CHECK(countDraws() == 0);
        work.fake.m_calls.failures.clear();
        CHECK(countDraws() == cDraws);
    }
    DrawBatch::SetOn(true);
}

TEST_CASE("targets: the drawing area, the cut-off and clears of the doorway")
{
    ClearedMemory cleared;
    Work work(std::make_shared<MemoryLog>(), false);
    BackendDX9* pbackend = BackendDX9::Get();

    const DrawingArea area = { 3, 4, 50, 60, 0.25f, 0.75f };
    pbackend->SetDrawingArea(area);
    CHECK(work.fake.IsArea(3, 4, 50, 60));
    CHECK(work.fake.viewport.MinZ == 0.25f);
    CHECK(work.fake.viewport.MaxZ == 0.75f);
    const DrawingArea now = pbackend->GetDrawingArea();
    CHECK((now.x == 3 && now.y == 4 && now.width == 50 && now.height == 60));
    CHECK((now.nearest == 0.25f && now.farthest == 0.75f));

    DWORD on = 7;
    const PixelRect cutOff = { 5, 6, 70, 80 };
    pbackend->SetCutOff(&cutOff);
    CD3DDevice9::Get()->GetRenderState(D3DRS_SCISSORTESTENABLE, &on);
    CHECK(on == TRUE);
    CHECK((work.fake.cutOff.left == 5 && work.fake.cutOff.top == 6 && work.fake.cutOff.right == 70 && work.fake.cutOff.bottom == 80));
    pbackend->SetCutOff(nullptr);
    CD3DDevice9::Get()->GetRenderState(D3DRS_SCISSORTESTENABLE, &on);
    CHECK(on == FALSE);

    const auto clear = [&](uint32_t what, const PixelRect* parea) {
        pbackend->Clear(what, parea, 0x80102030, 0.5f);
        for (size_t i = work.poutput->lines.size(); i-- > 0; ) {        // a line with the target comes after it
            if (work.poutput->lines[i].find(".Clear(") != std::string::npos)
                return work.poutput->lines[i];
        }
        return std::string();
    };
    CHECK(clear(ClearColor, &cutOff) == "device1.Clear((5,6,70,80), flags=0x1, 0x80102030, z=0.5, stencil=0) -> S_OK");
    CHECK(clear(ClearDepth, &cutOff) == "device1.Clear((5,6,70,80), flags=0x2, 0x80102030, z=0.5, stencil=0) -> S_OK");
    CHECK(clear(ClearColor | ClearDepth, nullptr) == "device1.Clear(all, flags=0x3, 0x80102030, z=0.5, stencil=0) -> S_OK");
}

TEST_SUITE_END();
