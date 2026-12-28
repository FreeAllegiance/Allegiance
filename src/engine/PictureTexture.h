#ifndef _PictureTexture_h_
#define _PictureTexture_h_

#include <d3d9.h>

#include "PictureLoader.h"

//////////////////////////////////////////////////////////////////////////////
//
// Puts what PictureLoader makes into Direct3D 9 textures, in the managed pool and without a special usage. Only BackendDX9 uses it,
// and BackendDX9.cpp has the code.
//
// ppicture: gets the pixels as well, if it isn't null.
//
//////////////////////////////////////////////////////////////////////////////

// Changes the size wanted for a texture to one the card can have: no longer than its longest side, and on old cards a power of 2,
// square, or not too narrow. bSmallVersions says if the texture gets small versions (mip levels), which some cards allow only for
// powers of 2.
void FitTextureSize(const D3DCAPS9& caps, bool bSmallVersions, int& width, int& height);

// Makes a texture from the bytes of a picture file. The size in options is what is wanted; the card may ask for another.
HRESULT CreatePictureTexture(IDirect3DDevice9* pdevice, const void* pdata, size_t cb, const PictureOptions& options,
                             IDirect3DTexture9** pptexture, Picture* ppicture = NULL);

// Makes a texture that is see-through all over, to show in place of a picture that can't be loaded.
HRESULT CreateBlankTexture(IDirect3DDevice9* pdevice, int width, int height, IDirect3DTexture9** pptexture);

// Copies one level of a picture to a surface of the same size and format.
HRESULT CopyPictureToSurface(const Picture& picture, size_t level, IDirect3DSurface9* psurface);

// Fills a surface with a resized copy of another one of the same format. If it fails, the target may hold anything.
HRESULT ResizeSurface(IDirect3DSurface9* psource, bool bBlackIsClear, IDirect3DSurface9* ptarget, Picture* ppicture = NULL);

#endif
