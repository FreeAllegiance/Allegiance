#pragma once

// A pretend Direct3D 9 device for tests, with no graphics card. It writes down every call with its arguments, answers as Direct3D does,
// and fails when told to. Textures and buffers have memory to lock. Targets and the pictures and buffers in use are remembered.
// As in Direct3D, a texture and its surfaces share one reference count, and a resource holds a reference to the device.
//
// Its objects are never deleted before the device object, so tests can look at them after their last Release.

#include <d3d9.h>

#include <string.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

class FakeCalls {
public:
    std::vector<std::string>        calls;
    std::map<std::string, HRESULT>  failures;           // by method name
    std::set<D3DFORMAT>             refusedFormats;     // CreateTexture fails for these
    HRESULT                         hrAll = S_OK;       // what every other method returns
    BYTE                            fill = 0x2A;        // what the Get methods return

    void Know(IUnknown* p) { m_objects[p] = (int)m_objects.size() + 1; }
    bool Knows(IUnknown* p) const { return m_objects.count(p) != 0; }

    template<class... Args>
    void Record(const char* szMethod, Args... args)
    {
        std::string str = szMethod;
        const int unused[] = { 0, (str += " " + Describe(args), 0)... };
        (void)unused;
        calls.push_back(str);
    }

    HRESULT Result(const char* szMethod) const
    {
        auto it = failures.find(szMethod);
        return it == failures.end() ? hrAll : it->second;
    }

    template<class T>
    void Fill(T* p)
    {
        if (p && SUCCEEDED(hrAll))
            memset(p, fill, sizeof(*p));
    }

private:
    std::map<IUnknown*, int> m_objects;

    static std::string Describe(float value) { DWORD bits; memcpy(&bits, &value, 4); return "float " + std::to_string(bits); }
    template<class T>
    static typename std::enable_if<std::is_integral<T>::value || std::is_enum<T>::value, std::string>::type Describe(T value)
    {
        return std::to_string((long long)value);
    }
    template<class T>
    typename std::enable_if<std::is_base_of<IUnknown, T>::value, std::string>::type Describe(T* p) const
    {
        if (!p)
            return "null";
        auto it = m_objects.find((IUnknown*)p);
        return it == m_objects.end() ? "A STRANGER" : "object " + std::to_string(it->second);
    }
    template<class T>
    typename std::enable_if<std::is_base_of<IUnknown, T>::value, std::string>::type Describe(T** pp) const
    {
        return pp ? "out" : "null";
    }
    template<class T>
    typename std::enable_if<!std::is_base_of<IUnknown, T>::value, std::string>::type Describe(T* p) const
    {
        return p ? std::to_string((unsigned long)(ULONG_PTR)p) : "null";
    }
    static std::string Describe(REFIID riid) { return std::to_string(riid.Data1); }
};

class FakeDevice9;

struct FakeObject {
    virtual ~FakeObject() {}
};

// Something the tests only pass around: a shader, a query and so on
class FakeOther : public IUnknown, public FakeObject {
public:
    FakeCalls&  m_calls;
    ULONG       m_refs = 1;

    FakeOther(FakeCalls& calls) : m_calls(calls) { calls.Know(this); }
    STDMETHOD(QueryInterface)(REFIID, void** ppv) { *ppv = nullptr; return E_NOINTERFACE; }
    STDMETHOD_(ULONG, AddRef)() { m_calls.Record("AddRef", (IUnknown*)this); return ++m_refs; }
    STDMETHOD_(ULONG, Release)() { m_calls.Record("Release", (IUnknown*)this); return --m_refs; }
};

template<class I>
class FakeResource : public I, public FakeObject {
public:
    FakeCalls&      m_calls;
    FakeDevice9*    m_pdevice;
    ULONG           m_refs = 0;

    FakeResource(FakeCalls& calls, FakeDevice9* pdevice) : m_calls(calls), m_pdevice(pdevice) { calls.Know(this); }

    virtual bool Implements(REFIID riid) const { return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(I); }
    virtual ULONG Count(int change);

    STDMETHOD(QueryInterface)(REFIID riid, void** ppv)
    {
        m_calls.Record("QueryInterface", (IUnknown*)this, riid);
        const HRESULT hr = m_calls.Result("QueryInterface");
        if (FAILED(hr))
            return hr;
        if (!Implements(riid)) {
            *ppv = nullptr;
            return E_NOINTERFACE;
        }
        *ppv = static_cast<I*>(this);
        Count(1);
        return hr;
    }
    STDMETHOD_(ULONG, AddRef)() { m_calls.Record("AddRef", (IUnknown*)this); return Count(1); }
    STDMETHOD_(ULONG, Release)() { m_calls.Record("Release", (IUnknown*)this); return Count(-1); }
    STDMETHOD(GetDevice)(IDirect3DDevice9** pp);
    STDMETHOD(SetPrivateData)(REFGUID guid, CONST void* p, DWORD cb, DWORD flags) { m_calls.Record("SetPrivateData", (IUnknown*)this, guid, p, cb, flags); return m_calls.Result("SetPrivateData"); }
    STDMETHOD(GetPrivateData)(REFGUID guid, void* p, DWORD* pcb) { m_calls.Record("GetPrivateData", (IUnknown*)this, guid, p, pcb); m_calls.Fill(pcb); return m_calls.Result("GetPrivateData"); }
    STDMETHOD(FreePrivateData)(REFGUID guid) { m_calls.Record("FreePrivateData", (IUnknown*)this, guid); return m_calls.Result("FreePrivateData"); }
    STDMETHOD_(DWORD, SetPriority)(DWORD priority) { m_calls.Record("SetPriority", (IUnknown*)this, priority); return 21; }
    STDMETHOD_(DWORD, GetPriority)() { m_calls.Record("GetPriority", (IUnknown*)this); return 22; }
    STDMETHOD_(void, PreLoad)() { m_calls.Record("PreLoad", (IUnknown*)this); }
    STDMETHOD_(D3DRESOURCETYPE, GetType)() { m_calls.Record("GetType", (IUnknown*)this); return D3DRTYPE_TEXTURE; }
};

class FakeTexture9;

// 4 bytes a pixel, whatever the format. Each row ends in bytes that aren't part of the picture, and differ between devices.
class FakeSurface9 : public FakeResource<IDirect3DSurface9> {
public:
    D3DSURFACE_DESC     m_desc;
    FakeTexture9*       m_ptexture;     // that this is a level of
    std::vector<BYTE>   m_bits;
    int                 m_pitch;

    FakeSurface9(FakeCalls& calls, FakeDevice9* pdevice, UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, FakeTexture9* ptexture);
    virtual ULONG Count(int change);

    STDMETHOD(GetContainer)(REFIID riid, void** ppv);
    STDMETHOD(GetDesc)(D3DSURFACE_DESC* p)
    {
        m_calls.Record("GetDesc", (IUnknown*)this, p);
        const HRESULT hr = m_calls.Result("GetDesc");
        if (SUCCEEDED(hr))
            *p = m_desc;
        return hr;
    }
    HRESULT Lock(HRESULT hr, D3DLOCKED_RECT* plocked, const RECT* prect)
    {
        if (SUCCEEDED(hr)) {
            plocked->Pitch = m_pitch;
            plocked->pBits = m_bits.data() + (prect ? prect->top * m_pitch + prect->left * 4 : 0);
        }
        return hr;
    }
    STDMETHOD(LockRect)(D3DLOCKED_RECT* p, CONST RECT* prect, DWORD flags) { m_calls.Record("LockRect", (IUnknown*)this, p, prect, flags); return Lock(m_calls.Result("LockRect"), p, prect); }
    STDMETHOD(UnlockRect)() { m_calls.Record("UnlockRect", (IUnknown*)this); return m_calls.Result("UnlockRect"); }
    STDMETHOD(GetDC)(HDC* p) { m_calls.Record("GetDC", (IUnknown*)this, p); m_calls.Fill(p); return m_calls.Result("GetDC"); }
    STDMETHOD(ReleaseDC)(HDC hdc) { m_calls.Record("ReleaseDC", (IUnknown*)this, hdc); return m_calls.Result("ReleaseDC"); }
};

class FakeTexture9 : public FakeResource<IDirect3DTexture9> {
public:
    std::vector<std::unique_ptr<FakeSurface9>> m_levels;

    FakeTexture9(FakeCalls& calls, FakeDevice9* pdevice, UINT width, UINT height, UINT levels, D3DFORMAT format);
    virtual bool Implements(REFIID riid) const { return FakeResource<IDirect3DTexture9>::Implements(riid) || riid == __uuidof(IDirect3DBaseTexture9); }

    STDMETHOD_(DWORD, SetLOD)(DWORD lod) { m_calls.Record("SetLOD", (IUnknown*)this, lod); return 23; }
    STDMETHOD_(DWORD, GetLOD)() { m_calls.Record("GetLOD", (IUnknown*)this); return 24; }
    STDMETHOD_(DWORD, GetLevelCount)() { m_calls.Record("GetLevelCount", (IUnknown*)this); return (DWORD)m_levels.size(); }
    STDMETHOD(SetAutoGenFilterType)(D3DTEXTUREFILTERTYPE filter) { m_calls.Record("SetAutoGenFilterType", (IUnknown*)this, filter); return m_calls.Result("SetAutoGenFilterType"); }
    STDMETHOD_(D3DTEXTUREFILTERTYPE, GetAutoGenFilterType)() { m_calls.Record("GetAutoGenFilterType", (IUnknown*)this); return D3DTEXF_LINEAR; }
    STDMETHOD_(void, GenerateMipSubLevels)() { m_calls.Record("GenerateMipSubLevels", (IUnknown*)this); }
    STDMETHOD(GetLevelDesc)(UINT level, D3DSURFACE_DESC* p)
    {
        m_calls.Record("GetLevelDesc", (IUnknown*)this, level, p);
        const HRESULT hr = level < m_levels.size() ? m_calls.Result("GetLevelDesc") : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr))
            *p = m_levels[level]->m_desc;
        return hr;
    }
    STDMETHOD(GetSurfaceLevel)(UINT level, IDirect3DSurface9** pp)
    {
        m_calls.Record("GetSurfaceLevel", (IUnknown*)this, level, pp);
        const HRESULT hr = level < m_levels.size() ? m_calls.Result("GetSurfaceLevel") : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr)) {
            Count(1);
            *pp = m_levels[level].get();
        }
        return hr;
    }
    STDMETHOD(LockRect)(UINT level, D3DLOCKED_RECT* p, CONST RECT* prect, DWORD flags)
    {
        m_calls.Record("LockRect", (IUnknown*)this, level, p, prect, flags);
        return level < m_levels.size() ? m_levels[level]->Lock(m_calls.Result("LockRect"), p, prect) : D3DERR_INVALIDCALL;
    }
    STDMETHOD(UnlockRect)(UINT level) { m_calls.Record("UnlockRect", (IUnknown*)this, level); return level < m_levels.size() ? m_calls.Result("UnlockRect") : D3DERR_INVALIDCALL; }
    STDMETHOD(AddDirtyRect)(CONST RECT* prect) { m_calls.Record("AddDirtyRect", (IUnknown*)this, prect); return m_calls.Result("AddDirtyRect"); }
};

template<class I, class Desc>
class FakeBuffer9 : public FakeResource<I> {
public:
    using FakeResource<I>::m_calls;
    std::vector<BYTE> m_bytes;

    FakeBuffer9(FakeCalls& calls, FakeDevice9* pdevice, UINT length) : FakeResource<I>(calls, pdevice), m_bytes(length) {}

    STDMETHOD(Lock)(UINT offset, UINT size, void** pp, DWORD flags)
    {
        m_calls.Record("Lock", (IUnknown*)this, offset, size, pp, flags);
        const HRESULT hr = offset + size <= m_bytes.size() ? m_calls.Result("Lock") : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr))
            *pp = m_bytes.data() + offset;
        return hr;
    }
    STDMETHOD(Unlock)() { m_calls.Record("Unlock", (IUnknown*)this); return m_calls.Result("Unlock"); }
    STDMETHOD(GetDesc)(Desc* p) { m_calls.Record("GetDesc", (IUnknown*)this, p); m_calls.Fill(p); return m_calls.Result("GetDesc"); }
};

typedef FakeBuffer9<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC> FakeVertexBuffer9;
typedef FakeBuffer9<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC> FakeIndexBuffer9;

class FakeDevice9 : public IDirect3DDevice9 {
public:
    FakeCalls       m_calls;
    ULONG           m_refs = 1;
    D3DCAPS9        m_caps = {};
    IDirect3D9*     m_pd3d = nullptr;   // what GetDirect3D gives, without counting
    bool            m_bReuse = false;   // a new texture takes the place in memory of one that is gone, as can happen

    std::vector<std::unique_ptr<FakeObject>>    m_objects;
    FakeSurface9*                               m_pbackBuffer;
    IDirect3DSurface9*                          m_ptarget;
    IDirect3DSurface9*                          m_pdepth;
    std::map<DWORD, IDirect3DBaseTexture9*>     m_textures;
    std::map<UINT, IDirect3DVertexBuffer9*>     m_streams;
    IDirect3DIndexBuffer9*                      m_pindices = nullptr;

    // Every device puts other bytes in the memory that nobody wrote to.
    FakeDevice9(BYTE unwritten = 0xCD) :
        m_unwritten(unwritten)
    {
        m_calls.Know(this);
        m_ptarget = m_pbackBuffer = Keep(new FakeSurface9(m_calls, this, 64, 48, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_4_SAMPLES, nullptr));
        m_pdepth = Keep(new FakeSurface9(m_calls, this, 64, 48, D3DFMT_D24X8, D3DMULTISAMPLE_4_SAMPLES, nullptr));
    }

    static D3DPRESENT_PARAMETERS GetParameters()
    {
        D3DPRESENT_PARAMETERS params = {};
        params.BackBufferWidth = 64;
        params.BackBufferHeight = 48;
        params.BackBufferFormat = D3DFMT_X8R8G8B8;
        params.BackBufferCount = 1;
        params.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
        params.SwapEffect = D3DSWAPEFFECT_DISCARD;
        params.Windowed = TRUE;
        params.EnableAutoDepthStencil = TRUE;
        params.AutoDepthStencilFormat = D3DFMT_D24X8;
        return params;
    }

    BYTE GetUnwritten() const { return m_unwritten; }

    template<class T>
    T* Keep(T* p)
    {
        m_objects.push_back(std::unique_ptr<FakeObject>(p));
        return p;
    }

    STDMETHOD(QueryInterface)(REFIID riid, void** ppv)
    {
        m_calls.Record("QueryInterface", (IUnknown*)this, riid);
        const HRESULT hr = m_calls.Result("QueryInterface");
        if (FAILED(hr))
            return hr;
        if (riid != __uuidof(IUnknown) && riid != __uuidof(IDirect3DDevice9)) {
            *ppv = nullptr;
            return E_NOINTERFACE;
        }
        *ppv = static_cast<IDirect3DDevice9*>(this);
        ++m_refs;
        return hr;
    }
    STDMETHOD_(ULONG, AddRef)() { m_calls.Record("AddRef", (IUnknown*)this); return ++m_refs; }
    STDMETHOD_(ULONG, Release)() { m_calls.Record("Release", (IUnknown*)this); return --m_refs; }

    //
    // Making things
    //

    // A new object with one reference
    template<class T, class I>
    HRESULT Make(const char* szMethod, T* p, I** pp)
    {
        std::unique_ptr<FakeObject> powner(p);
        const HRESULT hr = m_calls.Result(szMethod);
        if (FAILED(hr) || !pp)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        m_objects.push_back(std::move(powner));
        p->Count(1);
        *pp = p;
        return hr;
    }
    template<class I>
    HRESULT MakeOther(const char* szMethod, I** pp)
    {
        const HRESULT hr = m_calls.Result(szMethod);
        if (SUCCEEDED(hr))
            *pp = (I*)(IUnknown*)Keep(new FakeOther(m_calls));
        return hr;
    }
    // Something in use, with another reference. Like Direct3D, it may have none left when it is asked for.
    template<class T, class I>
    HRESULT GiveUsed(const char* szMethod, T* p, I** pp)
    {
        const HRESULT hr = m_calls.Result(szMethod);
        if (FAILED(hr))
            return hr;
        *pp = p;
        if (p)
            p->AddRef();
        return hr;
    }

    STDMETHOD(GetDirect3D)(IDirect3D9** pp) { m_calls.Record("GetDirect3D", pp); if (SUCCEEDED(m_calls.hrAll)) *pp = m_pd3d; return m_calls.Result("GetDirect3D"); }
    STDMETHOD(GetDeviceCaps)(D3DCAPS9* p) { m_calls.Record("GetDeviceCaps", p); if (SUCCEEDED(m_calls.hrAll)) *p = m_caps; return m_calls.Result("GetDeviceCaps"); }
    STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS* p)
    {
        m_calls.Record("GetCreationParameters", p);
        if (SUCCEEDED(m_calls.hrAll)) {
            const D3DDEVICE_CREATION_PARAMETERS params = { 0, D3DDEVTYPE_HAL, nullptr, D3DCREATE_HARDWARE_VERTEXPROCESSING };
            *p = params;
        }
        return m_calls.Result("GetCreationParameters");
    }
    STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS* p, IDirect3DSwapChain9** pp) { m_calls.Record("CreateAdditionalSwapChain", p, pp); return MakeOther("CreateAdditionalSwapChain", pp); }
    STDMETHOD(GetSwapChain)(UINT chain, IDirect3DSwapChain9** pp) { m_calls.Record("GetSwapChain", chain, pp); return MakeOther("GetSwapChain", pp); }
    STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* p)
    {
        m_calls.Record("Reset", p);
        const HRESULT hr = m_calls.Result("Reset");
        if (SUCCEEDED(hr)) {
            m_ptarget = m_pbackBuffer = Keep(new FakeSurface9(m_calls, this, p->BackBufferWidth, p->BackBufferHeight, p->BackBufferFormat, p->MultiSampleType, nullptr));
            m_pdepth = Keep(new FakeSurface9(m_calls, this, p->BackBufferWidth, p->BackBufferHeight, p->AutoDepthStencilFormat, p->MultiSampleType, nullptr));
            m_textures.clear();
            m_streams.clear();
            m_pindices = nullptr;
        }
        return hr;
    }
    STDMETHOD(GetBackBuffer)(UINT chain, UINT buffer, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** pp) { m_calls.Record("GetBackBuffer", chain, buffer, type, pp); return GiveUsed("GetBackBuffer", m_pbackBuffer, pp); }
    STDMETHOD(CreateTexture)(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** pp, HANDLE* pshared)
    {
        m_calls.Record("CreateTexture", width, height, levels, usage, format, pool, pp, pshared);
        if (m_calls.refusedFormats.count(format))
            return D3DERR_INVALIDCALL;
        if (m_bReuse && SUCCEEDED(m_calls.Result("CreateTexture"))) {
            for (const std::unique_ptr<FakeObject>& pobject : m_objects) {
                FakeTexture9* ptexture = dynamic_cast_texture(pobject.get());
                if (ptexture && ptexture->m_refs == 0 && ptexture->m_levels[0]->m_desc.Width == width && ptexture->m_levels[0]->m_desc.Height == height) {
                    ptexture->Count(1);
                    *pp = ptexture;
                    return m_calls.Result("CreateTexture");
                }
            }
        }
        FakeTexture9* ptexture = new FakeTexture9(m_calls, this, width, height, levels, format);
        m_known.push_back(ptexture);
        return Make("CreateTexture", ptexture, pp);
    }
    STDMETHOD(CreateVolumeTexture)(UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9** pp, HANDLE* pshared) { m_calls.Record("CreateVolumeTexture", width, height, depth, levels, usage, format, pool, pp, pshared); return MakeOther("CreateVolumeTexture", pp); }
    STDMETHOD(CreateCubeTexture)(UINT edge, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** pp, HANDLE* pshared) { m_calls.Record("CreateCubeTexture", edge, levels, usage, format, pool, pp, pshared); return MakeOther("CreateCubeTexture", pp); }
    STDMETHOD(CreateVertexBuffer)(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** pp, HANDLE* pshared) { m_calls.Record("CreateVertexBuffer", length, usage, fvf, pool, pp, pshared); return Make("CreateVertexBuffer", new FakeVertexBuffer9(m_calls, this, length), pp); }
    STDMETHOD(CreateIndexBuffer)(UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** pp, HANDLE* pshared) { m_calls.Record("CreateIndexBuffer", length, usage, format, pool, pp, pshared); return Make("CreateIndexBuffer", new FakeIndexBuffer9(m_calls, this, length), pp); }
    STDMETHOD(CreateRenderTarget)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, DWORD quality, BOOL bLockable, IDirect3DSurface9** pp, HANDLE* pshared) { m_calls.Record("CreateRenderTarget", width, height, format, smoothing, quality, bLockable, pp, pshared); return Make("CreateRenderTarget", new FakeSurface9(m_calls, this, width, height, format, smoothing, nullptr), pp); }
    STDMETHOD(CreateDepthStencilSurface)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, DWORD quality, BOOL bDiscard, IDirect3DSurface9** pp, HANDLE* pshared) { m_calls.Record("CreateDepthStencilSurface", width, height, format, smoothing, quality, bDiscard, pp, pshared); return Make("CreateDepthStencilSurface", new FakeSurface9(m_calls, this, width, height, format, smoothing, nullptr), pp); }
    STDMETHOD(CreateOffscreenPlainSurface)(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** pp, HANDLE* pshared) { m_calls.Record("CreateOffscreenPlainSurface", width, height, format, pool, pp, pshared); return Make("CreateOffscreenPlainSurface", new FakeSurface9(m_calls, this, width, height, format, D3DMULTISAMPLE_NONE, nullptr), pp); }
    STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** pp) { m_calls.Record("CreateStateBlock", type, pp); return MakeOther("CreateStateBlock", pp); }
    STDMETHOD(EndStateBlock)(IDirect3DStateBlock9** pp) { m_calls.Record("EndStateBlock", pp); return MakeOther("EndStateBlock", pp); }
    STDMETHOD(CreateVertexDeclaration)(CONST D3DVERTEXELEMENT9* p, IDirect3DVertexDeclaration9** pp) { m_calls.Record("CreateVertexDeclaration", p, pp); return MakeOther("CreateVertexDeclaration", pp); }
    STDMETHOD(GetVertexDeclaration)(IDirect3DVertexDeclaration9** pp) { m_calls.Record("GetVertexDeclaration", pp); return MakeOther("GetVertexDeclaration", pp); }
    STDMETHOD(CreateVertexShader)(CONST DWORD* p, IDirect3DVertexShader9** pp) { m_calls.Record("CreateVertexShader", p, pp); return MakeOther("CreateVertexShader", pp); }
    STDMETHOD(GetVertexShader)(IDirect3DVertexShader9** pp) { m_calls.Record("GetVertexShader", pp); return MakeOther("GetVertexShader", pp); }
    STDMETHOD(CreatePixelShader)(CONST DWORD* p, IDirect3DPixelShader9** pp) { m_calls.Record("CreatePixelShader", p, pp); return MakeOther("CreatePixelShader", pp); }
    STDMETHOD(GetPixelShader)(IDirect3DPixelShader9** pp) { m_calls.Record("GetPixelShader", pp); return MakeOther("GetPixelShader", pp); }
    STDMETHOD(CreateQuery)(D3DQUERYTYPE type, IDirect3DQuery9** pp) { m_calls.Record("CreateQuery", type, pp); return MakeOther("CreateQuery", pp); }

    //
    // What is in use. Only the last target, whatever its number, is remembered.
    //

    // Copies the pixels, if both have the same size
    static void Copy(IDirect3DSurface9* psource, IDirect3DSurface9* pdest)
    {
        FakeSurface9* pfrom = static_cast<FakeSurface9*>(psource);
        FakeSurface9* pto = static_cast<FakeSurface9*>(pdest);
        if (pfrom->m_bits.size() == pto->m_bits.size())
            pto->m_bits = pfrom->m_bits;
    }
    STDMETHOD(GetRenderTargetData)(IDirect3DSurface9* psource, IDirect3DSurface9* pdest) { m_calls.Record("GetRenderTargetData", psource, pdest); const HRESULT hr = m_calls.Result("GetRenderTargetData"); if (SUCCEEDED(hr)) Copy(psource, pdest); return hr; }
    STDMETHOD(StretchRect)(IDirect3DSurface9* psource, CONST RECT* prectSource, IDirect3DSurface9* pdest, CONST RECT* prectDest, D3DTEXTUREFILTERTYPE filter)
    {
        m_calls.Record("StretchRect", psource, prectSource, pdest, prectDest, filter);
        const HRESULT hr = m_calls.Result("StretchRect");
        if (SUCCEEDED(hr))
            Copy(psource, pdest);
        return hr;
    }
    STDMETHOD(SetRenderTarget)(DWORD index, IDirect3DSurface9* p) { m_calls.Record("SetRenderTarget", index, p); const HRESULT hr = m_calls.Result("SetRenderTarget"); if (SUCCEEDED(hr)) m_ptarget = p; return hr; }
    STDMETHOD(GetRenderTarget)(DWORD index, IDirect3DSurface9** pp) { m_calls.Record("GetRenderTarget", index, pp); return GiveUsed("GetRenderTarget", m_ptarget, pp); }
    STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9* p) { m_calls.Record("SetDepthStencilSurface", p); const HRESULT hr = m_calls.Result("SetDepthStencilSurface"); if (SUCCEEDED(hr)) m_pdepth = p; return hr; }
    STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface9** pp) { m_calls.Record("GetDepthStencilSurface", pp); return GiveUsed("GetDepthStencilSurface", m_pdepth, pp); }
    STDMETHOD(GetTexture)(DWORD stage, IDirect3DBaseTexture9** pp) { m_calls.Record("GetTexture", stage, pp); return GiveUsed("GetTexture", m_textures[stage], pp); }
    STDMETHOD(SetTexture)(DWORD stage, IDirect3DBaseTexture9* p) { m_calls.Record("SetTexture", stage, p); const HRESULT hr = m_calls.Result("SetTexture"); if (SUCCEEDED(hr)) m_textures[stage] = p; return hr; }
    STDMETHOD(SetStreamSource)(UINT number, IDirect3DVertexBuffer9* p, UINT offset, UINT stride) { m_calls.Record("SetStreamSource", number, p, offset, stride); const HRESULT hr = m_calls.Result("SetStreamSource"); if (SUCCEEDED(hr)) m_streams[number] = p; return hr; }
    STDMETHOD(GetStreamSource)(UINT number, IDirect3DVertexBuffer9** pp, UINT* poffset, UINT* pstride) { m_calls.Record("GetStreamSource", number, pp, poffset, pstride); m_calls.Fill(poffset); m_calls.Fill(pstride); return GiveUsed("GetStreamSource", m_streams[number], pp); }
    STDMETHOD(SetIndices)(IDirect3DIndexBuffer9* p) { m_calls.Record("SetIndices", p); const HRESULT hr = m_calls.Result("SetIndices"); if (SUCCEEDED(hr)) m_pindices = p; return hr; }
    STDMETHOD(GetIndices)(IDirect3DIndexBuffer9** pp) { m_calls.Record("GetIndices", pp); return GiveUsed("GetIndices", m_pindices, pp); }
    STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE type, UINT c, CONST void* p, UINT stride) { m_calls.Record("DrawPrimitiveUP", type, c, p, stride); return m_calls.Result("DrawPrimitiveUP"); }
    STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE type, UINT minIndex, UINT cVertices, UINT c, CONST void* pindices, D3DFORMAT format, CONST void* p, UINT stride) { m_calls.Record("DrawIndexedPrimitiveUP", type, minIndex, cVertices, c, pindices, format, p, stride); return m_calls.Result("DrawIndexedPrimitiveUP"); }

    //
    // The rest only write down the call
    //

    STDMETHOD(TestCooperativeLevel)() { m_calls.Record("TestCooperativeLevel"); return m_calls.Result("TestCooperativeLevel"); }
    STDMETHOD_(UINT, GetAvailableTextureMem)() { m_calls.Record("GetAvailableTextureMem"); return (UINT)41; }
    STDMETHOD(EvictManagedResources)() { m_calls.Record("EvictManagedResources"); return m_calls.Result("EvictManagedResources"); }
    STDMETHOD(GetDisplayMode)(UINT iSwapChain, D3DDISPLAYMODE* pMode) { m_calls.Record("GetDisplayMode", iSwapChain, pMode); m_calls.Fill(pMode); return m_calls.Result("GetDisplayMode"); }
    STDMETHOD(SetCursorProperties)(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap) { m_calls.Record("SetCursorProperties", XHotSpot, YHotSpot, pCursorBitmap); return m_calls.Result("SetCursorProperties"); }
    STDMETHOD_(void, SetCursorPosition)(int X, int Y, DWORD Flags) { m_calls.Record("SetCursorPosition", X, Y, Flags); }
    STDMETHOD_(BOOL, ShowCursor)(BOOL bShow) { m_calls.Record("ShowCursor", bShow); return (BOOL)46; }
    STDMETHOD_(UINT, GetNumberOfSwapChains)() { m_calls.Record("GetNumberOfSwapChains"); return (UINT)47; }
    STDMETHOD(Present)(CONST RECT* pSourceRect, CONST RECT* pDestRect, HWND hDestWindowOverride, CONST RGNDATA* pDirtyRegion) { m_calls.Record("Present", pSourceRect, pDestRect, hDestWindowOverride, pDirtyRegion); return m_calls.Result("Present"); }
    STDMETHOD(GetRasterStatus)(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus) { m_calls.Record("GetRasterStatus", iSwapChain, pRasterStatus); m_calls.Fill(pRasterStatus); return m_calls.Result("GetRasterStatus"); }
    STDMETHOD(SetDialogBoxMode)(BOOL bEnableDialogs) { m_calls.Record("SetDialogBoxMode", bEnableDialogs); return m_calls.Result("SetDialogBoxMode"); }
    STDMETHOD_(void, SetGammaRamp)(UINT iSwapChain, DWORD Flags, CONST D3DGAMMARAMP* pRamp) { m_calls.Record("SetGammaRamp", iSwapChain, Flags, pRamp); }
    STDMETHOD_(void, GetGammaRamp)(UINT iSwapChain, D3DGAMMARAMP* pRamp) { m_calls.Record("GetGammaRamp", iSwapChain, pRamp); m_calls.Fill(pRamp); }
    STDMETHOD(UpdateSurface)(IDirect3DSurface9* pSourceSurface, CONST RECT* pSourceRect, IDirect3DSurface9* pDestinationSurface, CONST POINT* pDestPoint) { m_calls.Record("UpdateSurface", pSourceSurface, pSourceRect, pDestinationSurface, pDestPoint); return m_calls.Result("UpdateSurface"); }
    STDMETHOD(UpdateTexture)(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture) { m_calls.Record("UpdateTexture", pSourceTexture, pDestinationTexture); return m_calls.Result("UpdateTexture"); }
    STDMETHOD(GetFrontBufferData)(UINT iSwapChain, IDirect3DSurface9* pDestSurface) { m_calls.Record("GetFrontBufferData", iSwapChain, pDestSurface); return m_calls.Result("GetFrontBufferData"); }
    STDMETHOD(ColorFill)(IDirect3DSurface9* pSurface, CONST RECT* pRect, D3DCOLOR color) { m_calls.Record("ColorFill", pSurface, pRect, color); return m_calls.Result("ColorFill"); }
    STDMETHOD(BeginScene)() { m_calls.Record("BeginScene"); return m_calls.Result("BeginScene"); }
    STDMETHOD(EndScene)() { m_calls.Record("EndScene"); return m_calls.Result("EndScene"); }
    STDMETHOD(Clear)(DWORD Count, CONST D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil) { m_calls.Record("Clear", Count, pRects, Flags, Color, Z, Stencil); return m_calls.Result("Clear"); }
    STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX* pMatrix) { m_calls.Record("SetTransform", State, pMatrix); return m_calls.Result("SetTransform"); }
    STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) { m_calls.Record("GetTransform", State, pMatrix); m_calls.Fill(pMatrix); return m_calls.Result("GetTransform"); }
    STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE arg0, CONST D3DMATRIX* arg1) { m_calls.Record("MultiplyTransform", arg0, arg1); return m_calls.Result("MultiplyTransform"); }
    STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* pViewport) { m_calls.Record("SetViewport", pViewport); return m_calls.Result("SetViewport"); }
    STDMETHOD(GetViewport)(D3DVIEWPORT9* pViewport) { m_calls.Record("GetViewport", pViewport); m_calls.Fill(pViewport); return m_calls.Result("GetViewport"); }
    STDMETHOD(SetMaterial)(CONST D3DMATERIAL9* pMaterial) { m_calls.Record("SetMaterial", pMaterial); return m_calls.Result("SetMaterial"); }
    STDMETHOD(GetMaterial)(D3DMATERIAL9* pMaterial) { m_calls.Record("GetMaterial", pMaterial); m_calls.Fill(pMaterial); return m_calls.Result("GetMaterial"); }
    STDMETHOD(SetLight)(DWORD Index, CONST D3DLIGHT9* arg1) { m_calls.Record("SetLight", Index, arg1); return m_calls.Result("SetLight"); }
    STDMETHOD(GetLight)(DWORD Index, D3DLIGHT9* arg1) { m_calls.Record("GetLight", Index, arg1); m_calls.Fill(arg1); return m_calls.Result("GetLight"); }
    STDMETHOD(LightEnable)(DWORD Index, BOOL Enable) { m_calls.Record("LightEnable", Index, Enable); return m_calls.Result("LightEnable"); }
    STDMETHOD(GetLightEnable)(DWORD Index, BOOL* pEnable) { m_calls.Record("GetLightEnable", Index, pEnable); m_calls.Fill(pEnable); return m_calls.Result("GetLightEnable"); }
    STDMETHOD(SetClipPlane)(DWORD Index, CONST float* pPlane) { m_calls.Record("SetClipPlane", Index, pPlane); return m_calls.Result("SetClipPlane"); }
    STDMETHOD(GetClipPlane)(DWORD Index, float* pPlane) { m_calls.Record("GetClipPlane", Index, pPlane); m_calls.Fill(pPlane); return m_calls.Result("GetClipPlane"); }
    STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE State, DWORD Value) { m_calls.Record("SetRenderState", State, Value); return m_calls.Result("SetRenderState"); }
    STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE State, DWORD* pValue) { m_calls.Record("GetRenderState", State, pValue); m_calls.Fill(pValue); return m_calls.Result("GetRenderState"); }
    STDMETHOD(BeginStateBlock)() { m_calls.Record("BeginStateBlock"); return m_calls.Result("BeginStateBlock"); }
    STDMETHOD(SetClipStatus)(CONST D3DCLIPSTATUS9* pClipStatus) { m_calls.Record("SetClipStatus", pClipStatus); return m_calls.Result("SetClipStatus"); }
    STDMETHOD(GetClipStatus)(D3DCLIPSTATUS9* pClipStatus) { m_calls.Record("GetClipStatus", pClipStatus); m_calls.Fill(pClipStatus); return m_calls.Result("GetClipStatus"); }
    STDMETHOD(GetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) { m_calls.Record("GetTextureStageState", Stage, Type, pValue); m_calls.Fill(pValue); return m_calls.Result("GetTextureStageState"); }
    STDMETHOD(SetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) { m_calls.Record("SetTextureStageState", Stage, Type, Value); return m_calls.Result("SetTextureStageState"); }
    STDMETHOD(GetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue) { m_calls.Record("GetSamplerState", Sampler, Type, pValue); m_calls.Fill(pValue); return m_calls.Result("GetSamplerState"); }
    STDMETHOD(SetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) { m_calls.Record("SetSamplerState", Sampler, Type, Value); return m_calls.Result("SetSamplerState"); }
    STDMETHOD(ValidateDevice)(DWORD* pNumPasses) { m_calls.Record("ValidateDevice", pNumPasses); m_calls.Fill(pNumPasses); return m_calls.Result("ValidateDevice"); }
    STDMETHOD(SetPaletteEntries)(UINT PaletteNumber, CONST PALETTEENTRY* pEntries) { m_calls.Record("SetPaletteEntries", PaletteNumber, pEntries); return m_calls.Result("SetPaletteEntries"); }
    STDMETHOD(GetPaletteEntries)(UINT PaletteNumber, PALETTEENTRY* pEntries) { m_calls.Record("GetPaletteEntries", PaletteNumber, pEntries); m_calls.Fill(pEntries); return m_calls.Result("GetPaletteEntries"); }
    STDMETHOD(SetCurrentTexturePalette)(UINT PaletteNumber) { m_calls.Record("SetCurrentTexturePalette", PaletteNumber); return m_calls.Result("SetCurrentTexturePalette"); }
    STDMETHOD(GetCurrentTexturePalette)(UINT * PaletteNumber) { m_calls.Record("GetCurrentTexturePalette", PaletteNumber); m_calls.Fill(PaletteNumber); return m_calls.Result("GetCurrentTexturePalette"); }
    STDMETHOD(SetScissorRect)(CONST RECT* pRect) { m_calls.Record("SetScissorRect", pRect); return m_calls.Result("SetScissorRect"); }
    STDMETHOD(GetScissorRect)(RECT* pRect) { m_calls.Record("GetScissorRect", pRect); m_calls.Fill(pRect); return m_calls.Result("GetScissorRect"); }
    STDMETHOD(SetSoftwareVertexProcessing)(BOOL bSoftware) { m_calls.Record("SetSoftwareVertexProcessing", bSoftware); return m_calls.Result("SetSoftwareVertexProcessing"); }
    STDMETHOD_(BOOL, GetSoftwareVertexProcessing)() { m_calls.Record("GetSoftwareVertexProcessing"); return (BOOL)40; }
    STDMETHOD(SetNPatchMode)(float nSegments) { m_calls.Record("SetNPatchMode", nSegments); return m_calls.Result("SetNPatchMode"); }
    STDMETHOD_(float, GetNPatchMode)() { m_calls.Record("GetNPatchMode"); return (float)42; }
    STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) { m_calls.Record("DrawPrimitive", PrimitiveType, StartVertex, PrimitiveCount); return m_calls.Result("DrawPrimitive"); }
    STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE arg0, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount) { m_calls.Record("DrawIndexedPrimitive", arg0, BaseVertexIndex, MinVertexIndex, NumVertices, startIndex, primCount); return m_calls.Result("DrawIndexedPrimitive"); }
    STDMETHOD(ProcessVertices)(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags) { m_calls.Record("ProcessVertices", SrcStartIndex, DestIndex, VertexCount, pDestBuffer, pVertexDecl, Flags); return m_calls.Result("ProcessVertices"); }
    STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9* pDecl) { m_calls.Record("SetVertexDeclaration", pDecl); return m_calls.Result("SetVertexDeclaration"); }
    STDMETHOD(SetFVF)(DWORD FVF) { m_calls.Record("SetFVF", FVF); return m_calls.Result("SetFVF"); }
    STDMETHOD(GetFVF)(DWORD* pFVF) { m_calls.Record("GetFVF", pFVF); m_calls.Fill(pFVF); return m_calls.Result("GetFVF"); }
    STDMETHOD(SetVertexShader)(IDirect3DVertexShader9* pShader) { m_calls.Record("SetVertexShader", pShader); return m_calls.Result("SetVertexShader"); }
    STDMETHOD(SetVertexShaderConstantF)(UINT StartRegister, CONST float* pConstantData, UINT Vector4fCount) { m_calls.Record("SetVertexShaderConstantF", StartRegister, pConstantData, Vector4fCount); return m_calls.Result("SetVertexShaderConstantF"); }
    STDMETHOD(GetVertexShaderConstantF)(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { m_calls.Record("GetVertexShaderConstantF", StartRegister, pConstantData, Vector4fCount); m_calls.Fill(pConstantData); return m_calls.Result("GetVertexShaderConstantF"); }
    STDMETHOD(SetVertexShaderConstantI)(UINT StartRegister, CONST int* pConstantData, UINT Vector4iCount) { m_calls.Record("SetVertexShaderConstantI", StartRegister, pConstantData, Vector4iCount); return m_calls.Result("SetVertexShaderConstantI"); }
    STDMETHOD(GetVertexShaderConstantI)(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { m_calls.Record("GetVertexShaderConstantI", StartRegister, pConstantData, Vector4iCount); m_calls.Fill(pConstantData); return m_calls.Result("GetVertexShaderConstantI"); }
    STDMETHOD(SetVertexShaderConstantB)(UINT StartRegister, CONST BOOL* pConstantData, UINT BoolCount) { m_calls.Record("SetVertexShaderConstantB", StartRegister, pConstantData, BoolCount); return m_calls.Result("SetVertexShaderConstantB"); }
    STDMETHOD(GetVertexShaderConstantB)(UINT StartRegister, BOOL* pConstantData, UINT BoolCount) { m_calls.Record("GetVertexShaderConstantB", StartRegister, pConstantData, BoolCount); m_calls.Fill(pConstantData); return m_calls.Result("GetVertexShaderConstantB"); }
    STDMETHOD(SetStreamSourceFreq)(UINT StreamNumber, UINT Setting) { m_calls.Record("SetStreamSourceFreq", StreamNumber, Setting); return m_calls.Result("SetStreamSourceFreq"); }
    STDMETHOD(GetStreamSourceFreq)(UINT StreamNumber, UINT* pSetting) { m_calls.Record("GetStreamSourceFreq", StreamNumber, pSetting); m_calls.Fill(pSetting); return m_calls.Result("GetStreamSourceFreq"); }
    STDMETHOD(SetPixelShader)(IDirect3DPixelShader9* pShader) { m_calls.Record("SetPixelShader", pShader); return m_calls.Result("SetPixelShader"); }
    STDMETHOD(SetPixelShaderConstantF)(UINT StartRegister, CONST float* pConstantData, UINT Vector4fCount) { m_calls.Record("SetPixelShaderConstantF", StartRegister, pConstantData, Vector4fCount); return m_calls.Result("SetPixelShaderConstantF"); }
    STDMETHOD(GetPixelShaderConstantF)(UINT StartRegister, float* pConstantData, UINT Vector4fCount) { m_calls.Record("GetPixelShaderConstantF", StartRegister, pConstantData, Vector4fCount); m_calls.Fill(pConstantData); return m_calls.Result("GetPixelShaderConstantF"); }
    STDMETHOD(SetPixelShaderConstantI)(UINT StartRegister, CONST int* pConstantData, UINT Vector4iCount) { m_calls.Record("SetPixelShaderConstantI", StartRegister, pConstantData, Vector4iCount); return m_calls.Result("SetPixelShaderConstantI"); }
    STDMETHOD(GetPixelShaderConstantI)(UINT StartRegister, int* pConstantData, UINT Vector4iCount) { m_calls.Record("GetPixelShaderConstantI", StartRegister, pConstantData, Vector4iCount); m_calls.Fill(pConstantData); return m_calls.Result("GetPixelShaderConstantI"); }
    STDMETHOD(SetPixelShaderConstantB)(UINT StartRegister, CONST BOOL* pConstantData, UINT BoolCount) { m_calls.Record("SetPixelShaderConstantB", StartRegister, pConstantData, BoolCount); return m_calls.Result("SetPixelShaderConstantB"); }
    STDMETHOD(GetPixelShaderConstantB)(UINT StartRegister, BOOL* pConstantData, UINT BoolCount) { m_calls.Record("GetPixelShaderConstantB", StartRegister, pConstantData, BoolCount); m_calls.Fill(pConstantData); return m_calls.Result("GetPixelShaderConstantB"); }
    STDMETHOD(DrawRectPatch)(UINT Handle, CONST float* pNumSegs, CONST D3DRECTPATCH_INFO* pRectPatchInfo) { m_calls.Record("DrawRectPatch", Handle, pNumSegs, pRectPatchInfo); return m_calls.Result("DrawRectPatch"); }
    STDMETHOD(DrawTriPatch)(UINT Handle, CONST float* pNumSegs, CONST D3DTRIPATCH_INFO* pTriPatchInfo) { m_calls.Record("DrawTriPatch", Handle, pNumSegs, pTriPatchInfo); return m_calls.Result("DrawTriPatch"); }
    STDMETHOD(DeletePatch)(UINT Handle) { m_calls.Record("DeletePatch", Handle); return m_calls.Result("DeletePatch"); }

private:
    const BYTE                  m_unwritten;
    std::vector<FakeTexture9*>  m_known;

    FakeTexture9* dynamic_cast_texture(FakeObject* p) const     // there is no RTTI
    {
        for (FakeTexture9* ptexture : m_known) {
            if (static_cast<FakeObject*>(ptexture) == p)
                return ptexture;
        }
        return nullptr;
    }
};

template<class I>
ULONG FakeResource<I>::Count(int change)
{
    if (m_refs == 0 && change > 0)
        ++m_pdevice->m_refs;
    m_refs += change;
    if (m_refs == 0 && change < 0)
        --m_pdevice->m_refs;
    return m_refs;
}

template<class I>
HRESULT STDMETHODCALLTYPE FakeResource<I>::GetDevice(IDirect3DDevice9** pp)
{
    m_calls.Record("GetDevice", (IUnknown*)this, pp);
    const HRESULT hr = m_calls.Result("GetDevice");
    if (SUCCEEDED(hr)) {
        ++m_pdevice->m_refs;
        *pp = m_pdevice;
    }
    return hr;
}

inline FakeSurface9::FakeSurface9(FakeCalls& calls, FakeDevice9* pdevice, UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, FakeTexture9* ptexture) :
    FakeResource<IDirect3DSurface9>(calls, pdevice), m_desc(), m_ptexture(ptexture), m_pitch((int)width * 4 + 16)
{
    m_desc.Format = format;
    m_desc.Type = D3DRTYPE_SURFACE;
    m_desc.Pool = D3DPOOL_MANAGED;
    m_desc.MultiSampleType = smoothing;
    m_desc.Width = width;
    m_desc.Height = height;
    if (width <= 4096 && height <= 4096) {
        m_bits.assign(m_pitch * height, pdevice->GetUnwritten());
        for (UINT y = 0; y < height; ++y)
            memset(m_bits.data() + y * m_pitch, 0, width * 4);
    }
}

inline ULONG FakeSurface9::Count(int change)
{
    return m_ptexture ? m_ptexture->Count(change) : FakeResource<IDirect3DSurface9>::Count(change);
}

inline HRESULT STDMETHODCALLTYPE FakeSurface9::GetContainer(REFIID riid, void** ppv)
{
    m_calls.Record("GetContainer", (IUnknown*)this, riid, ppv);
    const HRESULT hr = m_calls.Result("GetContainer");
    if (FAILED(hr))
        return hr;
    if (m_ptexture && m_ptexture->Implements(riid)) {
        m_ptexture->Count(1);
        *ppv = static_cast<IDirect3DTexture9*>(m_ptexture);
        return hr;
    }
    if (!m_ptexture && (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DDevice9))) {
        ++m_pdevice->m_refs;
        *ppv = static_cast<IDirect3DDevice9*>(m_pdevice);
        return hr;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
}

inline FakeTexture9::FakeTexture9(FakeCalls& calls, FakeDevice9* pdevice, UINT width, UINT height, UINT levels, D3DFORMAT format) :
    FakeResource<IDirect3DTexture9>(calls, pdevice)
{
    do {
        m_levels.push_back(std::unique_ptr<FakeSurface9>(new FakeSurface9(calls, pdevice, width, height, format, D3DMULTISAMPLE_NONE, this)));
        if (width == 1 && height == 1)
            break;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    } while (levels == 0 || m_levels.size() < levels);
}
