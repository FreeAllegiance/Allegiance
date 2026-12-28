// BackendDX9's part for the screen: the card, the device, its size and settings, frames, and a lost card. It was in CD3DDevice9, and
// makes the same calls in the same order.
//
// What it knows about the device is still in CD3DDevice9 (m_sD3DDev9), and so is what was picked for it before the start
// (m_sDevSetupParams): the formats, the monitor and the filters are read from there.

#include "BackendDX9.h"

#include <zassert.h>

#include "D3DDevice9.h"
#include "DrawBatch.h"
#include "DeviceModesDX9.h"
#include "LogFile.h"
#include "VBIBManager.h"
#include "VRAMManager.h"

namespace {
    void UseSoftwareRenderer(IDirect3D9* pD3D9, CLogFile& log)
    {
        HMODULE hRast = LoadLibrary("rgb9rast.dll");
        if (hRast == 0) {
            hRast = LoadLibrary("rgb9rast_1.dll");
            if (hRast == 0)
                hRast = LoadLibrary("rgb9rast_2.dll");
        }
        if (hRast == 0) {
            log.OutputString("SW Rasterizer failed to load.\n");
            return;
        }
        FARPROC D3D9GetSWInfo = GetProcAddress(hRast, "D3D9GetSWInfo");
        if (pD3D9->RegisterSoftwareDevice((void*)D3D9GetSWInfo) == D3D_OK)
            log.OutputString("DX registered the SW Rasterizer.\n");
        else
            log.OutputString("DX did not register the SW Rasterizer!\n");
    }

    // For the last chance: any format the card can show. 0 if there is none
    D3DFORMAT GetValidBackBufferFormat(IDirect3D9* pD3D9, bool bWindowed, CLogFile& log)
    {
        const D3DFORMAT formats[] = {
            D3DFMT_A2R10G10B10, D3DFMT_X8R8G8B8,
            D3DFMT_X1R5G5B5, D3DFMT_R5G6B5,         // windowed and fullscreen
            D3DFMT_A8R8G8B8, D3DFMT_A1R5G5B5        // windowed only
        };
        for (D3DFORMAT format : formats) {
            if (SUCCEEDED(pD3D9->CheckDeviceType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, format, format, bWindowed))) {
                log.OutputStringV("GetValidBackBufferFormat: Found format: %x\n", format);
                return format;
            }
        }
        log.OutputString("GetValidBackBufferFormat: No valid format found!\n");
        return (D3DFORMAT)0;
    }

    D3DFORMAT GetValidDepthStencilFormat(IDirect3D9* pD3D9, UINT adapter, D3DFORMAT backBufferFormat, CLogFile& log)
    {
        const D3DFORMAT formats[] = {
            D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16,
            D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D15S1,
            D3DFMT_D15S1, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D32, D3DFMT_D24X8,
            D3DFMT_D16, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D24X4S4
        };
        for (D3DFORMAT format : formats) {
            if (SUCCEEDED(pD3D9->CheckDeviceFormat(adapter, D3DDEVTYPE_HAL, backBufferFormat, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, format))) {
                log.OutputStringV("GetValidDepthStencilFormat: Found valid depth stencil format: %x\n", format);
                return format;
            }
        }
        log.OutputString("GetValidDepthStencilFormat: No valid depth stencil format found!\n");
        return (D3DFORMAT)0;
    }
}

//
// What the cards can do. CD3DDeviceModeData asks them, and is only used here.
//

bool BackendDX9::GetChoices(uint32_t adapter, ScreenChoices& result)
{
    if (m_pmodes == nullptr) {
        CLogFile log("ScreenChoices.log");
        StartChoosing(log);
        const bool bResult = GetChoices(adapter, result);
        EndChoosing();
        return bResult;
    }

    result = ScreenChoices();
    if (!m_pmodes->IsValid() || adapter >= (uint32_t)m_pmodes->GetDeviceCount())
        return false;
    const int count = m_pmodes->GetTotalResolutionCount(adapter);
    for (int i = 0; i < count; ++i) {
        int width, height, rate;
        D3DFORMAT format, desktopFormat;
        HMONITOR hmonitor;
        m_pmodes->GetResolutionDetails(adapter, i, &width, &height, &rate, &format, &desktopFormat, &hmonitor);
        ScreenMode mode;
        mode.width = width;
        mode.height = height;
        mode.refreshRate = rate;
        mode.format = GetTextureFormat(format);
        result.modes.push_back(mode);
        result.desktopFormat = GetTextureFormat(desktopFormat);
    }
    return count > 0;
}

// Also asked while the game runs, so it looks at nothing else
bool BackendDX9::CanSmooth(uint32_t adapter, TextureFormat format, bool bWindowed, uint32_t samples)
{
    IDirect3D9* pD3D9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (pD3D9 == nullptr)
        return false;
    const bool bResult = pD3D9->CheckDeviceMultiSampleType(adapter, D3DDEVTYPE_HAL, GetD3DFormat(format), bWindowed,
        (D3DMULTISAMPLE_TYPE)samples, NULL) == D3D_OK;
    pD3D9->Release();
    return bResult;
}

void BackendDX9::StartChoosing(CLogFile& log)
{
    ZAssert(m_pmodes == nullptr);
    m_pmodes = new CD3DDeviceModeData(800, 600, &log);      // the smallest size the engine allows
    m_pchoosingLog = &log;
}

void BackendDX9::EndChoosing()
{
    delete m_pmodes;
    m_pmodes = nullptr;
    m_pchoosingLog = nullptr;
}

void BackendDX9::GetSizes(uint32_t adapter, uint32_t mode, std::vector<ScreenMode>& sizes)
{
    int count, selected;
    CD3DDeviceModeData::SVideoResolution* presolutions;
    m_pmodes->GetRelatedResolutions(adapter, mode, &count, &selected, &presolutions);
    sizes.resize(count);
    for (int i = 0; i < count; ++i) {
        sizes[i].width = presolutions[i].iWidth;
        sizes[i].height = presolutions[i].iHeight;
        sizes[i].refreshRate = presolutions[i].iFreq;
    }
    delete[] presolutions;
}

bool BackendDX9::PrepareStart(const ScreenSettings& settings, uint32_t mode)
{
    CLogFile& log = *m_pchoosingLog;
    auto& setup = CD3DDevice9::Get()->m_sDevSetupParams;

    int width, height, rate;
    D3DFORMAT format, desktopFormat;
    HMONITOR hmonitor = NULL;
    m_pmodes->GetResolutionDetails(settings.adapter, 0, &width, &height, &rate, &format, &desktopFormat, &hmonitor);

    log.OutputString("\nUser selected values:\n");
    log.OutputStringV("AD %d   MON 0x%08x   WIN %d   VSYNC %d\n", settings.adapter, hmonitor, settings.bWindowed, settings.bVSync);

    setup.iAdapterID = settings.adapter;
    setup.hMonitor = hmonitor;
    setup.monitorInfo.cbSize = sizeof(MONITORINFOEX);
    setup.bRunWindowed = settings.bWindowed;
    setup.bWaitForVSync = settings.bVSync;
    // It counts smoothing in steps: none, 2, 4, 6, 8, 16
    m_pmodes->GetModeParams(&setup, settings.adapter, mode, settings.smoothing == 16 ? 5 : settings.smoothing / 2, &log);
    setup.sFullScreenMode.mode.RefreshRate = settings.refreshRate;

    if (!GetMonitorInfo(hmonitor, &setup.monitorInfo)) {
        log.OutputString("ERROR: failed to get valid monitor info.\n");
        return false;
    }
    setup.iWindowOffsetX = setup.monitorInfo.rcMonitor.left;
    setup.iWindowOffsetY = setup.monitorInfo.rcMonitor.top;
    log.OutputStringV("Window offset: %d  %d\n", setup.iWindowOffsetX, setup.iWindowOffsetY);
    return true;
}

//
// Starting
//

HRESULT BackendDX9::CreateD3D9(CLogFile& log)
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    device.pD3D9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (device.pD3D9 == nullptr) {
        ZAssert(false);
        log.OutputString("Direct3DCreate9 failed.\n");
        return E_FAIL;
    }
    UseSoftwareRenderer(device.pD3D9, log);
    log.OutputString("Direct3DCreate9 succeeded.\n");
    return D3D_OK;
}

bool BackendDX9::Start(void* hwnd, const ScreenSettings& settings, CLogFile* plog)
{
    if (plog == nullptr) {
        CLogFile log("DeviceCreation.log");
        return Start(hwnd, settings, &log);
    }
    CD3DDevice9* pengine = CD3DDevice9::Get();
    CLogFile& log = *plog;
    if (!pengine->m_sD3DDev9.bInitialised)
        pengine->Initialise(&log);
    if (pengine->m_sD3DDev9.pD3D9 == nullptr && FAILED(CreateD3D9(log)))
        return false;
    return StartD3D((HWND)hwnd, settings, log) == D3D_OK;
}

HRESULT BackendDX9::StartD3D(HWND hwnd, const ScreenSettings& settings, CLogFile& log)
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    auto& device = pengine->m_sD3DDev9;
    auto& setup = pengine->m_sDevSetupParams;

    // The older code reads them there
    setup.iAdapterID = settings.adapter;
    setup.bRunWindowed = settings.bWindowed;
    setup.bWaitForVSync = settings.bVSync;
    setup.bAutoGenMipmap = settings.bSmallVersions;
    StoreLargestTexture(settings.largestTexture);
    device.pCurrentMode = settings.bWindowed ? &setup.sWindowedMode : &setup.sFullScreenMode;
    device.pCurrentMode->mode.Width = settings.width;
    device.pCurrentMode->mode.Height = settings.height;
    if (device.pCurrentMode->d3dMultiSampleSetting != (D3DMULTISAMPLE_TYPE)settings.smoothing) {
        device.pCurrentMode->d3dMultiSampleSetting = (D3DMULTISAMPLE_TYPE)settings.smoothing;
        setup.bAntiAliased = settings.smoothing != 0;
    }

    device.hParentWindow = hwnd;

    D3DPRESENT_PARAMETERS& params = device.d3dPresParams;
    memset(&params, 0, sizeof(params));
    params.AutoDepthStencilFormat = device.pCurrentMode->fmtDepthStencil;
    params.EnableAutoDepthStencil = TRUE;
    params.BackBufferCount = 1;
    params.hDeviceWindow = hwnd;
    params.Windowed = settings.bWindowed;
    params.BackBufferFormat = device.pCurrentMode->mode.Format;
    params.BackBufferWidth = settings.width;
    params.BackBufferHeight = settings.height;
    if (settings.smoothing == 0) {
        params.SwapEffect = D3DSWAPEFFECT_FLIP;
        params.Flags = D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL | D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    } else {
        params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    }
    params.FullScreen_RefreshRateInHz = settings.bWindowed ? 0 : settings.refreshRate;
    params.PresentationInterval = settings.bVSync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
    params.MultiSampleQuality = 0;
    params.MultiSampleType = (D3DMULTISAMPLE_TYPE)settings.smoothing;

    // NVidia PerfHUD needs a reference device
    D3DDEVTYPE type = D3DDEVTYPE_HAL;
    D3DADAPTER_IDENTIFIER9 card;
    device.pD3D9->GetAdapterIdentifier(settings.adapter, 0, &card);
    if (strstr(card.Description, "PerfHUD") != 0) {
        type = D3DDEVTYPE_REF;
        log.OutputString("PerfHUD detected, switching to REF type\n");
    }

    // On an ATI Radeon 9600 (RV350) meshes aren't drawn otherwise, and a SiS 661FX, 741, 760 and their kin have the same trouble
    const bool bForceSoftware = (card.VendorId == 0x1002 && card.DeviceId == 0x4151) || (card.VendorId == 0x1039 && card.DeviceId == 0x6330);

    if (params.BackBufferWidth == 0) {
        params.BackBufferWidth = 800;
        params.BackBufferHeight = 600;
        params.BackBufferFormat = D3DFMT_R5G6B5;
        params.AutoDepthStencilFormat = D3DFMT_D24X8;
    }

    // Some drivers don't say D3DERR_NOTAVAILABLE for what they can't do, so any error leads to the next try.
    HRESULT hr = device.pD3D9->CreateDevice(settings.adapter, type, hwnd,
        bForceSoftware ? D3DCREATE_SOFTWARE_VERTEXPROCESSING : D3DCREATE_PUREDEVICE | D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);
    if (hr == D3D_OK) {
        device.bHardwareVP = !bForceSoftware;
        device.bPureDevice = !bForceSoftware;
        log.OutputString(bForceSoftware ? "Forced SWVP device created.\n" : "Pure HWVP device created.\n");
    } else {
        log.OutputStringV("Pure HWVP device creation failed: 0x%08x.\n", hr);
        hr = device.pD3D9->CreateDevice(settings.adapter, type, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);
        if (hr == D3D_OK) {
            device.bHardwareVP = true;
            device.bPureDevice = false;
            log.OutputString("HWVP device created.\n");
        } else {
            log.OutputStringV("HWVP device creation failed: 0x%08x.\n", hr);
            hr = device.pD3D9->CreateDevice(settings.adapter, type, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);
            if (hr == D3D_OK) {
                device.bHardwareVP = false;
                device.bPureDevice = false;
                log.OutputString("SWVP device created.\n");
            } else {
                log.OutputStringV("SWVP device creation failed: 0x%08x.\n", hr);
                hr = device.pD3D9->CreateDevice(settings.adapter, D3DDEVTYPE_SW, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);
                if (hr == D3D_OK) {
                    device.bHardwareVP = false;
                    device.bPureDevice = false;
                    log.OutputString("D3DDEVTYPE_SW device created.\n");
                }
            }
        }
    }

    if (hr != D3D_OK) {
        hr = StartAnyDevice(hwnd, settings, log);
        if (FAILED(hr)) {
            if (::MessageBox(NULL, "Allegiance couldn't create a valid directX device. We are actively trying to solve this issue, but we need your help. If you encounter this error, please hop onto the Steam community hub, and let us know you saw this message. Would you like to be taken there now?", "Fatal Error", MB_ICONERROR | MB_OKCANCEL) == IDOK)
                ShellExecute(NULL, NULL, "http://steamcommunity.com/app/700480/discussions/2/", NULL, NULL, SW_SHOWNORMAL);

            // Without a device there is no point in going on: stop here, with a crash report.
            (*(int*)0) = 0;
            return hr;
        }
    }

    device.pRealDevice = device.pD3DDevice;
    device.pD3DDevice = CD3DDevice9::AddLog(device.pD3DDevice, params);

    if (hr == D3D_OK) {
        hr = device.pD3DDevice->GetDeviceCaps(&device.sD3DDevCaps);
        ZAssert(hr == D3D_OK);
        hr = device.pD3D9->GetAdapterIdentifier(settings.adapter, 0, &device.d3dAdapterID);
        ZAssert(hr == D3D_OK);
    }

    CreateTargetDepth();

    ClearD3DScreen();
    ShowD3DFrame();
    ClearD3DScreen();
    ShowD3DFrame();

    device.bIsWindowed = settings.bWindowed;

    if (device.pCurrentMode->mode.Format == D3DFMT_UNKNOWN)
        device.pCurrentMode->mode.Format = D3DFMT_R5G6B5;

    device.sFormatFlags.bSupportsA1R5G6B6Format = device.pD3D9->CheckDeviceFormat(settings.adapter, D3DDEVTYPE_HAL, device.pCurrentMode->mode.Format,
        0, D3DRTYPE_TEXTURE, D3DFMT_A1R5G5B5) == D3D_OK;
    if (device.sFormatFlags.bSupportsA1R5G6B6Format)
        log.OutputString("wasit wiDevice supports A1R5G5B5 format.\n");

    const bool bSmallVersions = (device.sD3DDevCaps.Caps2 & D3DCAPS2_CANAUTOGENMIPMAP) != 0 && settings.bSmallVersions;
    if (bSmallVersions)
        log.OutputString("Device can auto generate mipmaps.\n");
    device.sFormatFlags.bCanAutoGenMipMaps = bSmallVersions;
    setup.bAutoGenMipmap = bSmallVersions;

    StartSettings();

#ifdef EnablePerformanceCounters
    pengine->m_pPerformanceCounters[CD3DDevice9::eD9S_InitialTexMem] = (int)device.pD3DDevice->GetAvailableTextureMem();
    sprintf_s(setup.szDevType, 64, device.bPureDevice ? "Pure HWVP" : device.bHardwareVP ? "HWVP" : "SWVP");
    UpdateDeviceText();
#endif
    return hr;
}

// The last chance: any device, in any format
HRESULT BackendDX9::StartAnyDevice(HWND hwnd, const ScreenSettings& settings, CLogFile& log)
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    const D3DFORMAT backBufferFormat = GetValidBackBufferFormat(device.pD3D9, settings.bWindowed, log);
    const D3DFORMAT depthFormat = GetValidDepthStencilFormat(device.pD3D9, settings.adapter, backBufferFormat, log);

    D3DPRESENT_PARAMETERS& params = device.d3dPresParams;
    memset(&params, 0, sizeof(params));
    params.BackBufferWidth = settings.width;
    params.BackBufferHeight = settings.height;
    params.BackBufferFormat = backBufferFormat;
    params.BackBufferCount = 1;
    params.MultiSampleType = D3DMULTISAMPLE_NONE;
    params.MultiSampleQuality = 0;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params.hDeviceWindow = hwnd;
    params.Windowed = settings.bWindowed;
    params.EnableAutoDepthStencil = TRUE;
    params.AutoDepthStencilFormat = depthFormat;
    params.Flags = 0;
    params.FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;
    params.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

    HRESULT hr = device.pD3D9->CreateDevice(settings.adapter, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);
    const bool bHardware = SUCCEEDED(hr);
    if (!bHardware)
        hr = device.pD3D9->CreateDevice(settings.adapter, D3DDEVTYPE_HAL, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device.pD3DDevice);

    if (SUCCEEDED(hr)) {
        device.bHardwareVP = bHardware;     // it refuses buffers of the other kind
        device.bPureDevice = false;
        log.OutputString(bHardware ? "LastChanceCreateDevice: HWVP device created.\n" : "LastChanceCreateDevice: SWVP device created.\n");
    } else {
        log.OutputString("LastChanceCreateDevice: Failed!\n");
    }
    return hr;
}

void BackendDX9::StoreLargestTexture(uint32_t size)
{
    auto& setup = CD3DDevice9::Get()->m_sDevSetupParams;
    if (setup.dwMaxTextureSize == size)
        return;
    int step = 0;
    while (step < 23 && (256u << step) < size)
        ++step;
    setup.dwMaxTextureSize = size;
    setup.maxTextureSize = (CD3DDevice9::EMaxTextureSize)step;
}

// Every setting for drawing at its default, on the card and in CD3DDevice9's memory of it
void BackendDX9::StartSettings()
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    auto& device = pengine->m_sD3DDev9;
    pengine->InitialiseDeviceStateCache(&device.sDeviceStateCache);
    pengine->InitialiseTransformCache(&device.sTransformCache);
    pengine->InitialiseMaterialCache(&device.sMaterialCache);
    pengine->InitialiseLightCache(&device.sLightCache);
}

// With a smoothed screen, targets need a depth buffer of their own: they aren't smoothed.
void BackendDX9::CreateTargetDepth()
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    auto& device = pengine->m_sD3DDev9;
    const auto& setup = pengine->m_sDevSetupParams;
    if (!setup.bAntiAliased || device.d3dPresParams.MultiSampleType == D3DMULTISAMPLE_NONE)
        return;

    HRESULT hr = device.pD3DDevice->GetDepthStencilSurface(&device.pBackBufferDepthStencilSurface);
    ZAssert(hr == D3D_OK);

    // In a window too it has the fullscreen size
    ZAssert(setup.sFullScreenMode.mode.Width >= setup.sWindowedMode.mode.Width);
    ZAssert(setup.sFullScreenMode.mode.Height >= setup.sWindowedMode.mode.Height);
    ZAssert(setup.sFullScreenMode.fmtDepthStencil == setup.sWindowedMode.fmtDepthStencil);
    hr = device.pD3DDevice->CreateDepthStencilSurface(setup.sFullScreenMode.mode.Width, setup.sFullScreenMode.mode.Height,
        setup.sFullScreenMode.fmtDepthStencil, D3DMULTISAMPLE_NONE, 0, TRUE, &device.pRTDepthStencilSurface, NULL);
    ZAssert(hr == D3D_OK);
}

void BackendDX9::UpdateDeviceText()
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    const auto& setup = CD3DDevice9::Get()->m_sDevSetupParams;
    sprintf_s(device.pszDevSetupString, 256, "%s [%s, %s]", device.d3dAdapterID.Description, setup.szDevType, setup.szAAType);
}

//
// The end
//

void BackendDX9::Stop()
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    if (!device.bInitialised)
        return;

    ReleaseUsed();
    CVBIBManager::Get()->Shutdown();
    CVRAMManager::Get()->Shutdown();

    if (device.pBackBufferDepthStencilSurface != NULL) {
        device.pBackBufferDepthStencilSurface->Release();
        device.pBackBufferDepthStencilSurface = NULL;
    }
    if (device.pRTDepthStencilSurface != NULL) {
        device.pRTDepthStencilSurface->Release();
        device.pRTDepthStencilSurface = NULL;
    }

    device.pD3DDevice->Release();
    device.pD3DDevice = NULL;
    device.pRealDevice = NULL;
    device.pD3D9->Release();
    device.pD3D9 = NULL;
}

// What is in use for drawing stays alive until something else is, and Direct3D doesn't end or reset before that.
void BackendDX9::ReleaseUsed()
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    if (!device.bInitialised)
        return;
    DrawBatch::Get().Clear();
    m_cardTimer.Release();
    device.pD3DDevice->SetFVF(0);
    device.pD3DDevice->SetIndices(NULL);
    device.pD3DDevice->SetStreamSource(0, NULL, 0, 0);
    device.pD3DDevice->SetPixelShader(NULL);
    device.pD3DDevice->SetVertexDeclaration(NULL);
    device.pD3DDevice->SetVertexShader(NULL);
    device.pD3DDevice->EvictManagedResources();
}

//
// Changing
//

bool BackendDX9::Resize(const ScreenSettings& settings)
{
    return ResizeD3D(settings) == D3D_OK;
}

HRESULT BackendDX9::ResizeD3D(const ScreenSettings& settings)
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    auto& device = pengine->m_sD3DDev9;
    auto& setup = pengine->m_sDevSetupParams;
    D3DPRESENT_PARAMETERS& params = device.d3dPresParams;
    bool bReset = false;

    device.pCurrentMode = settings.bWindowed ? &setup.sWindowedMode : &setup.sFullScreenMode;
    if ((BOOL)settings.bWindowed != params.Windowed) {
        params.Windowed = settings.bWindowed;
        device.bIsWindowed = settings.bWindowed;
        bReset = true;
    }

    DWORD& lastWidth = settings.bWindowed ? device.dwCurrentWindowedWidth : device.dwCurrentFullscreenWidth;
    DWORD& lastHeight = settings.bWindowed ? device.dwCurrentWindowedHeight : device.dwCurrentFullscreenHeight;
    DWORD width = settings.width, height = settings.height;
    if (width == 0 || height == 0) {
        bReset = true;
        width = lastWidth;
        height = lastHeight;
    }
    if (params.BackBufferWidth != width || params.BackBufferHeight != height) {
        params.BackBufferWidth = width;
        params.BackBufferHeight = height;
        if (!settings.bWindowed)
            params.FullScreen_RefreshRateInHz = settings.refreshRate;       // otherwise it stays as it was
        bReset = true;
    }
    if (settings.bWindowed)
        params.FullScreen_RefreshRateInHz = 0;
    lastWidth = width;
    lastHeight = height;

    {
        char szBuffer[256];
        sprintf_s(szBuffer, 256, "CD3DDevice9: switching to %s, size %d x %d @ %dHz\n", settings.bWindowed ? "windowed" : "fullscreen",
            params.BackBufferWidth, params.BackBufferHeight, params.FullScreen_RefreshRateInHz);
        g_pDebugLogger->Log(szBuffer);
    }

    if (!bReset && settings.smoothing == (uint32_t)device.pCurrentMode->d3dMultiSampleSetting && settings.bSmallVersions == setup.bAutoGenMipmap &&
        settings.bVSync == setup.bWaitForVSync && settings.largestTexture == setup.dwMaxTextureSize)
        return D3D_OK;

    params.BackBufferFormat = device.pCurrentMode->mode.Format;
    params.MultiSampleType = (D3DMULTISAMPLE_TYPE)settings.smoothing;
    params.AutoDepthStencilFormat = device.pCurrentMode->fmtDepthStencil;

    // Whether or not the reset works
    ReleaseUsed();
    CVRAMManager::Get()->EvictDefaultPoolResources();
    CVBIBManager::Get()->EvictDefaultPoolResources();

    // By the old setting: the new one isn't stored yet
    if (setup.bAntiAliased) {
        if (device.pRTDepthStencilSurface != NULL) {
            device.pRTDepthStencilSurface->Release();
            device.pRTDepthStencilSurface = NULL;
        }
        if (device.pBackBufferDepthStencilSurface != NULL) {
            device.pBackBufferDepthStencilSurface->Release();
            device.pBackBufferDepthStencilSurface = NULL;
        }
    }

    setup.bAntiAliased = settings.smoothing != 0;
    device.pCurrentMode->d3dMultiSampleSetting = (D3DMULTISAMPLE_TYPE)settings.smoothing;
    // This goes back to the mode of the start, also after a change from a window to fullscreen or the other way. It always was so.
    pengine->UpdateCurrentMode();

    if (settings.smoothing == 0) {
        params.SwapEffect = D3DSWAPEFFECT_FLIP;
        params.Flags = D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL | D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    } else {
        params.SwapEffect = D3DSWAPEFFECT_DISCARD;
        params.Flags = 0;
    }

    setup.bWaitForVSync = settings.bVSync;
    params.PresentationInterval = settings.bVSync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;

    // CVRAMManager asks bCanAutoGenMipMaps, which changes only after it: small versions really start with the next reset. It always was so.
    const bool bSmallVersions = (device.sD3DDevCaps.Caps2 & D3DCAPS2_CANAUTOGENMIPMAP) != 0 && settings.bSmallVersions;
    CVRAMManager::Get()->SetEnableMipMapGeneration(bSmallVersions);
    setup.bAutoGenMipmap = bSmallVersions;
    device.sFormatFlags.bCanAutoGenMipMaps = bSmallVersions;

    StoreLargestTexture(settings.largestTexture);

    const HRESULT hr = device.pD3DDevice->Reset(&params);
    if (hr == D3D_OK) {
        StartSettings();
        CreateTargetDepth();
        UpdateDeviceText();
    }
    return hr;
}

//
// A lost card, and brightness
//

CardState BackendDX9::GetCardState()
{
    switch (TestD3D()) {
    case D3D_OK:                    return CardState::Working;
    case D3DERR_DEVICELOST:         return CardState::Lost;
    case D3DERR_DEVICENOTRESET:     return CardState::Returned;
    default:                        return CardState::Unknown;
    }
}

HRESULT BackendDX9::TestD3D()
{
    return CD3DDevice9::Get()->m_sD3DDev9.pD3DDevice->TestCooperativeLevel();
}

void BackendDX9::SetBrightness(const uint16_t* pramp)
{
    static_assert(sizeof(D3DGAMMARAMP) == 3 * 256 * sizeof(*pramp), "red, green and blue");
    CD3DDevice9::Get()->m_sD3DDev9.pD3DDevice->SetGammaRamp(0, D3DSGR_CALIBRATE, (const D3DGAMMARAMP*)pramp);
}

//
// What the card is, and what it did
//

bool BackendDX9::HasTextureFormat(TextureFormat format)
{
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    if (format == TextureFormat::A1R5G5B5)
        return device.sFormatFlags.bSupportsA1R5G6B6Format;     // asked at the start
    return device.pD3D9->CheckDeviceFormat(CD3DDevice9::Get()->m_sDevSetupParams.iAdapterID, D3DDEVTYPE_HAL, device.pCurrentMode->mode.Format,
        0, D3DRTYPE_TEXTURE, GetD3DFormat(format)) == D3D_OK;
}

std::string BackendDX9::GetCardName()
{
    return CD3DDevice9::Get()->GetDeviceSetupString();
}

void BackendDX9::GetFrameCounts(FrameCounts& result, bool bStartOver)
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    result.draws = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumDrawPrims);
    result.shapes = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumPrimsRendered);
    result.settings = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumStateChanges);
    result.textures = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumTextureChanges);
    result.shaders = pengine->GetPerformanceCounter(CD3DDevice9::eD9S_NumShaderChanges);
    if (bStartOver)
        pengine->ResetPerformanceCounters();
}

void BackendDX9::StartCardTime() { m_cardTimer.Start(CD3DDevice9::Get()->Device()); }
void BackendDX9::StopCardTime() { m_cardTimer.Stop(); }
void BackendDX9::TakeCardTime(double& ms, int& cFrames) { m_cardTimer.Take(ms, cFrames); }

//
// Frames
//

bool BackendDX9::BeginFrame() { return BeginD3DFrame() == D3D_OK; }
bool BackendDX9::EndFrame() { return EndD3DFrame() == D3D_OK; }
void BackendDX9::ShowFrame() { ShowD3DFrame(); }

HRESULT BackendDX9::BeginD3DFrame()
{
    CD3DDevice9* pengine = CD3DDevice9::Get();
    auto& device = pengine->m_sD3DDev9;
    ZAssert(device.bInScene == false);
    const HRESULT hr = device.pD3DDevice->BeginScene();
    if (hr == D3D_OK)
        device.bInScene = true;
#ifdef EnablePerformanceCounters
    pengine->m_pPerformanceCounters[CD3DDevice9::eD9S_CurrentTexMem] = (int)device.pD3DDevice->GetAvailableTextureMem();
#endif
    ZAssert(hr == D3D_OK);
    return hr;
}

// If it fails, the frame isn't over
HRESULT BackendDX9::EndD3DFrame()
{
    DrawBatch::Finish();
    auto& device = CD3DDevice9::Get()->m_sD3DDev9;
    ZAssert(device.bInScene == true);
    const HRESULT hr = device.pD3DDevice->EndScene();
    if (hr == D3D_OK)
        device.bInScene = false;
    ZAssert(hr == D3D_OK);
    return hr;
}

HRESULT BackendDX9::ShowD3DFrame()
{
    DrawBatch::Finish();
    CD3DDevice9::Get()->SaveFramePicture();
    return CD3DDevice9::Get()->m_sD3DDev9.pD3DDevice->Present(NULL, NULL, NULL, NULL);
}

HRESULT BackendDX9::ClearD3DScreen()
{
    DrawBatch::Finish();
    return CD3DDevice9::Get()->m_sD3DDev9.pD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF000000, 1.0f, 0);
}
