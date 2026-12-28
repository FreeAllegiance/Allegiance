#include "GameScreen.h"

#include "BackendDX9.h"
#include "D3DDevice9.h"
#include "EngineSettings.h"

ScreenBackend* GetScreen()
{
    return BackendDX9::Get();
}

GameScreen GetGameScreen()
{
    CD3DDevice9* pDev = CD3DDevice9::Get();
    const auto& setup = *pDev->GetDeviceSetupParams();
    const auto* pmode = pDev->GetCurrentMode();              // null before the start
    const D3DFORMAT format = pmode ? pmode->mode.Format : D3DFMT_UNKNOWN;
    const WinPoint size = pDev->GetCurrentResolution();
    const RECT& monitor = setup.monitorInfo.rcMonitor;

    GameScreen screen;
    screen.bStarted = pDev->IsDeviceValid();
    screen.bInFrame = pDev->IsInScene();
    screen.bWindowed = pDev->IsWindowed();
    screen.width = size.X();
    screen.height = size.Y();
    screen.format = BackendDX9::GetTextureFormat(format);
    screen.colorBits = format == D3DFMT_A8B8G8R8 || format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8B8G8R8 || format == D3DFMT_X8R8G8B8 ? 32 : 16;
    screen.largestTexture = pDev->GetMaxTextureSize();
    screen.adapter = setup.iAdapterID;
    screen.monitor = { monitor.left, monitor.top, monitor.right, monitor.bottom };
    screen.bStartWindowed = setup.bRunWindowed;
    screen.fullscreenWidth = setup.sFullScreenMode.mode.Width;
    screen.fullscreenHeight = setup.sFullScreenMode.mode.Height;
    return screen;
}

std::vector<ScreenMode> GetScreenSizes()
{
    const auto& setup = *CD3DDevice9::Get()->GetDeviceSetupParams();
    std::vector<ScreenMode> sizes(setup.iNumRes);
    for (int i = 0; i < setup.iNumRes; ++i) {
        sizes[i].width = setup.pFullScreenResArray[i].iWidth;
        sizes[i].height = setup.pFullScreenResArray[i].iHeight;
        sizes[i].refreshRate = setup.pFullScreenResArray[i].iFreq;
    }
    return sizes;
}

ScreenSettings GetStartSettings()
{
    const auto& setup = *CD3DDevice9::Get()->GetDeviceSetupParams();
    const auto& mode = setup.bRunWindowed ? setup.sWindowedMode : setup.sFullScreenMode;
    ScreenSettings settings;
    settings.adapter = setup.iAdapterID;
    settings.width = mode.mode.Width;
    settings.height = mode.mode.Height;
    settings.bWindowed = setup.bRunWindowed;
    settings.refreshRate = g_DX9Settings.m_refreshrate;
    settings.bVSync = setup.bWaitForVSync;
    settings.smoothing = mode.d3dMultiSampleSetting;
    settings.largestTexture = setup.dwMaxTextureSize;
    settings.bSmallVersions = setup.bAutoGenMipmap;
    return settings;
}

ScreenSettings GetResizeSettings(bool bWindowed, uint32_t width, uint32_t height, int refreshRate)
{
    ScreenSettings settings;
    settings.adapter = CD3DDevice9::Get()->GetDeviceSetupParams()->iAdapterID;
    settings.width = width;
    settings.height = height;
    settings.bWindowed = bWindowed;
    settings.refreshRate = refreshRate;
    settings.bVSync = g_DX9Settings.m_bVSync;
    settings.smoothing = g_DX9Settings.m_dwAA;
    settings.largestTexture = 256 << g_DX9Settings.m_iMaxTextureSize;
    settings.bSmallVersions = g_DX9Settings.m_bAutoGenMipmaps;
    return settings;
}

bool ResizeScreen(bool bWindowed, uint32_t width, uint32_t height, int refreshRate)
{
    return GetScreen()->Resize(GetResizeSettings(bWindowed, width, height, refreshRate));
}

// Until BackendDX9 is a TargetBackend, with ReadTarget, there is no other way to it
void ClearScreen()
{
    // Clear stays inside the area and the cut that were set last. Those are still the ones of the last thing drawn in the frame before, because
    // Context only sets them when it draws
    const GameScreen screen = GetGameScreen();
    if (screen.width > 0 && screen.height > 0) {
        BackendDX9::Get()->SetCutOff(nullptr);
        BackendDX9::Get()->SetDrawingArea({ 0, 0, screen.width, screen.height, 0.0f, 1.0f });
    }
    BackendDX9::Get()->Clear(ClearColor | ClearDepth, nullptr, 0xFF000000, 1.0f);
}

void SetScreenSizes(const std::vector<ScreenMode>& sizes)
{
    auto& setup = *CD3DDevice9::Get()->GetDeviceSetupParams();
    setup.iNumRes = (int)sizes.size();
    setup.iCurrentRes = 0;
    setup.pFullScreenResArray = new CD3DDevice9::SD3DVideoResolution[sizes.size()];
    for (size_t i = 0; i < sizes.size(); ++i) {
        setup.pFullScreenResArray[i].iWidth = sizes[i].width;
        setup.pFullScreenResArray[i].iHeight = sizes[i].height;
        setup.pFullScreenResArray[i].iFreq = sizes[i].refreshRate;
    }
}

void SetStartTextures(int level, bool bSmallVersions)
{
    auto& setup = *CD3DDevice9::Get()->GetDeviceSetupParams();
    setup.maxTextureSize = (CD3DDevice9::EMaxTextureSize)level;
    setup.dwMaxTextureSize = 256 << level;
    setup.bAutoGenMipmap = bSmallVersions;
}

void SetSmoothingText(const char* szText)
{
    strcpy_s(CD3DDevice9::Get()->GetDeviceSetupParams()->szAAType, szText);
}
