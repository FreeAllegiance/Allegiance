#pragma once

#include <d3d9.h>

#include "VRAMManager.h"
#include "zlib.h"

//////////////////////////////////////////////////////////////////////////////
//
// Shrinks large 16 bit pictures to the largest texture size in the video settings on several threads at once.
//
// While a ShrinkBatch exists, surface.cpp hands such pictures to Add instead of shrinking each one before the
// next is loaded. The texture exists as soon as Add returns, but its pixels are only right once the batch is
// destroyed, so nothing may draw or read pictures before then.
//
// The worker threads never touch the D3D device or a texture. They only shrink from the mapped file
// to plain memory. Everything else, including this class, is for the main thread.
//
//////////////////////////////////////////////////////////////////////////////

class ShrinkBatch {
public:
    ShrinkBatch();
    ~ShrinkBatch();     // waits for all pictures and fills in their textures

    ShrinkBatch(const ShrinkBatch&) = delete;
    ShrinkBatch& operator=(const ShrinkBatch&) = delete;

    static bool IsActive();

    // pobjectMemory keeps the memory at pdata valid. Returns false if nothing was done and the caller should shrink
    // the picture itself.
    static bool Add(TEXHANDLE htexture, D3DFORMAT format, const WinPoint& sizeSource, int pitch,
                    const BYTE* pdata, IObject* pobjectMemory);
};
