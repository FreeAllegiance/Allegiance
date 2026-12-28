#pragma once

// A pretend IDirect3D9 for tests: what the game asks before it has a device, and what makes the device. It writes its calls to the
// same log as the device's (see LoggingDevice9.h), in the order they happen, and hands out a FakeDevice9 that is logged as well.
//
// While one of these exists, Direct3DCreate9 returns it, also to the engine. Without one, tests get the real Direct3D.

#include <LoggingDevice9.h>
#include "fakedevice9.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct FakeCard {
    std::string                                 strName = "Made-up card";
    DWORD                                       vendor = 0x1234, device = 0x5678;
    std::map<D3DFORMAT, std::vector<D3DDISPLAYMODE>> modes;
    D3DDISPLAYMODE                              desktop = { 1920, 1080, 60, D3DFMT_X8R8G8B8 };
    std::set<D3DDEVTYPE>                        refusedTypes;           // CheckDeviceType, CheckDeviceMultiSampleType and GetDeviceCaps fail for these
    std::set<D3DFORMAT>                         refusedScreenFormats;   // and for a back buffer of these
    std::set<D3DFORMAT>                         refusedFormats;         // CheckDeviceFormat and CheckDepthStencilMatch fail for these
    std::set<D3DMULTISAMPLE_TYPE>               refusedSmoothing;
    bool                                        bWindows = true;        // it can show a mode in a window
};

class FakeDirect3D9 : public IDirect3D9 {
public:
    std::shared_ptr<DeviceLogOutput>    m_poutput;
    FakeDevice9&                        m_device;       // what CreateDevice hands out
    DeviceLog                           m_log;
    bool                                m_bWrap = true; // false: the device isn't logged, for tests of -d3dlog
    std::vector<FakeCard>               m_cards;
    std::vector<HRESULT>                m_results;      // of the next calls of CreateDevice. After those, it works
    ULONG                               m_refs = 0;

    FakeDirect3D9(const std::shared_ptr<DeviceLogOutput>& poutput, FakeDevice9& device);
    ~FakeDirect3D9();

    static FakeDirect3D9* Current();

    STDMETHOD(QueryInterface)(REFIID riid, void** ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD(RegisterSoftwareDevice)(void* pfunction);
    STDMETHOD_(UINT, GetAdapterCount)();
    STDMETHOD(GetAdapterIdentifier)(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* p);
    STDMETHOD_(UINT, GetAdapterModeCount)(UINT adapter, D3DFORMAT format);
    STDMETHOD(EnumAdapterModes)(UINT adapter, D3DFORMAT format, UINT mode, D3DDISPLAYMODE* p);
    STDMETHOD(GetAdapterDisplayMode)(UINT adapter, D3DDISPLAYMODE* p);
    STDMETHOD(CheckDeviceType)(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT backBuffer, BOOL bWindowed);
    STDMETHOD(CheckDeviceFormat)(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT format);
    STDMETHOD(CheckDeviceMultiSampleType)(UINT adapter, D3DDEVTYPE type, D3DFORMAT format, BOOL bWindowed, D3DMULTISAMPLE_TYPE smoothing, DWORD* pqualities);
    STDMETHOD(CheckDepthStencilMatch)(UINT adapter, D3DDEVTYPE type, D3DFORMAT screen, D3DFORMAT target, D3DFORMAT depth);
    STDMETHOD(CheckDeviceFormatConversion)(UINT adapter, D3DDEVTYPE type, D3DFORMAT source, D3DFORMAT target);
    STDMETHOD(GetDeviceCaps)(UINT adapter, D3DDEVTYPE type, D3DCAPS9* p);
    STDMETHOD_(HMONITOR, GetAdapterMonitor)(UINT adapter);
    STDMETHOD(CreateDevice)(UINT adapter, D3DDEVTYPE type, HWND hwnd, DWORD flags, D3DPRESENT_PARAMETERS* pparams, IDirect3DDevice9** ppdevice);

private:
    HRESULT Write(const char* szMethod, const std::string& strArguments, HRESULT hr);
};
