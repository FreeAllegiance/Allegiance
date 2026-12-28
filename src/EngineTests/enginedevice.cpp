#include "enginedevice.h"

#include <D3DDevice9.h>

// The engine makes its device itself, for a window, and has no way in for another. C++ lets an explicit instantiation name a private
// member, so this reaches the device without a change to the game.
void SetDevice(CD3DDevice9& engine, IDirect3DDevice9* pdevice, bool bHardwareVertices);
void SetDrawing(CD3DDevice9& engine, bool bSmoothed);

template<class Member, Member member>
struct DeviceOf {
    friend void SetDevice(CD3DDevice9& engine, IDirect3DDevice9* pdevice, bool bHardwareVertices)
    {
        auto& state = engine.*member;
        memset((void*)&state, 0, sizeof(state));
        state.bInitialised = pdevice != nullptr;
        state.bHardwareVP = bHardwareVertices;
        state.pD3DDevice = pdevice;
        state.pRealDevice = pdevice;
        state.sD3DDevCaps.MaxSimultaneousTextures = 8;
    }
};

template struct DeviceOf<decltype(&CD3DDevice9::m_sD3DDev9), &CD3DDevice9::m_sD3DDev9>;

// The same for what it does in CreateDevice, after the device is there
template<class Member, Member member, class States, States states, class Lights, Lights lights, class Smoothing, Smoothing smoothing>
struct DrawingOf {
    friend void SetDrawing(CD3DDevice9& engine, bool bSmoothed)
    {
        auto& state = engine.*member;
        auto* pparams = engine.GetDeviceSetupParams();
        state.pCurrentMode = &pparams->sWindowedMode;
        state.pCurrentMode->mode.Format = D3DFMT_X8R8G8B8;
        state.sD3DDevCaps.MaxActiveLights = 8;
        (engine.*states)(&state.sDeviceStateCache);
        (engine.*lights)(&state.sLightCache);

        pparams->bAntiAliased = bSmoothed;
        state.d3dPresParams.MultiSampleType = bSmoothed ? D3DMULTISAMPLE_4_SAMPLES : D3DMULTISAMPLE_NONE;
        pparams->sFullScreenMode.mode.Width = 800;
        pparams->sFullScreenMode.mode.Height = 600;
        pparams->sFullScreenMode.fmtDepthStencil = D3DFMT_D24X8;
        (engine.*smoothing)();
    }
};

template struct DrawingOf<decltype(&CD3DDevice9::m_sD3DDev9), &CD3DDevice9::m_sD3DDev9,
                          decltype(&CD3DDevice9::InitialiseDeviceStateCache), &CD3DDevice9::InitialiseDeviceStateCache,
                          decltype(&CD3DDevice9::InitialiseLightCache), &CD3DDevice9::InitialiseLightCache,
                          decltype(&CD3DDevice9::CreateAADepthStencilBuffer), &CD3DDevice9::CreateAADepthStencilBuffer>;

void StartEngineDrawing(bool bSmoothed)
{
    SetDrawing(*CD3DDevice9::Get(), bSmoothed);
}

void UseEngineDevice(IDirect3DDevice9* pdevice, bool bHardwareVertices)
{
    SetDevice(*CD3DDevice9::Get(), pdevice, bHardwareVertices);
    CD3DDevice9::Get()->GetDeviceSetupParams()->bAntiAliased = false;
}
