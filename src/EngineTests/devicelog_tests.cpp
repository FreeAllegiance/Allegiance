// The stand-in for the Direct3D 9 device that logs every call (src/engine/LoggingDevice9.cpp, the launch option -d3dlog).
// A pretend device behind it shows what arrives there. No graphics card is used.
#include <LoggingDevice9.h>
#include <D3DDevice9.h>
#include <d3dx9.h>
#include "fakedevice9.h"
#include "doctest/doctest.h"

#include <stdio.h>

#include <algorithm>
#include <functional>

namespace {
    typedef std::vector<std::string> Lines;

    class MemoryLog : public DeviceLogOutput {
    public:
        Lines lines;
        void Write(const std::string& strLine) { lines.push_back(strLine); }
    };

    // A pretend device, and what the game would use: with a log the stand-in, without it the device itself
    struct Setup {
        std::shared_ptr<MemoryLog>  poutput = std::make_shared<MemoryLog>();
        FakeDevice9                 fake;
        std::unique_ptr<DeviceLog>  plog;
        IDirect3DDevice9*           pdevice;

        Setup(bool bLog = true, unsigned int every = 1, BYTE unwritten = 0xCD) :
            fake(unwritten), pdevice(&fake)
        {
            if (bLog) {
                plog.reset(new DeviceLog(poutput, every));
                pdevice = plog->Wrap(&fake, FakeDevice9::GetParameters());
            }
        }

        int Count(const std::string& strPart) const
        {
            return (int)std::count_if(poutput->lines.begin(), poutput->lines.end(), [&](const std::string& str) { return str.find(strPart) != std::string::npos; });
        }
        bool Has(const std::string& strLine) const
        {
            return std::find(poutput->lines.begin(), poutput->lines.end(), strLine) != poutput->lines.end();
        }
        // The line below the last draw
        std::string LastWith() const
        {
            for (auto it = poutput->lines.rbegin(); it != poutput->lines.rend(); ++it) {
                if (it->compare(0, 7, "  with ") == 0)
                    return *it;
            }
            return "";
        }
        std::string LastWith(const char* szField) const
        {
            const std::string str = LastWith() + " ";
            const size_t start = str.find(std::string(" ") + szField + "=");
            return start == std::string::npos ? "" : str.substr(start + 1, str.find(' ', start + 1) - start - 1);
        }
    };

    //
    // Arguments. They are at the same place each time, so both devices must be given the same addresses.
    //

    BYTE g_in[65536];
    BYTE g_fresh[8192];
    IUnknown* g_pout;
    IUnknown* const c_pnotSet = (IUnknown*)0x0BAD0BAD;

    template<class T>
    const T* In() { return (const T*)g_in; }

    template<class T>
    T* Fresh() { return (T*)g_fresh; }

    template<class I>
    I** Out() { return (I**)&g_pout; }

    D3DPRESENT_PARAMETERS* Parameters()
    {
        static D3DPRESENT_PARAMETERS params;
        params = FakeDevice9::GetParameters();
        params.BackBufferWidth = 32;
        return &params;
    }

    // What the caller saw: the results, and what was written for it
    struct Trace {
        Lines lines;

        Trace() { Clean(); }

        void Clean()
        {
            memset(g_fresh, 0x77, sizeof(g_fresh));
            g_pout = c_pnotSet;
        }
        void Add(const std::string& strMethod, double result = 0)
        {
            unsigned int sum = 0;
            for (BYTE b : g_fresh)
                sum = sum * 31 + b;
            std::string str = strMethod + " " + std::to_string(result) + " " + std::to_string(sum);
            str += g_pout == c_pnotSet ? " untouched" : g_pout ? " object" : " null";
            if (g_pout != c_pnotSet && g_pout)
                str += " released to " + std::to_string(g_pout->Release());
            lines.push_back(str);
            Clean();
        }
    };

    struct Things {
        IDirect3DTexture9*      ptexture = nullptr;
        IDirect3DTexture9*      ptexture2 = nullptr;
        IDirect3DSurface9*      psurface = nullptr;     // of the first texture
        IDirect3DSurface9*      psurface2 = nullptr;
        IDirect3DVertexBuffer9* pvertices = nullptr;
        IDirect3DIndexBuffer9*  pindices = nullptr;
        IUnknown*               pother = nullptr;

        Things(IDirect3DDevice9* pdevice)
        {
            REQUIRE(pdevice->CreateTexture(16, 8, 2, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ptexture, nullptr) == S_OK);
            REQUIRE(pdevice->CreateTexture(16, 8, 2, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ptexture2, nullptr) == S_OK);
            REQUIRE(ptexture->GetSurfaceLevel(0, &psurface) == S_OK);
            REQUIRE(pdevice->CreateOffscreenPlainSurface(16, 8, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &psurface2, nullptr) == S_OK);
            REQUIRE(pdevice->CreateVertexBuffer(256, 0, D3DFVF_XYZ, D3DPOOL_MANAGED, &pvertices, nullptr) == S_OK);
            REQUIRE(pdevice->CreateIndexBuffer(128, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &pindices, nullptr) == S_OK);
            REQUIRE(pdevice->CreateVertexShader(nullptr, (IDirect3DVertexShader9**)&pother) == S_OK);
        }
        void Release()
        {
            for (IUnknown* p : { (IUnknown*)psurface, (IUnknown*)psurface2, (IUnknown*)ptexture, (IUnknown*)ptexture2, (IUnknown*)pvertices, (IUnknown*)pindices, pother })
                p->Release();
        }
    };

    // Every method of the device but those of IUnknown, each argument with a value of its own
    void CallWholeDevice(IDirect3DDevice9* pdevice, const Things& things, Trace& trace)
    {
        trace.Add("TestCooperativeLevel", pdevice->TestCooperativeLevel());
        trace.Add("GetAvailableTextureMem", pdevice->GetAvailableTextureMem());
        trace.Add("EvictManagedResources", pdevice->EvictManagedResources());
        trace.Add("GetDirect3D", pdevice->GetDirect3D(Fresh<IDirect3D9*>()));
        trace.Add("GetDeviceCaps", pdevice->GetDeviceCaps(Fresh<D3DCAPS9>()));
        trace.Add("GetDisplayMode", pdevice->GetDisplayMode(1, Fresh<D3DDISPLAYMODE>()));
        trace.Add("GetCreationParameters", pdevice->GetCreationParameters(Fresh<D3DDEVICE_CREATION_PARAMETERS>()));
        trace.Add("SetCursorProperties", pdevice->SetCursorProperties(1, 2, things.psurface));
        pdevice->SetCursorPosition(1, 2, 3); trace.Add("SetCursorPosition");
        trace.Add("ShowCursor", pdevice->ShowCursor(1));
        trace.Add("CreateAdditionalSwapChain", pdevice->CreateAdditionalSwapChain(Parameters(), Out<IDirect3DSwapChain9>()));
        trace.Add("GetSwapChain", pdevice->GetSwapChain(1, Out<IDirect3DSwapChain9>()));
        trace.Add("GetNumberOfSwapChains", pdevice->GetNumberOfSwapChains());
        trace.Add("Reset", pdevice->Reset(Parameters()));
        trace.Add("Present", pdevice->Present(In<RECT>(), In<RECT>(), (HWND)0x1234, In<RGNDATA>()));
        trace.Add("GetBackBuffer", pdevice->GetBackBuffer(1, 2, D3DBACKBUFFER_TYPE_MONO, Out<IDirect3DSurface9>()));
        trace.Add("GetRasterStatus", pdevice->GetRasterStatus(1, Fresh<D3DRASTER_STATUS>()));
        trace.Add("SetDialogBoxMode", pdevice->SetDialogBoxMode(1));
        pdevice->SetGammaRamp(1, 2, In<D3DGAMMARAMP>()); trace.Add("SetGammaRamp");
        pdevice->GetGammaRamp(1, Fresh<D3DGAMMARAMP>()); trace.Add("GetGammaRamp");
        trace.Add("CreateTexture", pdevice->CreateTexture(1, 2, 3, 4, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, Out<IDirect3DTexture9>(), Fresh<HANDLE>()));
        trace.Add("CreateVolumeTexture", pdevice->CreateVolumeTexture(1, 2, 3, 4, 5, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, Out<IDirect3DVolumeTexture9>(), Fresh<HANDLE>()));
        trace.Add("CreateCubeTexture", pdevice->CreateCubeTexture(1, 2, 3, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, Out<IDirect3DCubeTexture9>(), Fresh<HANDLE>()));
        trace.Add("CreateVertexBuffer", pdevice->CreateVertexBuffer(1, 2, 3, D3DPOOL_MANAGED, Out<IDirect3DVertexBuffer9>(), Fresh<HANDLE>()));
        trace.Add("CreateIndexBuffer", pdevice->CreateIndexBuffer(1, 2, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, Out<IDirect3DIndexBuffer9>(), Fresh<HANDLE>()));
        trace.Add("CreateRenderTarget", pdevice->CreateRenderTarget(1, 2, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_4_SAMPLES, 5, 6, Out<IDirect3DSurface9>(), Fresh<HANDLE>()));
        trace.Add("CreateDepthStencilSurface", pdevice->CreateDepthStencilSurface(1, 2, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_4_SAMPLES, 5, 6, Out<IDirect3DSurface9>(), Fresh<HANDLE>()));
        trace.Add("UpdateSurface", pdevice->UpdateSurface(things.psurface, In<RECT>(), things.psurface2, In<POINT>()));
        trace.Add("UpdateTexture", pdevice->UpdateTexture(things.ptexture, things.ptexture2));
        trace.Add("GetRenderTargetData", pdevice->GetRenderTargetData(things.psurface, things.psurface2));
        trace.Add("GetFrontBufferData", pdevice->GetFrontBufferData(1, things.psurface));
        trace.Add("StretchRect", pdevice->StretchRect(things.psurface, In<RECT>(), things.psurface2, In<RECT>(), (D3DTEXTUREFILTERTYPE)2));
        trace.Add("ColorFill", pdevice->ColorFill(things.psurface, In<RECT>(), 3));
        trace.Add("CreateOffscreenPlainSurface", pdevice->CreateOffscreenPlainSurface(1, 2, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, Out<IDirect3DSurface9>(), Fresh<HANDLE>()));
        trace.Add("SetRenderTarget", pdevice->SetRenderTarget(1, things.psurface));
        trace.Add("GetRenderTarget", pdevice->GetRenderTarget(1, Out<IDirect3DSurface9>()));
        trace.Add("SetDepthStencilSurface", pdevice->SetDepthStencilSurface(things.psurface));
        trace.Add("GetDepthStencilSurface", pdevice->GetDepthStencilSurface(Out<IDirect3DSurface9>()));
        trace.Add("BeginScene", pdevice->BeginScene());
        trace.Add("EndScene", pdevice->EndScene());
        trace.Add("Clear", pdevice->Clear(1, In<D3DRECT>(), 3, 4, 0.75f, 6));
        trace.Add("SetTransform", pdevice->SetTransform(D3DTS_WORLD, In<D3DMATRIX>()));
        trace.Add("GetTransform", pdevice->GetTransform(D3DTS_WORLD, Fresh<D3DMATRIX>()));
        trace.Add("MultiplyTransform", pdevice->MultiplyTransform(D3DTS_WORLD, In<D3DMATRIX>()));
        trace.Add("SetViewport", pdevice->SetViewport(In<D3DVIEWPORT9>()));
        trace.Add("GetViewport", pdevice->GetViewport(Fresh<D3DVIEWPORT9>()));
        trace.Add("SetMaterial", pdevice->SetMaterial(In<D3DMATERIAL9>()));
        trace.Add("GetMaterial", pdevice->GetMaterial(Fresh<D3DMATERIAL9>()));
        trace.Add("SetLight", pdevice->SetLight(1, In<D3DLIGHT9>()));
        trace.Add("GetLight", pdevice->GetLight(1, Fresh<D3DLIGHT9>()));
        trace.Add("LightEnable", pdevice->LightEnable(1, 2));
        trace.Add("GetLightEnable", pdevice->GetLightEnable(1, Fresh<BOOL>()));
        trace.Add("SetClipPlane", pdevice->SetClipPlane(1, In<float>()));
        trace.Add("GetClipPlane", pdevice->GetClipPlane(1, Fresh<float>()));
        trace.Add("SetRenderState", pdevice->SetRenderState(D3DRS_ZENABLE, 2));
        trace.Add("GetRenderState", pdevice->GetRenderState(D3DRS_ZENABLE, Fresh<DWORD>()));
        trace.Add("CreateStateBlock", pdevice->CreateStateBlock(D3DSBT_ALL, Out<IDirect3DStateBlock9>()));
        trace.Add("BeginStateBlock", pdevice->BeginStateBlock());
        trace.Add("EndStateBlock", pdevice->EndStateBlock(Out<IDirect3DStateBlock9>()));
        trace.Add("SetClipStatus", pdevice->SetClipStatus(In<D3DCLIPSTATUS9>()));
        trace.Add("GetClipStatus", pdevice->GetClipStatus(Fresh<D3DCLIPSTATUS9>()));
        trace.Add("GetTexture", pdevice->GetTexture(1, Out<IDirect3DBaseTexture9>()));
        trace.Add("SetTexture", pdevice->SetTexture(1, things.ptexture));
        trace.Add("GetTextureStageState", pdevice->GetTextureStageState(1, D3DTSS_COLOROP, Fresh<DWORD>()));
        trace.Add("SetTextureStageState", pdevice->SetTextureStageState(1, D3DTSS_COLOROP, 3));
        trace.Add("GetSamplerState", pdevice->GetSamplerState(1, D3DSAMP_MAGFILTER, Fresh<DWORD>()));
        trace.Add("SetSamplerState", pdevice->SetSamplerState(1, D3DSAMP_MAGFILTER, 3));
        trace.Add("ValidateDevice", pdevice->ValidateDevice(Fresh<DWORD>()));
        trace.Add("SetPaletteEntries", pdevice->SetPaletteEntries(1, In<PALETTEENTRY>()));
        trace.Add("GetPaletteEntries", pdevice->GetPaletteEntries(1, Fresh<PALETTEENTRY>()));
        trace.Add("SetCurrentTexturePalette", pdevice->SetCurrentTexturePalette(1));
        trace.Add("GetCurrentTexturePalette", pdevice->GetCurrentTexturePalette(Fresh<UINT>()));
        trace.Add("SetScissorRect", pdevice->SetScissorRect(In<RECT>()));
        trace.Add("GetScissorRect", pdevice->GetScissorRect(Fresh<RECT>()));
        trace.Add("SetSoftwareVertexProcessing", pdevice->SetSoftwareVertexProcessing(1));
        trace.Add("GetSoftwareVertexProcessing", pdevice->GetSoftwareVertexProcessing());
        trace.Add("SetNPatchMode", pdevice->SetNPatchMode(0.75f));
        trace.Add("GetNPatchMode", pdevice->GetNPatchMode());
        trace.Add("DrawPrimitive", pdevice->DrawPrimitive(D3DPT_TRIANGLELIST, 2, 3));
        trace.Add("DrawIndexedPrimitive", pdevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 2, 3, 4, 5, 6));
        trace.Add("DrawPrimitiveUP", pdevice->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, In<void>(), 4));
        trace.Add("DrawIndexedPrimitiveUP", pdevice->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 2, 3, 4, In<void>(), D3DFMT_A8R8G8B8, In<void>(), 8));
        trace.Add("ProcessVertices", pdevice->ProcessVertices(1, 2, 3, things.pvertices, (IDirect3DVertexDeclaration9*)things.pother, 6));
        trace.Add("CreateVertexDeclaration", pdevice->CreateVertexDeclaration(In<D3DVERTEXELEMENT9>(), Out<IDirect3DVertexDeclaration9>()));
        trace.Add("SetVertexDeclaration", pdevice->SetVertexDeclaration((IDirect3DVertexDeclaration9*)things.pother));
        trace.Add("GetVertexDeclaration", pdevice->GetVertexDeclaration(Out<IDirect3DVertexDeclaration9>()));
        trace.Add("SetFVF", pdevice->SetFVF(1));
        trace.Add("GetFVF", pdevice->GetFVF(Fresh<DWORD>()));
        trace.Add("CreateVertexShader", pdevice->CreateVertexShader(In<DWORD>(), Out<IDirect3DVertexShader9>()));
        trace.Add("SetVertexShader", pdevice->SetVertexShader((IDirect3DVertexShader9*)things.pother));
        trace.Add("GetVertexShader", pdevice->GetVertexShader(Out<IDirect3DVertexShader9>()));
        trace.Add("SetVertexShaderConstantF", pdevice->SetVertexShaderConstantF(1, In<float>(), 3));
        trace.Add("GetVertexShaderConstantF", pdevice->GetVertexShaderConstantF(1, Fresh<float>(), 3));
        trace.Add("SetVertexShaderConstantI", pdevice->SetVertexShaderConstantI(1, In<int>(), 3));
        trace.Add("GetVertexShaderConstantI", pdevice->GetVertexShaderConstantI(1, Fresh<int>(), 3));
        trace.Add("SetVertexShaderConstantB", pdevice->SetVertexShaderConstantB(1, In<BOOL>(), 3));
        trace.Add("GetVertexShaderConstantB", pdevice->GetVertexShaderConstantB(1, Fresh<BOOL>(), 3));
        trace.Add("SetStreamSource", pdevice->SetStreamSource(1, things.pvertices, 3, 4));
        trace.Add("GetStreamSource", pdevice->GetStreamSource(1, Out<IDirect3DVertexBuffer9>(), Fresh<UINT>(), Fresh<UINT>()));
        trace.Add("SetStreamSourceFreq", pdevice->SetStreamSourceFreq(1, 2));
        trace.Add("GetStreamSourceFreq", pdevice->GetStreamSourceFreq(1, Fresh<UINT>()));
        trace.Add("SetIndices", pdevice->SetIndices(things.pindices));
        trace.Add("GetIndices", pdevice->GetIndices(Out<IDirect3DIndexBuffer9>()));
        trace.Add("CreatePixelShader", pdevice->CreatePixelShader(In<DWORD>(), Out<IDirect3DPixelShader9>()));
        trace.Add("SetPixelShader", pdevice->SetPixelShader((IDirect3DPixelShader9*)things.pother));
        trace.Add("GetPixelShader", pdevice->GetPixelShader(Out<IDirect3DPixelShader9>()));
        trace.Add("SetPixelShaderConstantF", pdevice->SetPixelShaderConstantF(1, In<float>(), 3));
        trace.Add("GetPixelShaderConstantF", pdevice->GetPixelShaderConstantF(1, Fresh<float>(), 3));
        trace.Add("SetPixelShaderConstantI", pdevice->SetPixelShaderConstantI(1, In<int>(), 3));
        trace.Add("GetPixelShaderConstantI", pdevice->GetPixelShaderConstantI(1, Fresh<int>(), 3));
        trace.Add("SetPixelShaderConstantB", pdevice->SetPixelShaderConstantB(1, In<BOOL>(), 3));
        trace.Add("GetPixelShaderConstantB", pdevice->GetPixelShaderConstantB(1, Fresh<BOOL>(), 3));
        trace.Add("DrawRectPatch", pdevice->DrawRectPatch(1, In<float>(), In<D3DRECTPATCH_INFO>()));
        trace.Add("DrawTriPatch", pdevice->DrawTriPatch(1, In<float>(), In<D3DTRIPATCH_INFO>()));
        trace.Add("DeletePatch", pdevice->DeletePatch(1));
        trace.Add("CreateQuery", pdevice->CreateQuery(D3DQUERYTYPE_EVENT, Out<IDirect3DQuery9>()));
    }

    template<class I>
    void CallResource(I* p, Trace& trace)
    {
        const GUID guid = { 5, 6, 7 };
        trace.Add("GetDevice", p->GetDevice(Out<IDirect3DDevice9>()));
        trace.Add("SetPrivateData", p->SetPrivateData(guid, In<void>(), 4, 1));
        trace.Add("GetPrivateData", p->GetPrivateData(guid, Fresh<void>(), Fresh<DWORD>() + 8));
        trace.Add("FreePrivateData", p->FreePrivateData(guid));
        trace.Add("SetPriority", p->SetPriority(9));
        trace.Add("GetPriority", p->GetPriority());
        p->PreLoad();
        trace.Add("PreLoad");
        trace.Add("GetType", p->GetType());
        trace.Add("QueryInterface", p->QueryInterface(__uuidof(I), (void**)&g_pout));
        trace.Add("QueryInterface", p->QueryInterface(__uuidof(IUnknown), (void**)&g_pout));
        trace.Add("QueryInterface", p->QueryInterface(__uuidof(IDirect3DVolume9), (void**)&g_pout));
        trace.Add("AddRef", p->AddRef());
        trace.Add("Release", p->Release());
    }

    // Every method of everything else that has a stand-in
    void CallWholeResources(const Things& things, Trace& trace)
    {
        static D3DLOCKED_RECT locked;       // holds an address, so it isn't part of the trace
        static void* pdata;
        const RECT rect = { 2, 1, 6, 5 };
        static RECT rectAlways;
        rectAlways = rect;

        CallResource(things.ptexture, trace);
        trace.Add("SetLOD", things.ptexture->SetLOD(3));
        trace.Add("GetLOD", things.ptexture->GetLOD());
        trace.Add("GetLevelCount", things.ptexture->GetLevelCount());
        trace.Add("SetAutoGenFilterType", things.ptexture->SetAutoGenFilterType(D3DTEXF_LINEAR));
        trace.Add("GetAutoGenFilterType", things.ptexture->GetAutoGenFilterType());
        things.ptexture->GenerateMipSubLevels();
        trace.Add("GenerateMipSubLevels");
        trace.Add("GetLevelDesc", things.ptexture->GetLevelDesc(1, Fresh<D3DSURFACE_DESC>()));
        trace.Add("GetLevelDesc", things.ptexture->GetLevelDesc(7, Fresh<D3DSURFACE_DESC>()));
        trace.Add("GetSurfaceLevel", things.ptexture->GetSurfaceLevel(1, Out<IDirect3DSurface9>()));
        trace.Add("GetSurfaceLevel", things.ptexture->GetSurfaceLevel(7, Out<IDirect3DSurface9>()));
        trace.Add("LockRect", things.ptexture->LockRect(1, &locked, nullptr, 3));
        trace.Add("UnlockRect", things.ptexture->UnlockRect(1));
        trace.Add("LockRect", things.ptexture->LockRect(0, &locked, &rectAlways, D3DLOCK_READONLY));
        trace.Add("UnlockRect", things.ptexture->UnlockRect(0));
        trace.Add("LockRect", things.ptexture->LockRect(7, &locked, nullptr, 0));
        trace.Add("UnlockRect", things.ptexture->UnlockRect(7));
        trace.Add("AddDirtyRect", things.ptexture->AddDirtyRect(&rectAlways));

        for (IDirect3DSurface9* psurface : { things.psurface, things.psurface2 }) {
            CallResource(psurface, trace);
            for (REFIID riid : { __uuidof(IUnknown), __uuidof(IDirect3DTexture9), __uuidof(IDirect3DDevice9), __uuidof(IDirect3DSwapChain9) })
                trace.Add("GetContainer", psurface->GetContainer(riid, (void**)&g_pout));
            trace.Add("GetDesc", psurface->GetDesc(Fresh<D3DSURFACE_DESC>()));
            trace.Add("LockRect", psurface->LockRect(&locked, &rectAlways, 4));
            trace.Add("UnlockRect", psurface->UnlockRect());
            trace.Add("GetDC", psurface->GetDC(Fresh<HDC>()));
            trace.Add("ReleaseDC", psurface->ReleaseDC((HDC)0x4321));
        }

        CallResource(things.pvertices, trace);
        trace.Add("Lock", things.pvertices->Lock(4, 8, &pdata, D3DLOCK_NOOVERWRITE));
        trace.Add("Unlock", things.pvertices->Unlock());
        trace.Add("Lock", things.pvertices->Lock(4, 8000, &pdata, 0));
        trace.Add("GetDesc", things.pvertices->GetDesc(Fresh<D3DVERTEXBUFFER_DESC>()));
        CallResource(things.pindices, trace);
        trace.Add("Lock", things.pindices->Lock(0, 0, &pdata, 0));
        trace.Add("Unlock", things.pindices->Unlock());
        trace.Add("GetDesc", things.pindices->GetDesc(Fresh<D3DINDEXBUFFER_DESC>()));
    }

    void CheckSame(const Lines& with, const Lines& without)
    {
        REQUIRE(with.size() == without.size());
        for (size_t i = 0; i < with.size(); ++i)
            CHECK(with[i] == without[i]);
    }

    // Makes the calls once on a device alone and once through a stand-in, and compares what arrived, what came back, and all counts
    void CheckPassesOn(HRESULT hr, unsigned int every, const std::function<void(Setup&, const Things&, Trace&)>& call)
    {
        for (size_t i = 0; i < sizeof(g_in); ++i)
            g_in[i] = (BYTE)(i * 7 + 1);

        Setup without(false), with(true, every);
        Trace traces[2];
        int i = 0;
        for (Setup* psetup : { &without, &with }) {
            Trace& trace = traces[i++];
            Things things(psetup->pdevice);
            psetup->fake.m_calls.hrAll = hr;
            call(*psetup, things, trace);
            psetup->fake.m_calls.hrAll = S_OK;
            things.Release();
            trace.Add("last Release", psetup->pdevice->Release());
        }
        CheckSame(with.fake.m_calls.calls, without.fake.m_calls.calls);
        CheckSame(traces[1].lines, traces[0].lines);
        for (const std::string& strCall : with.fake.m_calls.calls)
            CHECK(strCall.find("STRANGER") == std::string::npos);
    }

    void CallAll(Setup& setup, const Things& things, Trace& trace)
    {
        CallWholeResources(things, trace);
        CallWholeDevice(setup.pdevice, things, trace);
    }

    struct Vertex {
        float x, y, z;
        DWORD color;
    };

    void FillBuffer(IDirect3DVertexBuffer9* p, UINT first, const std::vector<Vertex>& vertices, DWORD flags = 0)
    {
        void* pdata = nullptr;
        REQUIRE(p->Lock(first * sizeof(Vertex), (UINT)(vertices.size() * sizeof(Vertex)), &pdata, flags) == S_OK);
        memcpy(pdata, vertices.data(), vertices.size() * sizeof(Vertex));
        REQUIRE(p->Unlock() == S_OK);
    }

    void FillPicture(IDirect3DTexture9* p, UINT level, UINT width, UINT height, DWORD color)
    {
        D3DLOCKED_RECT locked;
        REQUIRE(p->LockRect(level, &locked, nullptr, 0) == S_OK);
        for (UINT y = 0; y < height; ++y) {
            for (UINT x = 0; x < width; ++x)
                ((DWORD*)((BYTE*)locked.pBits + y * locked.Pitch))[x] = color + x + y;
        }
        REQUIRE(p->UnlockRect(level) == S_OK);
    }

    const std::vector<Vertex> c_square = { { 0, 0, 0, 1 }, { 1, 0, 0, 2 }, { 0, 1, 0, 3 }, { 1, 1, 0, 4 } };
    const DWORD c_vertexFormat = D3DFVF_XYZ | D3DFVF_DIFFUSE;

    // A small game: a picture, a square from a buffer and one from memory, in each frame
    struct SmallGame {
        IDirect3DDevice9*       pdevice;
        IDirect3DTexture9*      ptexture = nullptr;
        IDirect3DVertexBuffer9* pvertices = nullptr;
        IDirect3DVertexBuffer9* pring = nullptr;        // for one frame
        IDirect3DIndexBuffer9*  pindices = nullptr;
        UINT                    firstInRing = 0;

        SmallGame(IDirect3DDevice9* pdeviceArg, DWORD color = 0x10203040) : pdevice(pdeviceArg)
        {
            pdevice->SetRenderState(D3DRS_ZENABLE, 1);
            pdevice->SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
            pdevice->SetRenderState(D3DRS_SCISSORTESTENABLE, 0);
            pdevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            pdevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            pdevice->SetFVF(c_vertexFormat);
            REQUIRE(pdevice->CreateTexture(8, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ptexture, nullptr) == S_OK);
            FillPicture(ptexture, 0, 8, 4, color);
            REQUIRE(pdevice->CreateVertexBuffer(64 * sizeof(Vertex), 0, c_vertexFormat, D3DPOOL_MANAGED, &pvertices, nullptr) == S_OK);
            FillBuffer(pvertices, 8, c_square);
            REQUIRE(pdevice->CreateVertexBuffer(16 * sizeof(Vertex), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, c_vertexFormat, D3DPOOL_DEFAULT, &pring, nullptr) == S_OK);
            REQUIRE(pdevice->CreateIndexBuffer(64, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &pindices, nullptr) == S_OK);
            void* pdata;
            const WORD indices[] = { 0, 1, 2, 2, 1, 3 };
            REQUIRE(pindices->Lock(12, sizeof(indices), &pdata, 0) == S_OK);
            memcpy(pdata, indices, sizeof(indices));
            REQUIRE(pindices->Unlock() == S_OK);
        }
        void DrawMesh()
        {
            pdevice->SetStreamSource(0, pvertices, 0, sizeof(Vertex));
            pdevice->SetIndices(pindices);
            pdevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 8, 0, 4, 6, 2);
        }
        void Frame()
        {
            pdevice->GetAvailableTextureMem();
            pdevice->Clear(0, nullptr, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
            pdevice->BeginScene();
            pdevice->SetTexture(0, ptexture);
            DrawMesh();
            pdevice->SetTexture(0, nullptr);
            firstInRing = (firstInRing + 4) % 16;
            FillBuffer(pring, firstInRing, c_square, firstInRing == 0 ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE);
            pdevice->SetStreamSource(0, pring, 0, sizeof(Vertex));
            pdevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, firstInRing, 2);
            pdevice->DrawPrimitiveUP(D3DPT_LINELIST, 2, c_square.data(), sizeof(Vertex));
            pdevice->EndScene();
            pdevice->Present(nullptr, nullptr, nullptr, nullptr);
        }
        void End()
        {
            ptexture->Release();
            pvertices->Release();
            pring->Release();
            pindices->Release();
            pdevice->Release();
        }
    };
}

TEST_SUITE("Call log: passing on")
{
    TEST_CASE("every call arrives as it was made, and its answer comes back")
    {
        CheckPassesOn(S_OK, 1, CallAll);
    }

    TEST_CASE("the same in a frame that isn't logged call by call")
    {
        CheckPassesOn(S_OK, 1000, [](Setup& setup, const Things& things, Trace& trace) {
            setup.pdevice->Present(nullptr, nullptr, nullptr, nullptr);
            CallAll(setup, things, trace);
        });
    }

    TEST_CASE("every failure comes back, and nothing is written for the caller")
    {
        for (HRESULT hr : { D3DERR_INVALIDCALL, D3DERR_DEVICELOST, E_OUTOFMEMORY })
            CheckPassesOn(hr, 1, CallAll);
    }

    TEST_CASE("a success other than S_OK comes back")
    {
        CheckPassesOn(D3DOK_NOAUTOGEN, 1, CallAll);
    }

    TEST_CASE("null pointers arrive as null")
    {
        CheckPassesOn(D3DERR_INVALIDCALL, 1, [](Setup& setup, const Things& things, Trace& trace) {
            IDirect3DDevice9* p = setup.pdevice;
            trace.Add("CreateTexture", p->CreateTexture(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, nullptr, nullptr));
            trace.Add("CreateVertexBuffer", p->CreateVertexBuffer(1, 0, 0, D3DPOOL_MANAGED, nullptr, nullptr));
            trace.Add("GetRenderTarget", p->GetRenderTarget(0, nullptr));
            trace.Add("Reset", p->Reset(nullptr));
            trace.Add("LockRect", things.ptexture->LockRect(0, nullptr, nullptr, 0));
            trace.Add("Lock", things.pvertices->Lock(0, 0, nullptr, 0));
            trace.Add("GetDevice", things.pvertices->GetDevice(nullptr));
        });
        CheckPassesOn(S_OK, 1, [](Setup& setup, const Things&, Trace& trace) {
            IDirect3DDevice9* p = setup.pdevice;
            trace.Add("SetTexture", p->SetTexture(0, nullptr));
            trace.Add("GetTexture", p->GetTexture(0, Out<IDirect3DBaseTexture9>()));
            trace.Add("SetStreamSource", p->SetStreamSource(0, nullptr, 0, 0));
            trace.Add("GetStreamSource", p->GetStreamSource(0, Out<IDirect3DVertexBuffer9>(), Fresh<UINT>(), Fresh<UINT>()));
            trace.Add("SetIndices", p->SetIndices(nullptr));
            trace.Add("GetIndices", p->GetIndices(Out<IDirect3DIndexBuffer9>()));
            trace.Add("SetDepthStencilSurface", p->SetDepthStencilSurface(nullptr));
            trace.Add("GetDepthStencilSurface", p->GetDepthStencilSurface(Out<IDirect3DSurface9>()));
            trace.Add("Clear", p->Clear(0, nullptr, 1, 2, 0.5f, 3));
            trace.Add("Present", p->Present(nullptr, nullptr, nullptr, nullptr));
            trace.Add("SetTransform", p->SetTransform(D3DTS_VIEW, nullptr));
            trace.Add("SetMaterial", p->SetMaterial(nullptr));
            trace.Add("SetLight", p->SetLight(0, nullptr));
            p->SetGammaRamp(0, 0, nullptr);
            trace.Add("SetGammaRamp");
            trace.Add("DrawPrimitive", p->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1));
            trace.Add("DrawPrimitiveUP", p->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, nullptr, 16));
            trace.Add("DrawIndexedPrimitiveUP", p->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, 3, 1, nullptr, D3DFMT_INDEX16, nullptr, 16));
        });
    }

    TEST_CASE("without the launch option the game has the real device, and nothing is called")
    {
        FakeDevice9 fake;
        CHECK(CD3DDevice9::AddLog(&fake, FakeDevice9::GetParameters()) == &fake);
        CHECK(CD3DDevice9::AddLog(nullptr, FakeDevice9::GetParameters()) == nullptr);
        CHECK(fake.m_calls.calls.empty());
        CHECK(fake.m_refs == 1);
    }
}

TEST_SUITE("Call log: objects")
{
    TEST_CASE("the same object is the same pointer, whichever way it is asked for")
    {
        Setup setup;
        IDirect3DDevice9* pdevice = setup.pdevice;
        CHECK(pdevice != &setup.fake);
        Things things(pdevice);

        IUnknown *punknown = nullptr, *punknown2 = nullptr;
        CHECK(pdevice->QueryInterface(__uuidof(IUnknown), (void**)&punknown) == S_OK);
        CHECK(pdevice->QueryInterface(__uuidof(IUnknown), (void**)&punknown2) == S_OK);
        CHECK(punknown == punknown2);
        CHECK(punknown == pdevice);
        punknown->Release();
        punknown2->Release();

        for (IDirect3DResource9* p : { (IDirect3DResource9*)things.ptexture, (IDirect3DResource9*)things.psurface, (IDirect3DResource9*)things.psurface2,
                                       (IDirect3DResource9*)things.pvertices, (IDirect3DResource9*)things.pindices }) {
            CHECK_FALSE(setup.fake.m_calls.Knows(p));
            IDirect3DDevice9* pfrom = nullptr;
            CHECK(p->GetDevice(&pfrom) == S_OK);
            CHECK(pfrom == pdevice);
            pfrom->Release();
            CHECK(p->QueryInterface(__uuidof(IUnknown), (void**)&punknown) == S_OK);
            CHECK(punknown == p);
            punknown->Release();
        }

        IDirect3DSurface9* psurface = nullptr;
        CHECK(things.ptexture->GetSurfaceLevel(0, &psurface) == S_OK);
        CHECK(psurface == things.psurface);
        psurface->Release();
        IDirect3DTexture9* ptexture = nullptr;
        CHECK(things.psurface->GetContainer(__uuidof(IDirect3DTexture9), (void**)&ptexture) == S_OK);
        CHECK(ptexture == things.ptexture);
        ptexture->Release();

        pdevice->SetTexture(0, things.ptexture);
        IDirect3DBaseTexture9* pbase = nullptr;
        CHECK(pdevice->GetTexture(0, &pbase) == S_OK);
        CHECK(pbase == things.ptexture);
        pbase->Release();
        pdevice->SetRenderTarget(0, things.psurface);
        CHECK(pdevice->GetRenderTarget(0, &psurface) == S_OK);
        CHECK(psurface == things.psurface);
        psurface->Release();
        pdevice->SetDepthStencilSurface(things.psurface2);
        CHECK(pdevice->GetDepthStencilSurface(&psurface) == S_OK);
        CHECK(psurface == things.psurface2);
        psurface->Release();
        pdevice->SetStreamSource(0, things.pvertices, 0, 16);
        IDirect3DVertexBuffer9* pvertices = nullptr;
        UINT offset, stride;
        CHECK(pdevice->GetStreamSource(0, &pvertices, &offset, &stride) == S_OK);
        CHECK(pvertices == things.pvertices);
        pvertices->Release();
        pdevice->SetIndices(things.pindices);
        IDirect3DIndexBuffer9* pindices = nullptr;
        CHECK(pdevice->GetIndices(&pindices) == S_OK);
        CHECK(pindices == things.pindices);
        pindices->Release();

        things.Release();
        CHECK(pdevice->Release() == 0);
    }

    TEST_CASE("the real reference counts come back, and all references are given back")
    {
        Setup setup;
        IDirect3DTexture9* ptexture = nullptr;
        IDirect3DSurface9* psurface = nullptr;
        REQUIRE(setup.pdevice->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ptexture, nullptr) == S_OK);
        CHECK(setup.fake.m_refs == 2);
        CHECK(ptexture->AddRef() == 2);
        CHECK(ptexture->GetSurfaceLevel(0, &psurface) == S_OK);     // shares the texture's count
        CHECK(psurface->AddRef() == 4);
        CHECK(psurface->Release() == 3);
        CHECK(ptexture->Release() == 2);
        CHECK(ptexture->Release() == 1);                            // the surface keeps the texture

        IDirect3DTexture9* pagain = nullptr;
        CHECK(psurface->GetContainer(__uuidof(IDirect3DTexture9), (void**)&pagain) == S_OK);
        CHECK_FALSE(setup.fake.m_calls.Knows(pagain));
        CHECK(pagain->Release() == 1);
        CHECK(psurface->Release() == 0);
        CHECK(setup.pdevice->Release() == 0);
    }

    TEST_CASE("a texture that only the device still uses comes back as itself")
    {
        Setup setup;
        IDirect3DTexture9* ptexture = nullptr;
        REQUIRE(setup.pdevice->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &ptexture, nullptr) == S_OK);
        setup.pdevice->SetTexture(0, ptexture);
        CHECK(ptexture->Release() == 0);
        IDirect3DBaseTexture9* pbase = nullptr;
        CHECK(setup.pdevice->GetTexture(0, &pbase) == S_OK);
        CHECK_FALSE(setup.fake.m_calls.Knows(pbase));
        CHECK(setup.Has("device1.GetTexture(0, texture1) -> S_OK"));
        setup.pdevice->SetTexture(1, pbase);
        CHECK(setup.Has("device1.SetTexture(1, texture1) -> S_OK"));
        CHECK(pbase->Release() == 0);
        setup.pdevice->Release();
    }

    TEST_CASE("a resource can outlive the game's last reference to the device, and the log goes on")
    {
        Setup setup;
        IDirect3DVertexBuffer9* p = nullptr;
        REQUIRE(setup.pdevice->CreateVertexBuffer(64, 0, 0, D3DPOOL_MANAGED, &p, nullptr) == S_OK);
        CHECK(setup.pdevice->Release() == 1);
        setup.plog.reset();
        IDirect3DDevice9* pagain = nullptr;
        CHECK(p->GetDevice(&pagain) == S_OK);
        CHECK_FALSE(setup.fake.m_calls.Knows(pagain));
        CHECK(pagain->TestCooperativeLevel() == S_OK);
        pagain->Release();
        CHECK(p->Release() == 0);
        CHECK(setup.fake.m_refs == 0);
        CHECK(setup.poutput->lines.back() == "# end");
    }

    TEST_CASE("after a reset the new back buffer is used")
    {
        Setup setup;
        D3DPRESENT_PARAMETERS params = FakeDevice9::GetParameters();
        params.BackBufferWidth = 128;
        params.MultiSampleType = D3DMULTISAMPLE_NONE;
        CHECK(setup.pdevice->Reset(&params) == S_OK);
        setup.pdevice->DrawPrimitiveUP(D3DPT_POINTLIST, 1, c_square.data(), sizeof(Vertex));
        CHECK(setup.LastWith("target0") == "target0=backbuffer0[X8R8G8B8,128x48,smoothing0]");
        CHECK(setup.LastWith("depth") == "depth=autodepth[D24X8,128x48,smoothing0]");
        CHECK(setup.LastWith("viewport") == "viewport=(0,0,128,48,0,1)");
        setup.pdevice->Release();
    }

    TEST_CASE("what isn't wrapped is passed on as it is, and the log says so")
    {
        Setup setup;
        IDirect3DCubeTexture9* pcube = nullptr;
        REQUIRE(setup.pdevice->CreateCubeTexture(4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &pcube, nullptr) == S_OK);
        CHECK(setup.fake.m_calls.Knows(pcube));
        CHECK(setup.Has("device1.CreateCubeTexture(cube1, not wrapped) -> S_OK"));
        pcube->Release();
        setup.pdevice->Release();
    }

    TEST_CASE("D3DX can fill a surface through its stand-in")
    {
        // As surface.cpp did to shrink a picture. D3DX asks the surfaces, not a graphics card.
        Setup setup;
        IDirect3DSurface9 *pbig = nullptr, *psmall = nullptr;
        REQUIRE(setup.pdevice->CreateOffscreenPlainSurface(8, 8, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pbig, nullptr) == S_OK);
        REQUIRE(setup.pdevice->CreateOffscreenPlainSurface(4, 4, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &psmall, nullptr) == S_OK);
        D3DLOCKED_RECT locked;
        REQUIRE(pbig->LockRect(&locked, nullptr, 0) == S_OK);
        for (int y = 0; y < 8; ++y)
            std::fill_n((DWORD*)((BYTE*)locked.pBits + y * locked.Pitch), 8, 0xFF336699);
        REQUIRE(pbig->UnlockRect() == S_OK);
        CHECK(D3DXLoadSurfaceFromSurface(psmall, NULL, NULL, pbig, NULL, NULL, D3DX_DEFAULT, 0) == S_OK);
        REQUIRE(psmall->LockRect(&locked, nullptr, D3DLOCK_READONLY) == S_OK);
        CHECK(((DWORD*)locked.pBits)[0] == 0xFF336699);
        CHECK(((DWORD*)((BYTE*)locked.pBits + 3 * locked.Pitch))[3] == 0xFF336699);
        REQUIRE(psmall->UnlockRect() == S_OK);
        CHECK(pbig->Release() == 0);
        CHECK(psmall->Release() == 0);
        CHECK(setup.pdevice->Release() == 0);
    }
}

TEST_SUITE("Call log: the log")
{
    TEST_CASE("the same calls give the same log, wherever things are in memory")
    {
        std::vector<Lines> logs;
        for (int run = 0; run < 2; ++run) {
            std::vector<std::unique_ptr<BYTE[]>> elsewhere;
            for (int i = 0; i < run * 100; ++i)
                elsewhere.push_back(std::unique_ptr<BYTE[]>(new BYTE[i * 16 + 8]));
            Setup setup(true, 1, run == 0 ? 0xCD : 0x31);       // and other bytes between the rows of a picture
            setup.fake.m_bReuse = run == 1;                     // and a new picture where an old one was
            {
                Trace trace;
                Things things(setup.pdevice);
                CallAll(setup, things, trace);
                things.Release();
            }
            SmallGame game(setup.pdevice);
            for (int frame = 0; frame < 5; ++frame)
                game.Frame();
            game.End();
            logs.push_back(setup.poutput->lines);
        }
        CHECK(logs[0].size() > 200);
        CheckSame(logs[1], logs[0]);
    }

    TEST_CASE("another value anywhere gives another log")
    {
        // Each changes one thing before the same draw, whose line has to change with it.
        typedef std::function<void(IDirect3DDevice9*, SmallGame&)> Change;
        const D3DMATRIX matrix = { 2 };
        const D3DMATERIAL9 material = { { 1, 0, 0, 1 } };
        const D3DLIGHT9 light = { D3DLIGHT_DIRECTIONAL };
        const D3DVIEWPORT9 viewport = { 1, 2, 3, 4, 0, 1 };
        const RECT rect = { 1, 2, 3, 4 };
        const std::vector<std::pair<const char*, Change>> changes = {
            { "states",     [](IDirect3DDevice9* p, SmallGame&) { p->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); } },
            { "states",     [](IDirect3DDevice9* p, SmallGame&) { p->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_ADD); } },
            { "states",     [](IDirect3DDevice9* p, SmallGame&) { p->SetFVF(D3DFVF_XYZRHW); } },
            { "constants",  [](IDirect3DDevice9* p, SmallGame&) { p->SetRenderState(D3DRS_TEXTUREFACTOR, 0x80808080); } },
            { "samplers",   [](IDirect3DDevice9* p, SmallGame&) { p->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); } },
            { "world",      [&](IDirect3DDevice9* p, SmallGame&) { p->SetTransform(D3DTS_WORLD, &matrix); } },
            { "view",       [&](IDirect3DDevice9* p, SmallGame&) { p->SetTransform(D3DTS_VIEW, &matrix); } },
            { "projection", [&](IDirect3DDevice9* p, SmallGame&) { p->SetTransform(D3DTS_PROJECTION, &matrix); } },
            { "material",   [&](IDirect3DDevice9* p, SmallGame&) { p->SetMaterial(&material); } },
            { "lights",     [&](IDirect3DDevice9* p, SmallGame&) { p->SetLight(0, &light); p->LightEnable(0, TRUE); } },
            { "viewport",   [&](IDirect3DDevice9* p, SmallGame&) { p->SetViewport(&viewport); } },
            { "scissor",    [&](IDirect3DDevice9* p, SmallGame&) { p->SetScissorRect(&rect); } },
            { "scissor",    [](IDirect3DDevice9* p, SmallGame&) { p->SetRenderState(D3DRS_SCISSORTESTENABLE, 1); } },
            { "depth",      [](IDirect3DDevice9* p, SmallGame&) { p->SetDepthStencilSurface(nullptr); } },
            { "stage0",     [](IDirect3DDevice9* p, SmallGame& game) { p->SetTexture(0, game.ptexture); } },
            { "stream0",    [](IDirect3DDevice9*, SmallGame& game) { FillBuffer(game.pvertices, 9, { { 5, 5, 5, 5 } }); } },
            { "target0",    [](IDirect3DDevice9* p, SmallGame&) {
                IDirect3DSurface9* ptarget = nullptr;
                REQUIRE(p->CreateRenderTarget(64, 48, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &ptarget, nullptr) == S_OK);
                p->SetRenderTarget(0, ptarget);
                ptarget->Release();
            } },
            { "indices",    [](IDirect3DDevice9*, SmallGame& game) {
                void* pdata;
                REQUIRE(game.pindices->Lock(12, 2, &pdata, 0) == S_OK);
                *(WORD*)pdata = 3;
                REQUIRE(game.pindices->Unlock() == S_OK);
            } },
        };
        for (const auto& change : changes) {
            CAPTURE(std::string(change.first));
            Setup setup;
            SmallGame game(setup.pdevice);
            game.DrawMesh();
            const std::string strBefore = setup.LastWith();
            const std::string strFieldBefore = setup.LastWith(change.first);
            game.DrawMesh();
            CHECK(setup.LastWith() == strBefore);
            change.second(setup.pdevice, game);
            game.DrawMesh();
            CHECK(setup.LastWith(change.first) != strFieldBefore);
            game.End();
        }
    }

    TEST_CASE("each draw names everything it was drawn with")
    {
        Setup setup;
        SmallGame game(setup.pdevice);
        setup.pdevice->SetTexture(0, game.ptexture);
        game.DrawMesh();
        CHECK(setup.Has("device1.DrawIndexedPrimitive(TRIANGLELIST, primitives=2, vertices=4, min=0, base=8, start=6) -> S_OK"));
        CHECK(setup.LastWith("target0") == "target0=backbuffer0[X8R8G8B8,64x48,smoothing4]");
        CHECK(setup.LastWith("depth") == "depth=autodepth[D24X8,64x48,smoothing4]");
        CHECK(setup.LastWith("viewport") == "viewport=(0,0,64,48,0,1)");
        CHECK(setup.LastWith("scissor") == "scissor=off(0,0,64,48)");
        CHECK(setup.LastWith("stage0").find("stage0=texture1[A8R8G8B8,8x4,levels1,#") == 0);
        CHECK(setup.LastWith("stream0").find("stream0=stride16#") == 0);
        CHECK(setup.LastWith("indices").find("indices=#") == 0);
        CHECK(setup.LastWith("from") == "from=vertices1+128,indices1+12");
        CHECK(setup.LastWith("lights") == "lights=0");

        // the values are there once
        const std::string strStates = setup.LastWith("states").substr(7);
        CHECK(setup.Has("states " + strStates + " = ZENABLE=0x1 ALPHABLENDENABLE=0x0 SCISSORTESTENABLE=0x0 stage0.COLOROP=0x4 vertices=0x42"));
        game.DrawMesh();
        CHECK(setup.Count("states " + strStates + " =") == 1);
        game.End();
    }

    TEST_CASE("the same vertices are the same, from a buffer, elsewhere in it, or from memory")
    {
        Setup setup;
        SmallGame game(setup.pdevice);
        setup.pdevice->SetStreamSource(0, game.pvertices, 0, sizeof(Vertex));
        setup.pdevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 8, 2);
        const std::string str = setup.LastWith("stream0");
        FillBuffer(game.pvertices, 20, c_square);
        setup.pdevice->SetStreamSource(0, game.pvertices, 4 * sizeof(Vertex), sizeof(Vertex));
        setup.pdevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 16, 2);
        CHECK(setup.LastWith("stream0") == str);
        setup.pdevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, c_square.data(), sizeof(Vertex));
        CHECK(setup.LastWith("stream0") == str);
        game.End();
    }

    TEST_CASE("a nested target is followed, with the drawing area Direct3D gives it")
    {
        // As VRAMManager does for a pane: the target changes, then goes back.
        Setup setup;
        SmallGame game(setup.pdevice);
        IDirect3DTexture9* ppane = nullptr;
        IDirect3DSurface9 *pbefore = nullptr, *plevel = nullptr;
        REQUIRE(setup.pdevice->CreateTexture(20, 10, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &ppane, nullptr) == S_OK);
        const D3DVIEWPORT9 viewport = { 5, 6, 7, 8, 0, 1 };
        setup.pdevice->SetViewport(&viewport);
        REQUIRE(setup.pdevice->GetRenderTarget(0, &pbefore) == S_OK);
        REQUIRE(ppane->GetSurfaceLevel(0, &plevel) == S_OK);
        setup.pdevice->SetRenderTarget(0, plevel);
        plevel->Release();
        game.DrawMesh();
        CHECK(setup.LastWith("target0") == "target0=texture2.level0[A8R8G8B8,20x10,smoothing0]");
        CHECK(setup.LastWith("viewport") == "viewport=(0,0,20,10,0,1)");
        CHECK(setup.LastWith("scissor") == "scissor=off(0,0,20,10)");
        setup.pdevice->SetRenderTarget(0, pbefore);
        pbefore->Release();
        setup.pdevice->SetTexture(0, ppane);
        game.DrawMesh();
        CHECK(setup.LastWith("target0") == "target0=backbuffer0[X8R8G8B8,64x48,smoothing4]");
        CHECK(setup.LastWith("viewport") == "viewport=(0,0,64,48,0,1)");
        CHECK(setup.LastWith("stage0") == "stage0=texture2[A8R8G8B8,20x10,levels1,drawn]");
        ppane->Release();
        game.End();
    }

    TEST_CASE("a call that failed changes no setting in the log")
    {
        Setup setup;
        SmallGame game(setup.pdevice);
        game.DrawMesh();
        const std::string strBefore = setup.LastWith();
        setup.fake.m_calls.hrAll = D3DERR_INVALIDCALL;
        setup.pdevice->SetRenderState(D3DRS_ZENABLE, 0);
        setup.pdevice->SetRenderTarget(0, nullptr);
        setup.pdevice->SetTexture(0, game.ptexture);
        setup.fake.m_calls.hrAll = S_OK;
        CHECK(setup.Has("device1.SetRenderState(ZENABLE, 0x0) -> D3DERR_INVALIDCALL"));
        game.DrawMesh();
        CHECK(setup.LastWith() == strBefore);
        game.End();
    }

    TEST_CASE("part of a picture, and a surface of it, change what the picture holds")
    {
        Setup setup;
        SmallGame game(setup.pdevice);
        setup.pdevice->SetTexture(0, game.ptexture);
        game.DrawMesh();
        const std::string strBefore = setup.LastWith("stage0");
        const RECT rect = { 1, 1, 3, 2 };
        D3DLOCKED_RECT locked;
        REQUIRE(game.ptexture->LockRect(0, &locked, &rect, 0) == S_OK);
        *(DWORD*)locked.pBits = 77;
        REQUIRE(game.ptexture->UnlockRect(0) == S_OK);
        CHECK(setup.Count("texture1.UnlockRect(level=0, 8 bytes #") == 1);
        game.DrawMesh();
        const std::string strPart = setup.LastWith("stage0");
        CHECK(strPart != strBefore);

        REQUIRE(game.ptexture->LockRect(0, &locked, nullptr, D3DLOCK_READONLY) == S_OK);
        REQUIRE(game.ptexture->UnlockRect(0) == S_OK);
        game.DrawMesh();
        CHECK(setup.LastWith("stage0") == strPart);         // only read

        IDirect3DSurface9* plevel = nullptr;
        REQUIRE(game.ptexture->GetSurfaceLevel(0, &plevel) == S_OK);
        REQUIRE(plevel->LockRect(&locked, nullptr, 0) == S_OK);
        *(DWORD*)locked.pBits = 78;
        REQUIRE(plevel->UnlockRect() == S_OK);
        plevel->Release();
        game.DrawMesh();
        CHECK(setup.LastWith("stage0") != strPart);
        FillPicture(game.ptexture, 0, 8, 4, 0x10203040);
        game.DrawMesh();
        CHECK(setup.LastWith("stage0") == strBefore);       // the whole picture as at first
        game.End();
    }

    TEST_CASE("with one frame in three, the others only log what is needed later")
    {
        Setup setup(true, 3);
        SmallGame game(setup.pdevice);
        for (int frame = 0; frame < 7; ++frame) {
            if (frame == 4)
                FillPicture(game.ptexture, 0, 8, 4, 5);
            if (frame == 5)
                setup.pdevice->SetRenderState(D3DRS_ZENABLE, 0);
            game.Frame();
        }
        for (const char* sz : { "frame 0, every call", "frame 3, every call", "frame 4, some calls", "frame 5, some calls", "frame 6, every call" })
            CHECK(setup.Has(sz));
        CHECK(setup.Count("frame 1,") == 0);        // nothing new in it
        CHECK(setup.Count("frame 2,") == 0);
        CHECK(setup.Count(".Present(") == 3);
        CHECK(setup.Count(".Draw") == 9);
        CHECK(setup.Count("texture1.UnlockRect") == 2);
        CHECK(setup.Count("combination ") == 6);    // three draws, then again without depth
        game.End();
    }

    TEST_CASE("the free texture memory, which changes by itself, isn't in the log")
    {
        Setup setup;
        CHECK(setup.pdevice->GetAvailableTextureMem() == setup.fake.GetAvailableTextureMem());
        CHECK(setup.Has("device1.GetAvailableTextureMem()"));
        setup.pdevice->Release();
    }

    TEST_CASE("-d3dlog writes to a file, and a file that can't be written is refused")
    {
        char szFolder[MAX_PATH], szFile[MAX_PATH];
        REQUIRE(GetTempPathA(MAX_PATH, szFolder) != 0);
        REQUIRE(GetTempFileNameA(szFolder, "d3d", 0, szFile) != 0);
        CHECK_FALSE(CD3DDevice9::LogCallsTo((std::string(szFile) + "\\no\\such\\folder.txt").c_str(), 1));
        {
            FakeDevice9 fake;
            CHECK(CD3DDevice9::AddLog(&fake, FakeDevice9::GetParameters()) == &fake);
            REQUIRE(CD3DDevice9::LogCallsTo(szFile, 2));
            IDirect3DDevice9* pdevice = CD3DDevice9::AddLog(&fake, FakeDevice9::GetParameters());
            CHECK(pdevice != &fake);
            pdevice->BeginScene();
            pdevice->Release();
            CD3DDevice9::LogCallsTo(NULL, 1);
            CHECK(CD3DDevice9::AddLog(&fake, FakeDevice9::GetParameters()) == &fake);
        }
        std::string str;
        FILE* pfile = nullptr;
        REQUIRE(fopen_s(&pfile, szFile, "rb") == 0);
        for (int c = fgetc(pfile); c != EOF; c = fgetc(pfile))
            str += (char)c;
        fclose(pfile);
        DeleteFileA(szFile);
        CHECK(str == "# Direct3D 9 call log, format 1, every call of 1 frame in 2\nframe 0, every call\n"
                     "device1 = 64x48 X8R8G8B8, back buffers=1, smoothing=4/0, swap=1, windowed=1, depth=D24X8, flags=0x0, rate=0, interval=0x0\n"
                     "device1.BeginScene() -> S_OK\ndevice1.Release() -> 0\n# end\n");
    }
}
