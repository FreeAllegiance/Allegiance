#pragma once

#include <enginep.h>
#include <pixelformat.h>

#include <vector>

// Makes surfaces, and nothing else of what an engine does
class SurfaceEngine : public PrivateEngine {
public:
    TRef<PixelFormat>             pformat = new PixelFormat(D3DFMT_X8R8G8B8);
    std::vector<TRef<PixelFormat>> formats;
    TRef<ModifiableWinPointValue> psize = new ModifiableWinPointValue(WinPoint(800, 600));

    void SetFocusWindow(Window*, bool) {}
    void TerminateEngine(bool) {}
    bool IsDeviceReady(bool&) { return true; }
    void SetEnableMipMapGeneration(bool) {}
    void SetMaxTextureSize(int) {}
    void SetVSync(bool) {}
    void SetAA(DWORD) {}
    void SetAutoGenMipMaps(bool) {}
    void SetFullscreen(bool) {}
    void SetFullscreenSize(const Vector&) {}
    void SetFullscreenSize(const WinPoint&) {}
    void ChangeFullscreenSize(bool) {}
    void SetGammaLevel(float) {}
    Vector NextMode(const WinPoint&) { return Vector(0, 0, 0); }
    Vector PreviousMode(const WinPoint&) { return Vector(0, 0, 0); }
    void EliminateModes(const Vector&) {}
    bool IsFullscreen() { return false; }
    ZString GetDeviceName() { return ZString(); }
    const TRef<ModifiableWinPointValue> GetResolutionSizeModifiable() { return psize; }
    const WinPoint GetFullscreenSize() { return psize->GetValue(); }
    float GetGammaLevel() { return 1; }
    PixelFormat* GetPrimaryPixelFormat() { return pformat; }
    ZString GetPixelFormatName() { return ZString(); }
    void DebugSetWindowed() {}
    void BltToWindow(Window*, const WinPoint&, Surface*, const WinRect&) {}
    void Flip() {}
    TRef<Surface> CreateSurface(HBITMAP) { return nullptr; }
    TRef<Surface> CreateDummySurface(const WinPoint& size, SurfaceSite* psite) { return CreatePrivateDummySurface(this, size, psite); }
    TRef<Surface> CreateSurface(const WinPoint& size, SurfaceType stype, SurfaceSite* psite)
    {
        return CreatePrivateSurface(this, pformat, size, stype, psite);
    }
    TRef<Surface> CreateSurface(const WinPoint& size, PixelFormat* ppf, SurfaceType stype, SurfaceSite* psite)
    {
        return CreatePrivateSurface(this, ppf, size, stype, psite);
    }
    TRef<Surface> CreateSurface(const WinPoint& size, PixelFormat* ppf, int pitch, BYTE* pdata, IObject* pmemory, const bool bColorKey,
                                const Color& color, const ZString& strName, const bool bSystemMemory)
    {
        return CreatePrivateSurface(this, ppf, size, pitch, pdata, pmemory, bColorKey, color, strName, bSystemMemory);
    }
    TRef<Surface> CreateSurfaceFromFile(const WinPoint* psize, IObject* pmemory, const bool bColorKey, const Color& color,
                                        const ZString& strName, const bool bSystemMemory)
    {
        return CreatePrivateSurface(this, psize, pmemory, bColorKey, color, strName, bSystemMemory);
    }
    TRef<Surface> CreateRenderTargetSurface(const WinPoint& size, SurfaceSite* psite) { return CreatePrivateRenderTargetSurface(this, size, psite); }
    int GetTotalTextureMemory() { return 0; }
    int GetAvailableTextureMemory() { return 0; }
    int GetTotalVideoMemory() { return 0; }
    int GetAvailableVideoMemory() { return 0; }
    void RemovePrivateSurface(PrivateSurface*) {}
    TRef<PrivateSurface> CreateCompatibleSurface(PrivateSurface* psurface, const WinPoint& size, SurfaceType stype, SurfaceSite* psite)
    {
        return CreatePrivateSurface(this, psurface->GetPixelFormat(), size, stype, psite);
    }
    TRef<PixelFormat> GetPixelFormat(int bits, DWORD red, DWORD green, DWORD blue, DWORD alpha)
    {
        formats.push_back(new PixelFormat(bits, red, green, blue, alpha));      // kept, as the real engine does: callers don't
        return formats.back();
    }
};
