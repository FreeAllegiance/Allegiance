// D3DX makes its textures with a Direct3D 9 device. This one is of the kind NULLREF, which is a part of d3d9.dll itself: it keeps
// textures in memory and draws nothing. It asks for no graphics card or driver, and it is given no window of ours.
//
// NULLREF claims to support every texture format. A graphics card doesn't, and D3DX picks the nearest format that is supported, so
// here the answer is that of today's cards. Everything else D3DX does with a picture (reading, color key, filters) is its own
// code on the CPU, and doesn't depend on the device.
#include "d3dxpictures.h"

#include <float.h>
#include <string.h>

#include "doctest/doctest.h"

typedef HRESULT (STDMETHODCALLTYPE *CheckDeviceFormatFunction)(IDirect3D9*, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT);
static CheckDeviceFormatFunction s_pfnCheckDeviceFormat;

static HRESULT STDMETHODCALLTYPE CheckDeviceFormatAsCardsDo(IDirect3D9* pd3d, UINT adapter, D3DDEVTYPE type, D3DFORMAT formatAdapter,
                                                            DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT format)
{
  switch (format)
  {
  case D3DFMT_R8G8B8:   case D3DFMT_R3G3B2:   case D3DFMT_A8R3G3B2: case D3DFMT_X4R4G4B4: case D3DFMT_A8B8G8R8:
  case D3DFMT_X8B8G8R8: case D3DFMT_A8P8:     case D3DFMT_P8:       case D3DFMT_A4L4:     case D3DFMT_L6V5U5:
    return D3DERR_NOTAVAILABLE;
  default:
    return s_pfnCheckDeviceFormat(pd3d, adapter, type, formatAdapter, usage, resource, format);
  }
}

typedef HRESULT (STDMETHODCALLTYPE *GetDeviceCapsFunction)(IDirect3DDevice9*, D3DCAPS9*);
static GetDeviceCapsFunction s_pfnGetDeviceCaps;
static bool s_bPretend;
static DWORD s_widthMost, s_heightMost, s_textureCaps, s_aspectRatioMost;

static HRESULT STDMETHODCALLTYPE GetDeviceCapsOfPretendCard(IDirect3DDevice9* pdevice, D3DCAPS9* pcaps)
{
  const HRESULT hr = s_pfnGetDeviceCaps(pdevice, pcaps);
  if (s_bPretend)
  {
    pcaps->MaxTextureWidth       = s_widthMost;
    pcaps->MaxTextureHeight      = s_heightMost;
    pcaps->MaxTextureAspectRatio = s_aspectRatioMost;
    pcaps->TextureCaps &= ~(D3DPTEXTURECAPS_POW2 | D3DPTEXTURECAPS_NONPOW2CONDITIONAL | D3DPTEXTURECAPS_SQUAREONLY);
    pcaps->TextureCaps |= s_textureCaps;
  }
  return hr;
}

PretendCard::PretendCard(DWORD widthMost, DWORD heightMost, DWORD textureCaps, DWORD aspectRatioMost)
{
  s_widthMost       = widthMost;
  s_heightMost      = heightMost;
  s_textureCaps     = textureCaps;
  s_aspectRatioMost = aspectRatioMost;
  s_bPretend        = true;
}

PretendCard::~PretendCard()
{
  s_bPretend = false;
}

IDirect3DDevice9* GetTestDevice()
{
  static IDirect3DDevice9* s_pdevice = NULL;
  if (s_pdevice != NULL)
    return s_pdevice;

  IDirect3D9* pd3d = Direct3DCreate9(D3D_SDK_VERSION);
  REQUIRE_MESSAGE(pd3d != NULL, "Direct3D 9 didn't start, so D3DX can't be compared with");

  // The desktop's window only names the screen: nothing is shown in it, and NOWINDOWCHANGES keeps it as it is
  D3DPRESENT_PARAMETERS parameters = {};
  parameters.Windowed         = TRUE;
  parameters.SwapEffect       = D3DSWAPEFFECT_DISCARD;
  parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
  parameters.BackBufferWidth  = 1;
  parameters.BackBufferHeight = 1;
  parameters.hDeviceWindow    = GetDesktopWindow();
  const HRESULT hr = pd3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, GetDesktopWindow(),
      D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE | D3DCREATE_NOWINDOWCHANGES, &parameters, &s_pdevice);
  REQUIRE_MESSAGE(hr == D3D_OK, "No NULLREF device, so D3DX can't be compared with: ", hr);

  // CheckDeviceFormat is the 11th function of IDirect3D9
  static void* s_functions[17];
  memcpy(s_functions, *(void***)pd3d, sizeof(s_functions));
  s_pfnCheckDeviceFormat = (CheckDeviceFormatFunction)s_functions[10];
  s_functions[10] = (void*)CheckDeviceFormatAsCardsDo;
  *(void***)pd3d = s_functions;

  // GetDeviceCaps is the 8th of the 119 functions of IDirect3DDevice9
  static void* s_deviceFunctions[119];
  memcpy(s_deviceFunctions, *(void***)s_pdevice, sizeof(s_deviceFunctions));
  s_pfnGetDeviceCaps = (GetDeviceCapsFunction)s_deviceFunctions[7];
  s_deviceFunctions[7] = (void*)GetDeviceCapsOfPretendCard;
  *(void***)s_pdevice = s_deviceFunctions;
  return s_pdevice;
}

// Direct3D 9 lowers the precision of the game's main thread. Does the same for as long as this lives.
class LowPrecision
{
public:
  LowPrecision()  { unsigned int unused; _controlfp_s(&m_before, 0, 0); _controlfp_s(&unused, _PC_24, _MCW_PC); }
  ~LowPrecision() { unsigned int unused; _controlfp_s(&unused, m_before, _MCW_PC); }

private:
  unsigned int m_before;
};

int GetOldPixelBytes(D3DFORMAT format)
{
  switch (format)
  {
  case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:                                                         return 4;
  case D3DFMT_R5G6B5:   case D3DFMT_A1R5G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A8L8:                 return 2;
  case D3DFMT_L8:                                                                                     return 1;
  default:                                                                                            return 0;
  }
}

OldPicture TakeTexture(IDirect3DTexture9* ptexture)
{
  OldPicture picture = { S_OK, D3DFMT_UNKNOWN };
  for (DWORD i = 0; i < ptexture->GetLevelCount(); i++)
  {
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT locked;
    REQUIRE(ptexture->GetLevelDesc(i, &desc) == D3D_OK);
    picture.format = desc.Format;
    OldLevel level = { (int)desc.Width, (int)desc.Height };
    const size_t pitch = desc.Width * GetOldPixelBytes(desc.Format);
    level.pixels.resize(pitch * desc.Height);
    REQUIRE(ptexture->LockRect(i, &locked, NULL, D3DLOCK_READONLY) == D3D_OK);
    for (size_t y = 0; y < desc.Height && pitch != 0; y++)
      memcpy(&level.pixels[y * pitch], (const BYTE*)locked.pBits + y * locked.Pitch, pitch);
    ptexture->UnlockRect(i);
    picture.levels.push_back(level);
  }
  return picture;
}

HRESULT GetOldInfo(const std::vector<BYTE>& file, D3DXIMAGE_INFO& info)
{
  return D3DXGetImageInfoFromFileInMemory(file.data(), (UINT)file.size(), &info);
}

static HRESULT CreateOldTexture(const std::vector<BYTE>& file, int width, int height, bool bBlackIsClear, UINT cMipLevels,
                                IDirect3DTexture9** pptexture)
{
  IDirect3DDevice9* pdevice = GetTestDevice();
  LowPrecision low;
  return D3DXCreateTextureFromFileInMemoryEx(pdevice, file.data(), (UINT)file.size(), width, height, cMipLevels, 0,
      D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, bBlackIsClear ? 0xFF000000 : 0, NULL, NULL, pptexture);
}

IDirect3DTexture9* MakeOldTexture(const std::vector<BYTE>& file, int width, int height, bool bBlackIsClear, UINT cMipLevels)
{
  IDirect3DTexture9* ptexture = NULL;
  CreateOldTexture(file, width, height, bBlackIsClear, cMipLevels, &ptexture);
  return ptexture;
}

OldPicture LoadOldPicture(const std::vector<BYTE>& file, int width, int height, bool bBlackIsClear, UINT cMipLevels)
{
  IDirect3DTexture9* ptexture = NULL;
  OldPicture picture = { S_OK, D3DFMT_UNKNOWN };
  picture.hr = CreateOldTexture(file, width, height, bBlackIsClear, cMipLevels, &ptexture);
  if (picture.hr != D3D_OK)
    return picture;
  picture = TakeTexture(ptexture);
  ptexture->Release();
  return picture;
}

IDirect3DTexture9* MakeEmptyTexture(D3DFORMAT format, int width, int height)
{
  IDirect3DTexture9* ptexture = NULL;
  REQUIRE(GetTestDevice()->CreateTexture(width, height, 1, 0, format, D3DPOOL_MANAGED, &ptexture, NULL) == D3D_OK);
  return ptexture;
}

OldPicture ShrinkOldPicture(D3DFORMAT format, int width, int height, int pitch, const BYTE* pdata,
                            int widthTo, int heightTo, D3DFORMAT formatTo, bool bBlackIsClear)
{
  IDirect3DTexture9* ptexture = MakeEmptyTexture(formatTo, widthTo, heightTo);
  IDirect3DSurface9* psurface = NULL;
  REQUIRE(ptexture->GetSurfaceLevel(0, &psurface) == D3D_OK);
  const RECT rect = { 0, 0, width, height };
  HRESULT hr;
  {
    LowPrecision low;
    hr = D3DXLoadSurfaceFromMemory(psurface, NULL, NULL, pdata, format, pitch, NULL, &rect, D3DX_DEFAULT,
                                   bBlackIsClear ? 0xFF000000 : 0);
  }
  psurface->Release();
  OldPicture picture = TakeTexture(ptexture);
  picture.hr = hr;
  ptexture->Release();
  return picture;
}

OldPicture ShrinkOldTexture(D3DFORMAT format, int width, int height, int pitch, const BYTE* pdata,
                            int widthTo, int heightTo, bool bBlackIsClear)
{
  IDirect3DTexture9* pfrom = MakeEmptyTexture(format, width, height);
  IDirect3DTexture9* pto   = MakeEmptyTexture(format, widthTo, heightTo);
  D3DLOCKED_RECT locked;
  REQUIRE(pfrom->LockRect(0, &locked, NULL, 0) == D3D_OK);
  for (int y = 0; y < height; y++)
    memcpy((BYTE*)locked.pBits + y * locked.Pitch, pdata + y * pitch, width * GetOldPixelBytes(format));
  pfrom->UnlockRect(0);

  IDirect3DSurface9* psurfaceFrom = NULL;
  IDirect3DSurface9* psurfaceTo   = NULL;
  REQUIRE(pfrom->GetSurfaceLevel(0, &psurfaceFrom) == D3D_OK);
  REQUIRE(pto->GetSurfaceLevel(0, &psurfaceTo) == D3D_OK);
  HRESULT hr;
  {
    LowPrecision low;
    hr = D3DXLoadSurfaceFromSurface(psurfaceTo, NULL, NULL, psurfaceFrom, NULL, NULL, D3DX_DEFAULT, bBlackIsClear ? 0xFF000000 : 0);
  }
  psurfaceFrom->Release();
  psurfaceTo->Release();
  OldPicture picture = TakeTexture(pto);
  picture.hr = hr;
  pfrom->Release();
  pto->Release();
  return picture;
}
