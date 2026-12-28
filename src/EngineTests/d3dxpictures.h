// What D3DX makes of a picture with the options the game passed to it, to compare the picture loader with.
#pragma once

#include <vector>

#include <d3dx9.h>

// A size and its pixels, rows packed
struct OldLevel
{
  int               width;
  int               height;
  std::vector<BYTE> pixels;
};

struct OldPicture
{
  HRESULT               hr;
  D3DFORMAT             format;
  std::vector<OldLevel> levels;
};

// Bytes of one pixel; 0 for a compressed format
int GetOldPixelBytes(D3DFORMAT format);

HRESULT GetOldInfo(const std::vector<BYTE>& file, D3DXIMAGE_INFO& info);

// As VRAMManager.cpp loaded a picture file
OldPicture LoadOldPicture(const std::vector<BYTE>& file, int width, int height, bool bBlackIsClear, UINT cMipLevels);

// As shrinkbatch.cpp shrank pixels in memory. The game passes no color key and keeps the format there.
OldPicture ShrinkOldPicture(D3DFORMAT format, int width, int height, int pitch, const BYTE* pdata,
                            int widthTo, int heightTo, D3DFORMAT formatTo, bool bBlackIsClear);

// As surface.cpp shrank one texture into another of the same format
OldPicture ShrinkOldTexture(D3DFORMAT format, int width, int height, int pitch, const BYTE* pdata,
                            int widthTo, int heightTo, bool bBlackIsClear);

// The device the textures are made with, for code of the game that needs one
IDirect3DDevice9* GetTestDevice();

// Makes that device claim to be another graphics card, until this is gone
class PretendCard
{
public:
  PretendCard(DWORD widthMost, DWORD heightMost, DWORD textureCaps, DWORD aspectRatioMost);
  ~PretendCard();
};

// The texture itself, for the caller to release; NULL if D3DX refuses the file
IDirect3DTexture9* MakeOldTexture(const std::vector<BYTE>& file, int width, int height, bool bBlackIsClear, UINT cMipLevels);

// An empty texture as the game's own are: in the managed pool
IDirect3DTexture9* MakeEmptyTexture(D3DFORMAT format, int width, int height);

// All levels of a texture
OldPicture TakeTexture(IDirect3DTexture9* ptexture);
