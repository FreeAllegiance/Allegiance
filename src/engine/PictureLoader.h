#ifndef _PictureLoader_h_
#define _PictureLoader_h_

#include <cstddef>
#include <vector>

#include <d3d9.h>

//////////////////////////////////////////////////////////////////////////////
//
// Loads pictures without D3DX and without a device: bytes in; pixels, size and small versions (mip levels) out.
//
// The files are read with Microsoft's DirectXTex. Shrinking, the color key and the small versions are done here, because they have
// to give what D3DX gives with the options the game passes (D3DX_DEFAULT for both filters, color key 0xFF000000 or none).
//
// The functions share no state, so several threads may load at once. Nothing here opens a window or needs a graphics card.
//
//////////////////////////////////////////////////////////////////////////////

// The longest side a picture may have, before or after resizing. The game asks for no more than the card's own limit.
const int c_cMaxPictureSide = 16384;

struct PictureInfo {
    int       width;
    int       height;
    int       cMipLevels;   // in the file, the picture itself included: 1 unless it is a .dds
    bool      bDDS;
    D3DFORMAT format;       // what LoadPicture gives without bBlackIsClear
};

struct PictureOptions {
    int  width;             // the size wanted; 0 is the picture's own
    int  height;
    bool bBlackIsClear;     // exact black that isn't see-through already becomes see-through, before any resizing
    int  cMipLevels;        // how many to make, the picture itself included; 0, or more than there can be, is all of them

    PictureOptions() : width(0), height(0), bBlackIsClear(false), cMipLevels(1) {}
};

struct PictureLevel {
    int    width;
    int    height;
    int    pitch;           // bytes from one row to the next; rows are packed, top row first
    size_t offset;          // of its first row in Picture::pixels
};

struct Picture {
    // One of the formats PixelFormat knows: X8R8G8B8, A8R8G8B8, R5G6B5 or A1R5G5B5
    D3DFORMAT                 format;
    std::vector<PictureLevel> levels;   // the picture itself first
    std::vector<BYTE>         pixels;

    Picture() : format(D3DFMT_UNKNOWN) {}
    const BYTE* GetPixels(size_t level = 0) const { return pixels.data() + levels[level].offset; }
};

// Pixels in memory, in one of the formats a Picture can have
struct RawPicture {
    D3DFORMAT   format;
    int         width;
    int         height;
    int         pitch;
    const BYTE* pdata;      // height rows, pitch bytes apart, can be read
};

// What kind of picture a file is, from its header alone. Fails if it isn't a .png, .jpg, .bmp or .dds.
HRESULT ReadPictureInfo(const void* pdata, size_t cb, PictureInfo& info);

// Loads a .png, .jpg, .bmp or .dds file, told apart by what is in it and not by its name. If it fails, picture is empty.
HRESULT LoadPicture(const void* pdata, size_t cb, const PictureOptions& options, Picture& picture);

// The same for pixels that are in memory already.
HRESULT LoadPicture(const RawPicture& raw, const PictureOptions& options, Picture& picture);

#endif
