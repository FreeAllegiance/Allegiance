#include "fakedirect3d9.h"

#include <stdio.h>
#include <string.h>

namespace {
    FakeDirect3D9* g_pcurrent = nullptr;

    std::string Hex(DWORD value)
    {
        char sz[16];
        sprintf_s(sz, "0x%x", (unsigned int)value);
        return sz;
    }
    // Direct3D's numbers of formats: 22 is X8R8G8B8, 23 R5G6B5, 75 D24S8, 77 D24X8, 80 D16
    std::string Number(DWORD value) { return std::to_string((unsigned long)value); }
}

// Direct3D's own function, for the whole test program. d3d9.lib isn't asked for a function that is already there.
extern "C" IDirect3D9* WINAPI Direct3DCreate9(UINT version)
{
    if (g_pcurrent) {
        g_pcurrent->m_poutput->Write("Direct3DCreate9(" + Number(version) + ")");
        ++g_pcurrent->m_refs;
        return g_pcurrent;
    }
    typedef IDirect3D9* (WINAPI *CreateFunction)(UINT);
    static const CreateFunction s_pfnCreate = []() -> CreateFunction {
        const HMODULE hmodule = LoadLibraryExA("d3d9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return hmodule ? (CreateFunction)GetProcAddress(hmodule, "Direct3DCreate9") : nullptr;
    }();
    return s_pfnCreate ? s_pfnCreate(version) : nullptr;
}

FakeDirect3D9::FakeDirect3D9(const std::shared_ptr<DeviceLogOutput>& poutput, FakeDevice9& device) :
    m_poutput(poutput), m_device(device), m_log(poutput, 1), m_cards(1)
{
    g_pcurrent = this;
}

FakeDirect3D9::~FakeDirect3D9() { g_pcurrent = nullptr; }

FakeDirect3D9* FakeDirect3D9::Current() { return g_pcurrent; }

HRESULT FakeDirect3D9::Write(const char* szMethod, const std::string& strArguments, HRESULT hr)
{
    m_poutput->Write(std::string("d3d.") + szMethod + "(" + strArguments + ") -> " + (hr == S_OK ? "S_OK" : Hex(hr)));
    return hr;
}

HRESULT FakeDirect3D9::QueryInterface(REFIID, void** ppv)
{
    *ppv = nullptr;
    return Write("QueryInterface", "", E_NOINTERFACE);
}

ULONG FakeDirect3D9::AddRef()
{
    m_poutput->Write("d3d.AddRef() -> " + Number(++m_refs));
    return m_refs;
}

ULONG FakeDirect3D9::Release()
{
    m_poutput->Write("d3d.Release() -> " + Number(--m_refs));
    return m_refs;
}

// Not in the log: the engine calls it only on a PC that has the software renderer's file
HRESULT FakeDirect3D9::RegisterSoftwareDevice(void*) { return D3DERR_INVALIDCALL; }

UINT FakeDirect3D9::GetAdapterCount()
{
    Write("GetAdapterCount", "", S_OK);
    return (UINT)m_cards.size();
}

HRESULT FakeDirect3D9::GetAdapterIdentifier(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* p)
{
    memset(p, 0, sizeof(*p));
    if (adapter >= m_cards.size())
        return Write("GetAdapterIdentifier", Number(adapter) + ", " + Hex(flags), D3DERR_INVALIDCALL);
    strcpy_s(p->Description, m_cards[adapter].strName.c_str());
    p->VendorId = m_cards[adapter].vendor;
    p->DeviceId = m_cards[adapter].device;
    return Write("GetAdapterIdentifier", Number(adapter) + ", " + Hex(flags), S_OK);
}

UINT FakeDirect3D9::GetAdapterModeCount(UINT adapter, D3DFORMAT format)
{
    Write("GetAdapterModeCount", Number(adapter) + ", format=" + Number(format), S_OK);
    return adapter < m_cards.size() ? (UINT)m_cards[adapter].modes[format].size() : 0;
}

HRESULT FakeDirect3D9::EnumAdapterModes(UINT adapter, D3DFORMAT format, UINT mode, D3DDISPLAYMODE* p)
{
    const bool bFound = adapter < m_cards.size() && mode < m_cards[adapter].modes[format].size();
    if (bFound)
        *p = m_cards[adapter].modes[format][mode];
    return Write("EnumAdapterModes", Number(adapter) + ", format=" + Number(format) + ", " + Number(mode), bFound ? S_OK : D3DERR_INVALIDCALL);
}

HRESULT FakeDirect3D9::GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* p)
{
    if (adapter < m_cards.size())
        *p = m_cards[adapter].desktop;
    return Write("GetAdapterDisplayMode", Number(adapter), adapter < m_cards.size() ? S_OK : D3DERR_INVALIDCALL);
}

HRESULT FakeDirect3D9::CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT backBuffer, BOOL bWindowed)
{
    const FakeCard& card = m_cards.at(adapter);
    const bool bYes = !card.refusedTypes.count(type) && !card.refusedScreenFormats.count(backBuffer) && (card.bWindows || !bWindowed);
    return Write("CheckDeviceType", Number(adapter) + ", type=" + Number(type) + ", screen=" + Number(screen) + ", back buffer=" +
        Number(backBuffer) + ", windowed=" + Number(bWindowed), bYes ? S_OK : D3DERR_NOTAVAILABLE);
}

HRESULT FakeDirect3D9::CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT format)
{
    return Write("CheckDeviceFormat", Number(adapter) + ", type=" + Number(type) + ", screen=" + Number(screen) + ", usage=" + Hex(usage) +
        ", resource=" + Number(resource) + ", format=" + Number(format), m_cards.at(adapter).refusedFormats.count(format) ? D3DERR_NOTAVAILABLE : S_OK);
}

HRESULT FakeDirect3D9::CheckDeviceMultiSampleType(UINT adapter, D3DDEVTYPE type, D3DFORMAT format, BOOL bWindowed, D3DMULTISAMPLE_TYPE smoothing, DWORD* pqualities)
{
    const bool bYes = !m_cards.at(adapter).refusedSmoothing.count(smoothing) && !m_cards.at(adapter).refusedTypes.count(type);
    if (pqualities)
        *pqualities = bYes ? 1 : 0;
    return Write("CheckDeviceMultiSampleType", Number(adapter) + ", type=" + Number(type) + ", format=" + Number(format) + ", windowed=" +
        Number(bWindowed) + ", smoothing=" + Number(smoothing), bYes ? S_OK : D3DERR_NOTAVAILABLE);
}

HRESULT FakeDirect3D9::CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT target, D3DFORMAT depth)
{
    return Write("CheckDepthStencilMatch", Number(adapter) + ", type=" + Number(type) + ", screen=" + Number(screen) + ", target=" +
        Number(target) + ", depth=" + Number(depth), m_cards.at(adapter).refusedFormats.count(depth) ? D3DERR_NOTAVAILABLE : S_OK);
}

HRESULT FakeDirect3D9::CheckDeviceFormatConversion(UINT adapter, D3DDEVTYPE type, D3DFORMAT source, D3DFORMAT target)
{
    return Write("CheckDeviceFormatConversion", Number(adapter) + ", type=" + Number(type) + ", source=" + Number(source) + ", target=" + Number(target), S_OK);
}

HRESULT FakeDirect3D9::GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS9* p)
{
    const bool bYes = adapter < m_cards.size() && !m_cards[adapter].refusedTypes.count(type);
    if (bYes)
        *p = m_device.m_caps;
    return Write("GetDeviceCaps", Number(adapter) + ", type=" + Number(type), bYes ? S_OK : D3DERR_NOTAVAILABLE);
}

HMONITOR FakeDirect3D9::GetAdapterMonitor(UINT adapter)
{
    Write("GetAdapterMonitor", Number(adapter), S_OK);
    return nullptr;
}

HRESULT FakeDirect3D9::CreateDevice(UINT adapter, D3DDEVTYPE type, HWND hwnd, DWORD flags, D3DPRESENT_PARAMETERS* pparams, IDirect3DDevice9** ppdevice)
{
    HRESULT hr = S_OK;
    if (!m_results.empty()) {
        hr = m_results.front();
        m_results.erase(m_results.begin());
    }
    const D3DPRESENT_PARAMETERS& p = *pparams;
    Write("CreateDevice", Number(adapter) + ", type=" + Number(type) + ", window=" + Hex((DWORD)(ULONG_PTR)hwnd) + ", flags=" + Hex(flags) + ", " +
        Number(p.BackBufferWidth) + "x" + Number(p.BackBufferHeight) + ", format=" + Number(p.BackBufferFormat) + ", back buffers=" +
        Number(p.BackBufferCount) + ", smoothing=" + Number(p.MultiSampleType) + "/" + Number(p.MultiSampleQuality) + ", swap=" +
        Number(p.SwapEffect) + ", its window=" + Hex((DWORD)(ULONG_PTR)p.hDeviceWindow) + ", windowed=" + Number(p.Windowed) + ", depth=" +
        Number(p.EnableAutoDepthStencil) + "/" + Number(p.AutoDepthStencilFormat) + ", its flags=" + Hex(p.Flags) + ", rate=" +
        Number(p.FullScreen_RefreshRateInHz) + ", interval=" + Hex(p.PresentationInterval), hr);
    *ppdevice = nullptr;
    if (FAILED(hr))
        return hr;
    m_device.m_ptarget = m_device.m_pbackBuffer = m_device.Keep(new FakeSurface9(m_device.m_calls, &m_device, p.BackBufferWidth, p.BackBufferHeight,
        p.BackBufferFormat, p.MultiSampleType, nullptr));
    m_device.m_pdepth = m_device.Keep(new FakeSurface9(m_device.m_calls, &m_device, p.BackBufferWidth, p.BackBufferHeight,
        p.AutoDepthStencilFormat, p.MultiSampleType, nullptr));
    *ppdevice = m_bWrap ? m_log.Wrap(&m_device, *pparams) : &m_device;
    return hr;
}
