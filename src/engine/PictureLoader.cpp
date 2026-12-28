#include "PictureLoader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>

#include <emmintrin.h>

#include <objbase.h>
#include <DirectXTex.h>

namespace {
    typedef DirectX::ScratchImage ScratchImage;

    const HRESULT c_hrNotAPicture = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    const uint32_t c_opaqueBlack = 0xFF000000;

    uint16_t ReadWord(const BYTE* p)       { return (uint16_t)(p[0] | (p[1] << 8)); }
    uint32_t ReadDWord(const BYTE* p)      { return ReadWord(p) | ((uint32_t)ReadWord(p + 2) << 16); }
    uint32_t ReadBigDWord(const BYTE* p)   { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

    int  GetPixelBytes(D3DFORMAT format)   { return format == D3DFMT_R5G6B5 || format == D3DFMT_A1R5G5B5 ? 2 : 4; }
    bool IsSideAllowed(int64_t side)       { return side >= 1 && side <= c_cMaxPictureSide; }

    bool IsFormatAllowed(D3DFORMAT format)
    {
        return format == D3DFMT_X8R8G8B8 || format == D3DFMT_A8R8G8B8 || format == D3DFMT_R5G6B5 || format == D3DFMT_A1R5G5B5;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Files
    //
    //////////////////////////////////////////////////////////////////////////////

    enum FileKind { FileKindUnknown, FileKindPNG, FileKindJPEG, FileKindBMP, FileKindDDS };

    FileKind GetFileKind(const BYTE* p, size_t cb)
    {
        static const BYTE png[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        if (cb >= 8 && memcmp(p, png, 8) == 0)                          return FileKindPNG;
        if (cb >= 3 && p[0] == 0xFF && p[1] == 0xD8 && p[2] == 0xFF)    return FileKindJPEG;
        if (cb >= 2 && p[0] == 'B' && p[1] == 'M')                      return FileKindBMP;
        if (cb >= 4 && memcmp(p, "DDS ", 4) == 0)                       return FileKindDDS;
        return FileKindUnknown;
    }

    // Windows' own picture reader (WIC) needs COM on this thread. The game may have started it in either way, or not at all.
    class ComScope {
    private:
        HRESULT m_hr;

    public:
        ComScope() : m_hr(CoInitializeEx(NULL, COINIT_MULTITHREADED))
        {
            // DirectXTex keeps one WIC object for good, so its DLL has to stay when COM is closed again.
            static HMODULE s_hmodule = LoadLibraryW(L"windowscodecs.dll");
            (void)s_hmodule;
        }
        ~ComScope() { if (SUCCEEDED(m_hr)) CoUninitialize(); }

        ComScope(const ComScope&) = delete;
        ComScope& operator=(const ComScope&) = delete;
    };

    // gammaChange is what a color from 0 to 1 has to be raised to, or 0 to leave the colors alone
    HRESULT ReadPNGInfo(const BYTE* p, size_t cb, PictureInfo& info, double& gammaChange, bool& bGammaTwice)
    {
        // the signature, then blocks of: length, name, that many bytes, checksum. The first is the header.
        if (cb < 33 || memcmp(p + 12, "IHDR", 4) != 0)
            return c_hrNotAPicture;
        const uint32_t width = ReadBigDWord(p + 16), height = ReadBigDWord(p + 20);
        const BYTE colorType = p[25];
        if (!IsSideAllowed(width) || !IsSideAllowed(height))
            return c_hrNotAPicture;

        bool bAlpha = colorType == 4 || colorType == 6, bSRGB = false;
        uint32_t gamma = 0;
        for (size_t offset = 8; cb - offset >= 12;) {
            const uint32_t length = ReadBigDWord(p + offset);
            const BYTE* pname = p + offset + 4;
            if (memcmp(pname, "IDAT", 4) == 0 || length > cb - offset - 12)
                break;
            if (memcmp(pname, "tRNS", 4) == 0) bAlpha = true;
            if (memcmp(pname, "sRGB", 4) == 0) bSRGB = true;
            if (memcmp(pname, "gAMA", 4) == 0 && length == 4) gamma = ReadBigDWord(pname + 4);
            offset += (size_t)length + 12;
        }

        // D3DX adjusts a file that was made for another screen gamma than 2.2. If it is less than 5% off, only a file with an
        // alpha channel or a palette is adjusted. The colors of a palette are adjusted twice.
        const double off = bSRGB || gamma == 0 ? 1.0 : gamma / 100000.0 * 2.2;
        gammaChange = off == 1 || (fabs(off - 1) < 0.05 && colorType != 3 && (colorType & 4) == 0) ? 0 : 1 / off;
        bGammaTwice = colorType == 3;

        info.width  = (int)width;
        info.height = (int)height;
        info.format = bAlpha ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
        return S_OK;
    }

    // WIC gives what it can of a damaged .png and calls it a success. D3DX refuses it, and so does this: every block has to be
    // there, up to the end mark, with the right checksum.
    bool IsWholePNG(const BYTE* p, size_t cb)
    {
        uint32_t table[256];
        for (uint32_t i = 0; i < 256; ++i) {
            table[i] = i;
            for (int bit = 0; bit < 8; ++bit)
                table[i] = (table[i] >> 1) ^ (table[i] & 1 ? 0xEDB88320 : 0);
        }

        bool bPixels = false;
        for (size_t offset = 8; offset <= cb && cb - offset >= 12;) {
            const uint32_t length = ReadBigDWord(p + offset);
            if (length > cb - offset - 12)
                return false;
            const BYTE* const pname = p + offset + 4;
            const BYTE* const pend  = pname + 4 + length;
            uint32_t checksum = 0xFFFFFFFF;
            for (const BYTE* pbyte = pname; pbyte != pend; ++pbyte)
                checksum = (checksum >> 8) ^ table[(checksum ^ *pbyte) & 0xFF];
            if (~checksum != ReadBigDWord(pend))
                return false;
            if (memcmp(pname, "IDAT", 4) == 0)
                bPixels = true;
            if (memcmp(pname, "IEND", 4) == 0)
                return bPixels;
            offset += (size_t)length + 12;
        }
        return false;
    }

    // What only one kind of file has
    struct FileDetails {
        double   gammaChange;   // .png: see ReadPNGInfo
        bool     bGammaTwice;
        uint32_t offset;        // .bmp: of the pixels
        int      bits;
        bool     bPacked;       // or with its own color masks
        bool     bTopDown;
    };

    HRESULT ReadBMPInfo(const BYTE* p, size_t cb, PictureInfo& info, FileDetails& details)
    {
        if (cb < 54 || ReadDWord(p + 14) < 40)
            return c_hrNotAPicture;
        const int64_t width = (int32_t)ReadDWord(p + 18), height = (int32_t)ReadDWord(p + 22);
        details.offset   = ReadDWord(p + 10);
        details.bits     = ReadWord(p + 28);
        details.bPacked  = ReadDWord(p + 30) == BI_RGB;
        details.bTopDown = height < 0;
        if (!IsSideAllowed(width) || !IsSideAllowed(height < 0 ? -height : height))
            return c_hrNotAPicture;

        info.width  = (int)width;
        info.height = (int)(height < 0 ? -height : height);

        // rows are padded to 4 bytes; only the old run-length kinds may have fewer bytes than that
        const uint32_t compression = ReadDWord(p + 30);
        const uint64_t cbPixels = (uint64_t)((width * details.bits + 31) / 32 * 4) * info.height;
        if (compression != BI_RLE8 && compression != BI_RLE4 && (details.offset > cb || cb - details.offset < cbPixels))
            return c_hrNotAPicture;

        info.format = details.bits == 32                   ? D3DFMT_A8R8G8B8
                    : details.bits == 16 && details.bPacked ? D3DFMT_A1R5G5B5
                    :                                       D3DFMT_X8R8G8B8;
        return S_OK;
    }

    HRESULT ReadDDSInfo(const BYTE* p, size_t cb, PictureInfo& info)
    {
        DirectX::TexMetadata metadata;
        DirectX::DDSMetaData header;
        const HRESULT hr = DirectX::GetMetadataFromDDSMemoryEx(p, cb, DirectX::DDS_FLAGS_NONE, metadata, &header);
        if (FAILED(hr))
            return hr;
        if (metadata.dimension != DirectX::TEX_DIMENSION_TEXTURE2D || metadata.arraySize != 1 ||
                metadata.width > (size_t)c_cMaxPictureSide || metadata.height > (size_t)c_cMaxPictureSide)
            return c_hrNotAPicture;

        const bool bAlpha = (header.flags & 0x3) != 0 || (header.fourCC != 0 && DirectX::HasAlpha(metadata.format));
        info.width      = (int)metadata.width;
        info.height     = (int)metadata.height;
        info.cMipLevels = (int)metadata.mipLevels;
        info.bDDS       = true;
        info.format     = metadata.format == DXGI_FORMAT_B5G6R5_UNORM   ? D3DFMT_R5G6B5
                        : metadata.format == DXGI_FORMAT_B5G5R5A1_UNORM ? D3DFMT_A1R5G5B5
                        : bAlpha                                        ? D3DFMT_A8R8G8B8
                        :                                                 D3DFMT_X8R8G8B8;
        return S_OK;
    }

    HRESULT ReadInfo(FileKind kind, const BYTE* p, size_t cb, PictureInfo& info, FileDetails& details)
    {
        info.width = info.height = 0;
        info.cMipLevels = 1;
        info.bDDS = false;
        info.format = D3DFMT_X8R8G8B8;
        switch (kind) {
            case FileKindPNG: return ReadPNGInfo(p, cb, info, details.gammaChange, details.bGammaTwice);
            case FileKindBMP: return ReadBMPInfo(p, cb, info, details);
            case FileKindDDS: return ReadDDSInfo(p, cb, info);
            case FileKindJPEG: {
                ComScope com;
                DirectX::TexMetadata metadata;
                const HRESULT hr = DirectX::GetMetadataFromWICMemory(p, cb, DirectX::WIC_FLAGS_IGNORE_SRGB, metadata);
                if (FAILED(hr))
                    return hr;
                if (metadata.width > (size_t)c_cMaxPictureSide || metadata.height > (size_t)c_cMaxPictureSide)
                    return c_hrNotAPicture;
                info.width  = (int)metadata.width;
                info.height = (int)metadata.height;
                return S_OK;
            }
            default: return c_hrNotAPicture;
        }
    }

    // Pixels as they were read, in a Picture's format
    struct Source : RawPicture {
        std::vector<BYTE> storage;

        void Allocate(const PictureInfo& info)
        {
            format = info.format;
            width  = info.width;
            height = info.height;
            pitch  = width * GetPixelBytes(format);
            storage.resize((size_t)pitch * height);
            pdata  = storage.data();
        }
        BYTE* GetRow(int y) { return storage.data() + (size_t)y * pitch; }
    };

    // WIC gives such a picture no alpha, but D3DX does
    void ReadBMP32(const BYTE* p, const PictureInfo& info, const FileDetails& details, Source& source)
    {
        const size_t pitch = (size_t)info.width * 4;
        source.Allocate(info);
        for (int y = 0; y < info.height; ++y)
            memcpy(source.GetRow(y), p + details.offset + pitch * (details.bTopDown ? y : info.height - 1 - y), pitch);
    }

    // From what DirectXTex made of the file to a Picture's format
    HRESULT TakeImage(const DirectX::Image& image, const PictureInfo& info, Source& source)
    {
        if (image.width != (size_t)info.width || image.height != (size_t)info.height)
            return c_hrNotAPicture;

        const bool bSame16 = (image.format == DXGI_FORMAT_B5G6R5_UNORM && info.format == D3DFMT_R5G6B5) ||
                             (image.format == DXGI_FORMAT_B5G5R5A1_UNORM && info.format == D3DFMT_A1R5G5B5);
        const bool bSame32 = image.format == DXGI_FORMAT_B8G8R8A8_UNORM || image.format == DXGI_FORMAT_B8G8R8X8_UNORM;
        const bool bSwap   = image.format == DXGI_FORMAT_R8G8B8A8_UNORM;
        const bool bGray   = image.format == DXGI_FORMAT_R8_UNORM;

        const bool b16 = GetPixelBytes(info.format) == 2;
        if (b16 ? !bSame16 : !(bSame32 || bSwap || bGray)) {
            ScratchImage converted;
            const DXGI_FORMAT format = b16 ? (info.format == D3DFMT_R5G6B5 ? DXGI_FORMAT_B5G6R5_UNORM : DXGI_FORMAT_B5G5R5A1_UNORM)
                                           : DXGI_FORMAT_B8G8R8A8_UNORM;
            const HRESULT hr = DirectX::IsCompressed(image.format)
                ? DirectX::Decompress(image, format, converted)
                : DirectX::Convert(image, format, DirectX::TEX_FILTER_FORCE_NON_WIC, 0.5f, converted);
            return FAILED(hr) ? hr : TakeImage(*converted.GetImage(0, 0, 0), info, source);
        }

        source.Allocate(info);
        const uint32_t alpha = info.format == D3DFMT_X8R8G8B8 ? c_opaqueBlack : 0;
        for (int y = 0; y < info.height; ++y) {
            const BYTE* pin = image.pixels + image.rowPitch * y;
            uint32_t* pout = (uint32_t*)source.GetRow(y);
            if (bSame16 || (bSame32 && alpha == 0)) {
                memcpy(pout, pin, source.pitch);
            } else if (bGray) {
                for (int x = 0; x < info.width; ++x)
                    pout[x] = pin[x] * 0x010101u | c_opaqueBlack;
            } else if (bSame32) {
                for (int x = 0; x < info.width; ++x)
                    pout[x] = ((const uint32_t*)pin)[x] | alpha;
            } else {
                for (int x = 0; x < info.width; ++x) {
                    const uint32_t pixel = ((const uint32_t*)pin)[x];
                    pout[x] = (pixel & 0xFF00FF00) | ((pixel >> 16) & 0xFF) | ((pixel & 0xFF) << 16) | alpha;
                }
            }
        }
        return S_OK;
    }

    void ChangeGamma(Source& source, double gammaChange, bool bTwice)
    {
        BYTE table[256];
        for (int i = 0; i < 256; ++i)
            table[i] = (BYTE)(pow(i / 255.0, gammaChange) * 255 + 0.5);
        for (size_t i = 0; i < source.storage.size(); ++i) {
            if ((i & 3) != 3)
                source.storage[i] = bTwice ? table[table[source.storage[i]]] : table[source.storage[i]];
        }
    }

    // Gives the picture and, from a .dds, as many of its own small versions as are wanted
    HRESULT ReadPictureFile(const BYTE* p, size_t cb, int cMipLevels, std::vector<Source>& sources)
    {
        const FileKind kind = GetFileKind(p, cb);
        PictureInfo info;
        FileDetails details = {};
        HRESULT hr = ReadInfo(kind, p, cb, info, details);
        if (FAILED(hr))
            return hr;
        sources.resize(1);
        if (kind == FileKindBMP && details.bits == 32 && details.bPacked) {
            ReadBMP32(p, info, details, sources[0]);
            return S_OK;
        }

        if (kind == FileKindPNG && !IsWholePNG(p, cb))
            return c_hrNotAPicture;

        ScratchImage image;
        if (kind == FileKindDDS) {
            hr = DirectX::LoadFromDDSMemory(p, cb, DirectX::DDS_FLAGS_EXPAND_LUMINANCE, NULL, image);
        } else {
            ComScope com;
            hr = DirectX::LoadFromWICMemory(p, cb, DirectX::WIC_FLAGS_IGNORE_SRGB, NULL, image);
        }
        if (FAILED(hr))
            return hr;
        hr = TakeImage(*image.GetImage(0, 0, 0), info, sources[0]);
        for (int level = 1; SUCCEEDED(hr) && level < info.cMipLevels && (cMipLevels < 1 || level < cMipLevels); ++level) {
            PictureInfo infoLevel = info;
            infoLevel.width  = std::max(1, info.width >> level);
            infoLevel.height = std::max(1, info.height >> level);
            sources.push_back(Source());
            hr = TakeImage(*image.GetImage(level, 0, 0), infoLevel, sources.back());
        }

        Source& source = sources[0];
        if (SUCCEEDED(hr) && kind == FileKindBMP && info.format == D3DFMT_A1R5G5B5) {
            // the 16th bit of such a file means nothing
            for (int y = 0; y < info.height; ++y)
                for (int x = 0; x < info.width; ++x)
                    ((uint16_t*)source.GetRow(y))[x] |= 0x8000;
        }
        if (SUCCEEDED(hr) && details.gammaChange != 0)
            ChangeGamma(source, details.gammaChange, details.bGammaTwice);
        return hr;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Resizing and changing the format, as D3DX does it by default (D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER)
    //
    //////////////////////////////////////////////////////////////////////////////

    struct Share {
        int   target;
        float weight;
    };

    // Which target pixels each source pixel of a row or column goes into, and how much of it
    struct ShareList {
        std::vector<Share> shares;
        std::vector<int>   ends;        // of each source pixel's shares, which follow those of the pixel before
    };

    // The part of a triangle from -1 to 1 with area 1 that is left of t
    double GetTriangleArea(double t)
    {
        if (t <= -1) return 0;
        if (t <=  0) return (t + 1) * (t + 1) / 2;
        if (t <   1) return 1 - (1 - t) * (1 - t) / 2;
        return 1;
    }

    // In between source pixels the color changes evenly, and a target pixel is the average over what it covers. The picture's
    // opposite edges are neighbors.
    ShareList GetShares(int cSource, int cTarget)
    {
        std::vector<std::vector<Share>> bySource(cSource);
        const double scale = (double)cSource / cTarget;
        for (int target = 0; target < cTarget; ++target) {
            const double from = target * scale, to = (target + 1) * scale;
            for (int source = (int)floor(from - 1.5); source <= (int)ceil(to + 0.5); ++source) {
                const double center = source + 0.5;
                const double weight = (GetTriangleArea(to - center) - GetTriangleArea(from - center)) / scale;
                if (weight > 1e-9)
                    bySource[((source % cSource) + cSource) % cSource].push_back({ target, (float)weight });
            }
        }

        ShareList list;
        for (const std::vector<Share>& shares : bySource) {
            list.shares.insert(list.shares.end(), shares.begin(), shares.end());
            list.ends.push_back((int)list.shares.size());
        }
        return list;
    }

    // How a format's blue, green, red and alpha are read and written. A color that is missing its alpha gets it from opaque.
    struct Channels {
        bool     b16;
        uint32_t opaque;    // or this into a pixel
        uint32_t black;     // what a pixel is then, if it is black and not see-through
        __m128i  masks;     // 16 bits only
        __m128   toOne;     // from the masked number to 0 to 1
        __m128   most;      // the highest number the format has for each

        explicit Channels(D3DFORMAT format) : b16(GetPixelBytes(format) == 2)
        {
            if (format == D3DFMT_R5G6B5) {
                opaque = black = 0x10000;
                masks = _mm_setr_epi32(0x1F, 0x7E0, 0xF800, 0x10000);
                toOne = _mm_setr_ps(1 / 31.0f, 1 / 2016.0f, 1 / 63488.0f, 1 / 65536.0f);
                most  = _mm_setr_ps(31, 63, 31, 1);
            } else if (format == D3DFMT_A1R5G5B5) {
                opaque = 0;
                black = 0x8000;
                masks = _mm_setr_epi32(0x1F, 0x3E0, 0x7C00, 0x8000);
                toOne = _mm_setr_ps(1 / 31.0f, 1 / 992.0f, 1 / 31744.0f, 1 / 32768.0f);
                most  = _mm_setr_ps(31, 31, 31, 1);
            } else {
                opaque = format == D3DFMT_X8R8G8B8 ? c_opaqueBlack : 0;
                black = c_opaqueBlack;
                masks = _mm_setzero_si128();
                toOne = _mm_set1_ps(1 / 255.0f);
                most  = _mm_set1_ps(255);
            }
        }
    };

    // The game is built without the optimizer, and the next three functions are where the time goes. Hence the plain loops.

    // Gives each pixel's blue, green, red and alpha, still to be multiplied by toOne
    void ReadRow(const BYTE* pin, int width, const Channels& channels, bool bBlackIsClear, __m128* pout)
    {
        const uint32_t opaque = channels.opaque, black = channels.black;
        const __m128i zero = _mm_setzero_si128(), masks = channels.masks;
        if (channels.b16) {
            for (int x = 0; x < width; ++x) {
                uint32_t pixel = ((const uint16_t*)pin)[x] | opaque;
                if (bBlackIsClear && pixel == black)
                    pixel = 0;
                pout[x] = _mm_cvtepi32_ps(_mm_and_si128(_mm_set1_epi32((int)pixel), masks));
            }
        } else {
            for (int x = 0; x < width; ++x) {
                uint32_t pixel = ((const uint32_t*)pin)[x] | opaque;
                if (bBlackIsClear && pixel == black)
                    pixel = 0;
                pout[x] = _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)pixel), zero), zero));
            }
        }
    }

    // Adds a row to pout, shrunk or stretched as columns says
    void AddRow(const __m128* pin, int width, const ShareList& columns, __m128* pout)
    {
        const Share* pshare = columns.shares.data();
        const Share* const pshares = pshare;
        const int* const pends = columns.ends.data();
        for (int x = 0; x < width; ++x) {
            const __m128 color = pin[x];
            for (const Share* const pend = pshares + pends[x]; pshare != pend; ++pshare)
                pout[pshare->target] = _mm_add_ps(pout[pshare->target], _mm_mul_ps(color, _mm_load1_ps(&pshare->weight)));
        }
    }

    void AddWeighted(const __m128* pin, int width, __m128 weight, __m128* pout)
    {
        for (int x = 0; x < width; ++x)
            pout[x] = _mm_add_ps(pout[x], _mm_mul_ps(pin[x], weight));
    }

    // Writes blue, green, red and alpha from 0 to 1. D3DX breaks up bands of color with a 4 by 4 pattern, which goes along the
    // first row from the left, along the next from the right, and so on.
    void WriteRow(const __m128* pin, int y, D3DFORMAT format, int width, BYTE* pout)
    {
        static const float c_pattern[4][4] = {
            { 31, 15, 27, 11 },
            {  7, 23,  3, 19 },
            { 25,  9, 29, 13 },
            {  1, 17,  5, 21 },
        };
        const Channels channels(format);
        const uint32_t opaque = format == D3DFMT_X8R8G8B8 ? c_opaqueBlack : 0;
        for (int x = 0; x < width; ++x) {
            const __m128 bias = _mm_set1_ps(c_pattern[y & 3][(y & 1 ? width - 1 - x : x) & 3] / 32);
            const __m128i color = _mm_cvttps_epi32(_mm_min_ps(_mm_add_ps(_mm_mul_ps(pin[x], channels.most), bias), channels.most));
            if (channels.b16) {
                int c[4];
                _mm_storeu_si128((__m128i*)c, color);
                ((uint16_t*)pout)[x] = (uint16_t)(format == D3DFMT_R5G6B5 ? c[0] | (c[1] << 5) | (c[2] << 11)
                                                                          : c[0] | (c[1] << 5) | (c[2] << 10) | (c[3] << 15));
            } else {
                const __m128i words = _mm_packs_epi32(color, color);
                ((uint32_t*)pout)[x] = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(words, words)) | opaque;
            }
        }
    }

    // Zeroed colors, aligned as they need to be: a vector of them may not be
    class Colors {
    private:
        std::vector<float> m_memory;

    public:
        explicit Colors(size_t count) : m_memory(count * 4 + 3, 0.0f) {}
        __m128* Get() { return (__m128*)(((uintptr_t)m_memory.data() + 15) & ~(uintptr_t)15); }
    };

    // Goes through the source once, so only the target has to be in memory as numbers
    void Resize(const RawPicture& raw, bool bBlackIsClear, Picture& picture, const PictureLevel& level)
    {
        const ShareList columns = GetShares(raw.width, level.width);
        const ShareList rows    = GetShares(raw.height, level.height);
        const Channels channels(raw.format);

        Colors source(raw.width), row(level.width), target((size_t)level.width * level.height);
        int share = 0;
        for (int y = 0; y < raw.height; ++y) {
            ReadRow(raw.pdata + (ptrdiff_t)y * raw.pitch, raw.width, channels, bBlackIsClear, source.Get());
            memset(row.Get(), 0, level.width * sizeof(__m128));
            AddRow(source.Get(), raw.width, columns, row.Get());
            for (; share < rows.ends[y]; ++share) {
                AddWeighted(row.Get(), level.width, _mm_mul_ps(channels.toOne, _mm_set1_ps(rows.shares[share].weight)),
                            target.Get() + (size_t)rows.shares[share].target * level.width);
            }
        }
        for (int y = 0; y < level.height; ++y) {
            WriteRow(target.Get() + (size_t)y * level.width, y, picture.format, level.width,
                     picture.pixels.data() + level.offset + (size_t)y * level.pitch);
        }
    }

    void CopySameSize(const RawPicture& raw, bool bBlackIsClear, Picture& picture, const PictureLevel& level)
    {
        if (raw.format != picture.format && raw.format != D3DFMT_X8R8G8B8) {
            // only from R5G6B5 to A8R8G8B8, for a see-through black
            const Channels channels(raw.format);
            Colors source(raw.width), row(raw.width);
            for (int y = 0; y < raw.height; ++y) {
                ReadRow(raw.pdata + (ptrdiff_t)y * raw.pitch, raw.width, channels, bBlackIsClear, source.Get());
                memset(row.Get(), 0, raw.width * sizeof(__m128));
                AddWeighted(source.Get(), raw.width, channels.toOne, row.Get());
                WriteRow(row.Get(), y, picture.format, level.width, picture.pixels.data() + level.offset + (size_t)y * level.pitch);
            }
            return;
        }

        const uint32_t opaque = raw.format == D3DFMT_X8R8G8B8 ? c_opaqueBlack : 0;
        for (int y = 0; y < raw.height; ++y) {
            const BYTE* pin = raw.pdata + (ptrdiff_t)y * raw.pitch;
            BYTE* pout = picture.pixels.data() + level.offset + (size_t)y * level.pitch;
            if (GetPixelBytes(raw.format) == 2) {
                memcpy(pout, pin, level.pitch);
                for (int x = 0; bBlackIsClear && x < raw.width; ++x) {
                    if (((uint16_t*)pout)[x] == 0x8000)
                        ((uint16_t*)pout)[x] = 0;
                }
            } else {
                for (int x = 0; x < raw.width; ++x) {
                    const uint32_t pixel = ((const uint32_t*)pin)[x] | opaque;
                    ((uint32_t*)pout)[x] = bBlackIsClear && pixel == c_opaqueBlack ? 0 : pixel;
                }
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Small versions, as D3DX does them by default (D3DX_FILTER_BOX): each pixel is the average of four in the version before,
    // rounded to nearest. An odd row or column at the end is left out.
    //
    //////////////////////////////////////////////////////////////////////////////

    template<class PixelType>
    void MakeSmallVersion(const Picture& picture, const PictureLevel& from, const PictureLevel& to, const uint32_t (&masks)[4], BYTE* pout)
    {
        for (int y = 0; y < to.height; ++y) {
            const BYTE* prows = picture.pixels.data() + from.offset;
            const PixelType* prow0 = (const PixelType*)(prows + (size_t)from.pitch * std::min(2 * y,     from.height - 1));
            const PixelType* prow1 = (const PixelType*)(prows + (size_t)from.pitch * std::min(2 * y + 1, from.height - 1));
            for (int x = 0; x < to.width; ++x) {
                const int x0 = std::min(2 * x, from.width - 1), x1 = std::min(2 * x + 1, from.width - 1);
                uint32_t result = 0;
                for (uint32_t mask : masks) {
                    const uint64_t half = (uint64_t)(mask & (0 - mask)) * 2;
                    const uint64_t sum = (uint64_t)(prow0[x0] & mask) + (prow0[x1] & mask) + (prow1[x0] & mask) + (prow1[x1] & mask);
                    result |= (uint32_t)((sum + half) / 4) & mask;
                }
                ((PixelType*)(pout + (size_t)to.pitch * y))[x] = (PixelType)result;
            }
        }
    }

    void MakeSmallVersions(Picture& picture, size_t first)
    {
        static const uint32_t c_masks32[4]   = { 0xFF, 0xFF00, 0xFF0000, 0xFF000000 };
        static const uint32_t c_masks565[4]  = { 0x1F, 0x7E0, 0xF800, 0 };
        static const uint32_t c_masks1555[4] = { 0x1F, 0x3E0, 0x7C00, 0x8000 };
        for (size_t i = first; i < picture.levels.size(); ++i) {
            const PictureLevel& from = picture.levels[i - 1];
            const PictureLevel& to   = picture.levels[i];
            BYTE* pout = picture.pixels.data() + to.offset;
            if (GetPixelBytes(picture.format) == 4)
                MakeSmallVersion<uint32_t>(picture, from, to, c_masks32, pout);
            else
                MakeSmallVersion<uint16_t>(picture, from, to, picture.format == D3DFMT_R5G6B5 ? c_masks565 : c_masks1555, pout);
        }
    }

    void AddLevels(Picture& picture, int width, int height, int cMipLevels)
    {
        size_t offset = 0;
        while (true) {
            const PictureLevel level = { width, height, width * GetPixelBytes(picture.format), offset };
            picture.levels.push_back(level);
            offset += (size_t)level.pitch * height;
            if ((width == 1 && height == 1) || (int)picture.levels.size() == cMipLevels)
                break;
            width  = std::max(1, width / 2);
            height = std::max(1, height / 2);
        }
        picture.pixels.resize(offset);
    }

    // Each of the sources fills one level, resized to it if needed; the levels after those are made from the last
    HRESULT Finish(const RawPicture* const* psources, size_t cSources, const PictureOptions& options, Picture& picture)
    {
        const RawPicture& raw = *psources[0];
        const int width  = options.width  != 0 ? options.width  : raw.width;
        const int height = options.height != 0 ? options.height : raw.height;
        if (!IsSideAllowed(width) || !IsSideAllowed(height))
            return E_INVALIDARG;

        picture.format = options.bBlackIsClear && (raw.format == D3DFMT_X8R8G8B8 || raw.format == D3DFMT_R5G6B5)
            ? D3DFMT_A8R8G8B8
            : raw.format;
        AddLevels(picture, width, height, options.cMipLevels);
        const size_t cFilled = std::min(cSources, picture.levels.size());
        for (size_t i = 0; i < cFilled; ++i) {
            const PictureLevel& level = picture.levels[i];
            if (level.width == psources[i]->width && level.height == psources[i]->height)
                CopySameSize(*psources[i], options.bBlackIsClear, picture, level);
            else
                Resize(*psources[i], options.bBlackIsClear, picture, level);
        }
        MakeSmallVersions(picture, cFilled);
        return S_OK;
    }

    // Runs a part of the loading, and leaves the picture empty if it fails or memory runs out
    template<class Function>
    HRESULT Load(Picture& picture, Function function)
    {
        HRESULT hr;
        picture = Picture();
        try {
            hr = function();
        } catch (const std::exception&) {
            hr = E_OUTOFMEMORY;
        }
        if (FAILED(hr))
            picture = Picture();
        return hr;
    }
}

HRESULT ReadPictureInfo(const void* pdata, size_t cb, PictureInfo& info)
{
    FileDetails details = {};
    const BYTE* p = (const BYTE*)pdata;
    return p == NULL ? E_POINTER : ReadInfo(GetFileKind(p, cb), p, cb, info, details);
}

HRESULT LoadPicture(const void* pdata, size_t cb, const PictureOptions& options, Picture& picture)
{
    if (pdata == NULL)
        return E_POINTER;
    return Load(picture, [&]() -> HRESULT {
        std::vector<Source> sources;
        const HRESULT hr = ReadPictureFile((const BYTE*)pdata, cb, options.cMipLevels, sources);
        if (FAILED(hr))
            return hr;
        std::vector<const RawPicture*> psources;
        for (const Source& source : sources)
            psources.push_back(&source);
        return Finish(psources.data(), psources.size(), options, picture);
    });
}

HRESULT LoadPicture(const RawPicture& raw, const PictureOptions& options, Picture& picture)
{
    if (raw.pdata == NULL)
        return E_POINTER;
    return Load(picture, [&]() -> HRESULT {
        if (!IsFormatAllowed(raw.format) || !IsSideAllowed(raw.width) || !IsSideAllowed(raw.height))
            return E_INVALIDARG;
        if (abs(raw.pitch) < raw.width * GetPixelBytes(raw.format))
            return E_INVALIDARG;
        const RawPicture* psource = &raw;
        return Finish(&psource, 1, options, picture);
    });
}
