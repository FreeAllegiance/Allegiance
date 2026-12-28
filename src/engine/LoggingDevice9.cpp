#include "LoggingDevice9.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <new>
#include <set>
#include <unordered_map>
#include <vector>

namespace {
    //////////////////////////////////////////////////////////////////////////
    //
    // Hashes
    //
    //////////////////////////////////////////////////////////////////////////

    const uint64_t c_hashStart = 0xcbf29ce484222325ull;

    uint64_t HashBytes(const void* pdata, size_t cb, uint64_t hash = c_hashStart)
    {
        const uint64_t prime = 0x9E3779B97F4A7C15ull;
        const BYTE* pb = (const BYTE*)pdata;
        hash ^= cb * prime;
        for (; cb >= 8; cb -= 8, pb += 8) {
            uint64_t value;
            memcpy(&value, pb, 8);
            hash = (hash ^ value) * prime;
            hash ^= hash >> 32;
        }
        uint64_t rest = 0;
        memcpy(&rest, pb, cb);
        hash = (hash ^ rest) * prime;
        return hash ^ (hash >> 32);
    }

    uint64_t Mix(uint64_t hash, uint64_t value)
    {
        return HashBytes(&value, sizeof(value), hash);
    }

    //////////////////////////////////////////////////////////////////////////
    //
    // Values as text
    //
    //////////////////////////////////////////////////////////////////////////

    std::string Text(const char* szFormat, ...)
    {
        char sz[1024];
        va_list args;
        va_start(args, szFormat);
        _vsnprintf_s(sz, _TRUNCATE, szFormat, args);
        va_end(args);
        return sz;
    }

    struct Name {
        DWORD       value;
        const char* szName;
    };

    template<size_t c>
    const char* FindName(const Name (&names)[c], DWORD value)
    {
        for (const Name& name : names) {
            if (name.value == value)
                return name.szName;
        }
        return nullptr;
    }

    template<size_t c>
    std::string NameText(const Name (&names)[c], DWORD value)
    {
        const char* szName = FindName(names, value);
        return szName ? szName : Text("%u", value);
    }

#define NAME(prefix, name) { (DWORD)prefix##name, #name }

    const Name c_formats[] = {
        NAME(D3DFMT_, UNKNOWN), NAME(D3DFMT_, R8G8B8), NAME(D3DFMT_, A8R8G8B8), NAME(D3DFMT_, X8R8G8B8), NAME(D3DFMT_, R5G6B5),
        NAME(D3DFMT_, X1R5G5B5), NAME(D3DFMT_, A1R5G5B5), NAME(D3DFMT_, A4R4G4B4), NAME(D3DFMT_, A8), NAME(D3DFMT_, X4R4G4B4),
        NAME(D3DFMT_, A2B10G10R10), NAME(D3DFMT_, A8B8G8R8), NAME(D3DFMT_, X8B8G8R8), NAME(D3DFMT_, A2R10G10B10), NAME(D3DFMT_, P8),
        NAME(D3DFMT_, L8), NAME(D3DFMT_, A8L8), NAME(D3DFMT_, A4L4), NAME(D3DFMT_, V8U8), NAME(D3DFMT_, DXT1), NAME(D3DFMT_, DXT2),
        NAME(D3DFMT_, DXT3), NAME(D3DFMT_, DXT4), NAME(D3DFMT_, DXT5), NAME(D3DFMT_, D16_LOCKABLE), NAME(D3DFMT_, D32),
        NAME(D3DFMT_, D15S1), NAME(D3DFMT_, D24S8), NAME(D3DFMT_, D24X8), NAME(D3DFMT_, D24X4S4), NAME(D3DFMT_, D16),
        NAME(D3DFMT_, INDEX16), NAME(D3DFMT_, INDEX32),
    };

    const Name c_primitives[] = {
        NAME(D3DPT_, POINTLIST), NAME(D3DPT_, LINELIST), NAME(D3DPT_, LINESTRIP), NAME(D3DPT_, TRIANGLELIST),
        NAME(D3DPT_, TRIANGLESTRIP), NAME(D3DPT_, TRIANGLEFAN),
    };

    const Name c_pools[] = {
        NAME(D3DPOOL_, DEFAULT), NAME(D3DPOOL_, MANAGED), NAME(D3DPOOL_, SYSTEMMEM), NAME(D3DPOOL_, SCRATCH),
    };

    const Name c_results[] = {
        { (DWORD)S_OK, "S_OK" }, { (DWORD)E_FAIL, "E_FAIL" }, { (DWORD)E_NOINTERFACE, "E_NOINTERFACE" }, { (DWORD)E_OUTOFMEMORY, "E_OUTOFMEMORY" },
        { (DWORD)D3DERR_INVALIDCALL, "D3DERR_INVALIDCALL" }, { (DWORD)D3DERR_NOTAVAILABLE, "D3DERR_NOTAVAILABLE" },
        { (DWORD)D3DERR_OUTOFVIDEOMEMORY, "D3DERR_OUTOFVIDEOMEMORY" }, { (DWORD)D3DERR_DEVICELOST, "D3DERR_DEVICELOST" },
        { (DWORD)D3DERR_DEVICENOTRESET, "D3DERR_DEVICENOTRESET" }, { (DWORD)D3DERR_NOTFOUND, "D3DERR_NOTFOUND" },
        { (DWORD)D3DERR_DRIVERINTERNALERROR, "D3DERR_DRIVERINTERNALERROR" }, { (DWORD)D3DERR_MOREDATA, "D3DERR_MOREDATA" },
        { (DWORD)D3DOK_NOAUTOGEN, "D3DOK_NOAUTOGEN" }, { (DWORD)S_FALSE, "S_FALSE" },
    };

    const Name c_renderStates[] = {
        NAME(D3DRS_, ZENABLE), NAME(D3DRS_, FILLMODE), NAME(D3DRS_, SHADEMODE), NAME(D3DRS_, ZWRITEENABLE), NAME(D3DRS_, ALPHATESTENABLE),
        NAME(D3DRS_, LASTPIXEL), NAME(D3DRS_, SRCBLEND), NAME(D3DRS_, DESTBLEND), NAME(D3DRS_, CULLMODE), NAME(D3DRS_, ZFUNC),
        NAME(D3DRS_, ALPHAREF), NAME(D3DRS_, ALPHAFUNC), NAME(D3DRS_, DITHERENABLE), NAME(D3DRS_, ALPHABLENDENABLE), NAME(D3DRS_, FOGENABLE),
        NAME(D3DRS_, SPECULARENABLE), NAME(D3DRS_, FOGCOLOR), NAME(D3DRS_, FOGTABLEMODE), NAME(D3DRS_, FOGSTART), NAME(D3DRS_, FOGEND),
        NAME(D3DRS_, FOGDENSITY), NAME(D3DRS_, RANGEFOGENABLE), NAME(D3DRS_, STENCILENABLE), NAME(D3DRS_, STENCILFAIL),
        NAME(D3DRS_, STENCILZFAIL), NAME(D3DRS_, STENCILPASS), NAME(D3DRS_, STENCILFUNC), NAME(D3DRS_, STENCILREF), NAME(D3DRS_, STENCILMASK),
        NAME(D3DRS_, STENCILWRITEMASK), NAME(D3DRS_, TEXTUREFACTOR), NAME(D3DRS_, WRAP0), NAME(D3DRS_, WRAP1), NAME(D3DRS_, WRAP2),
        NAME(D3DRS_, WRAP3), NAME(D3DRS_, WRAP4), NAME(D3DRS_, WRAP5), NAME(D3DRS_, WRAP6), NAME(D3DRS_, WRAP7), NAME(D3DRS_, CLIPPING),
        NAME(D3DRS_, LIGHTING), NAME(D3DRS_, AMBIENT), NAME(D3DRS_, FOGVERTEXMODE), NAME(D3DRS_, COLORVERTEX), NAME(D3DRS_, LOCALVIEWER),
        NAME(D3DRS_, NORMALIZENORMALS), NAME(D3DRS_, DIFFUSEMATERIALSOURCE), NAME(D3DRS_, SPECULARMATERIALSOURCE),
        NAME(D3DRS_, AMBIENTMATERIALSOURCE), NAME(D3DRS_, EMISSIVEMATERIALSOURCE), NAME(D3DRS_, VERTEXBLEND), NAME(D3DRS_, CLIPPLANEENABLE),
        NAME(D3DRS_, POINTSIZE), NAME(D3DRS_, POINTSIZE_MIN), NAME(D3DRS_, POINTSPRITEENABLE), NAME(D3DRS_, POINTSCALEENABLE),
        NAME(D3DRS_, POINTSCALE_A), NAME(D3DRS_, POINTSCALE_B), NAME(D3DRS_, POINTSCALE_C), NAME(D3DRS_, MULTISAMPLEANTIALIAS),
        NAME(D3DRS_, MULTISAMPLEMASK), NAME(D3DRS_, PATCHEDGESTYLE), NAME(D3DRS_, DEBUGMONITORTOKEN), NAME(D3DRS_, POINTSIZE_MAX),
        NAME(D3DRS_, INDEXEDVERTEXBLENDENABLE), NAME(D3DRS_, COLORWRITEENABLE), NAME(D3DRS_, TWEENFACTOR), NAME(D3DRS_, BLENDOP),
        NAME(D3DRS_, POSITIONDEGREE), NAME(D3DRS_, NORMALDEGREE), NAME(D3DRS_, SCISSORTESTENABLE), NAME(D3DRS_, SLOPESCALEDEPTHBIAS),
        NAME(D3DRS_, ANTIALIASEDLINEENABLE), NAME(D3DRS_, MINTESSELLATIONLEVEL), NAME(D3DRS_, MAXTESSELLATIONLEVEL),
        NAME(D3DRS_, ADAPTIVETESS_X), NAME(D3DRS_, ADAPTIVETESS_Y), NAME(D3DRS_, ADAPTIVETESS_Z), NAME(D3DRS_, ADAPTIVETESS_W),
        NAME(D3DRS_, ENABLEADAPTIVETESSELLATION), NAME(D3DRS_, TWOSIDEDSTENCILMODE), NAME(D3DRS_, CCW_STENCILFAIL),
        NAME(D3DRS_, CCW_STENCILZFAIL), NAME(D3DRS_, CCW_STENCILPASS), NAME(D3DRS_, CCW_STENCILFUNC), NAME(D3DRS_, COLORWRITEENABLE1),
        NAME(D3DRS_, COLORWRITEENABLE2), NAME(D3DRS_, COLORWRITEENABLE3), NAME(D3DRS_, BLENDFACTOR), NAME(D3DRS_, SRGBWRITEENABLE),
        NAME(D3DRS_, DEPTHBIAS), NAME(D3DRS_, WRAP8), NAME(D3DRS_, WRAP9), NAME(D3DRS_, WRAP10), NAME(D3DRS_, WRAP11), NAME(D3DRS_, WRAP12),
        NAME(D3DRS_, WRAP13), NAME(D3DRS_, WRAP14), NAME(D3DRS_, WRAP15), NAME(D3DRS_, SEPARATEALPHABLENDENABLE), NAME(D3DRS_, SRCBLENDALPHA),
        NAME(D3DRS_, DESTBLENDALPHA), NAME(D3DRS_, BLENDOPALPHA),
    };

    const Name c_stageStates[] = {
        NAME(D3DTSS_, COLOROP), NAME(D3DTSS_, COLORARG1), NAME(D3DTSS_, COLORARG2), NAME(D3DTSS_, ALPHAOP), NAME(D3DTSS_, ALPHAARG1),
        NAME(D3DTSS_, ALPHAARG2), NAME(D3DTSS_, BUMPENVMAT00), NAME(D3DTSS_, BUMPENVMAT01), NAME(D3DTSS_, BUMPENVMAT10),
        NAME(D3DTSS_, BUMPENVMAT11), NAME(D3DTSS_, TEXCOORDINDEX), NAME(D3DTSS_, BUMPENVLSCALE), NAME(D3DTSS_, BUMPENVLOFFSET),
        NAME(D3DTSS_, TEXTURETRANSFORMFLAGS), NAME(D3DTSS_, COLORARG0), NAME(D3DTSS_, ALPHAARG0), NAME(D3DTSS_, RESULTARG),
        NAME(D3DTSS_, CONSTANT),
    };

    const Name c_samplerStates[] = {
        NAME(D3DSAMP_, ADDRESSU), NAME(D3DSAMP_, ADDRESSV), NAME(D3DSAMP_, ADDRESSW), NAME(D3DSAMP_, BORDERCOLOR), NAME(D3DSAMP_, MAGFILTER),
        NAME(D3DSAMP_, MINFILTER), NAME(D3DSAMP_, MIPFILTER), NAME(D3DSAMP_, MIPMAPLODBIAS), NAME(D3DSAMP_, MAXMIPLEVEL),
        NAME(D3DSAMP_, MAXANISOTROPY), NAME(D3DSAMP_, SRGBTEXTURE), NAME(D3DSAMP_, ELEMENTINDEX), NAME(D3DSAMP_, DMAPOFFSET),
    };

    const Name c_transforms[] = {
        NAME(D3DTS_, VIEW), NAME(D3DTS_, PROJECTION), { (DWORD)D3DTS_WORLD, "WORLD" },
    };

#undef NAME

    // A plain number for a shader. The other settings choose how something is drawn, and make up a combination.
    bool IsConstant(DWORD state)
    {
        switch (state) {
        case D3DRS_ALPHAREF: case D3DRS_FOGCOLOR: case D3DRS_FOGSTART: case D3DRS_FOGEND: case D3DRS_FOGDENSITY: case D3DRS_STENCILREF:
        case D3DRS_TEXTUREFACTOR: case D3DRS_AMBIENT: case D3DRS_POINTSIZE: case D3DRS_POINTSIZE_MIN: case D3DRS_POINTSIZE_MAX:
        case D3DRS_POINTSCALE_A: case D3DRS_POINTSCALE_B: case D3DRS_POINTSCALE_C: case D3DRS_TWEENFACTOR: case D3DRS_BLENDFACTOR:
            return true;
        }
        return false;
    }

    bool IsConstantOfStage(DWORD type)
    {
        return type == D3DTSS_CONSTANT || (type >= D3DTSS_BUMPENVMAT00 && type <= D3DTSS_BUMPENVMAT11)
            || type == D3DTSS_BUMPENVLSCALE || type == D3DTSS_BUMPENVLOFFSET;
    }

    std::string ResultText(HRESULT hr)
    {
        const char* szName = FindName(c_results, (DWORD)hr);
        return szName ? szName : Text("0x%08x", hr);
    }

    std::string FormatText(D3DFORMAT format)            { return NameText(c_formats, (DWORD)format); }
    std::string PoolText(D3DPOOL pool)                  { return NameText(c_pools, (DWORD)pool); }
    std::string PrimitiveText(D3DPRIMITIVETYPE type)    { return NameText(c_primitives, (DWORD)type); }
    std::string HashText(uint64_t hash)                 { return Text("%016llx", hash); }
    const char* SetText(const void* p)                  { return p ? "given" : "none"; }

    std::string RectText(const RECT* prect)
    {
        return prect ? Text("(%d,%d,%d,%d)", prect->left, prect->top, prect->right, prect->bottom) : "all";
    }

    std::string ViewportText(const D3DVIEWPORT9* p)
    {
        return p ? Text("(%u,%u,%u,%u,%.9g,%.9g)", p->X, p->Y, p->Width, p->Height, p->MinZ, p->MaxZ) : "none";
    }

    std::string FloatsText(const float* pvalues, size_t c)
    {
        if (!pvalues)
            return "none";
        std::string str = "(";
        for (size_t i = 0; i < c; ++i)
            str += Text(i ? ",%.9g" : "%.9g", pvalues[i]);
        return str + ")";
    }

    std::string DataText(const void* pdata, size_t cb)
    {
        return pdata ? Text("%u bytes #", (unsigned int)cb) + HashText(HashBytes(pdata, cb)) : "none";
    }

    std::string ParametersText(const D3DPRESENT_PARAMETERS& params)
    {
        return Text("%ux%u ", params.BackBufferWidth, params.BackBufferHeight) + FormatText(params.BackBufferFormat)
            + Text(", back buffers=%u, smoothing=%d/%u, swap=%d, windowed=%d, depth=", params.BackBufferCount, params.MultiSampleType,
                params.MultiSampleQuality, params.SwapEffect, params.Windowed)
            + (params.EnableAutoDepthStencil ? FormatText(params.AutoDepthStencilFormat) : "none")
            + Text(", flags=0x%x, rate=%u, interval=0x%x", params.Flags, params.FullScreen_RefreshRateInHz, params.PresentationInterval);
    }

    // The corners of that many triangles, lines or points
    UINT CornerCount(D3DPRIMITIVETYPE type, UINT cPrimitives)
    {
        switch (type) {
        case D3DPT_POINTLIST:       return cPrimitives;
        case D3DPT_LINELIST:        return cPrimitives * 2;
        case D3DPT_LINESTRIP:       return cPrimitives + 1;
        case D3DPT_TRIANGLELIST:    return cPrimitives * 3;
        case D3DPT_TRIANGLESTRIP:
        case D3DPT_TRIANGLEFAN:     return cPrimitives + 2;
        }
        return 0;
    }

    const char* ShapeText(D3DPRIMITIVETYPE type)
    {
        return type == D3DPT_POINTLIST ? "point" : type == D3DPT_LINELIST || type == D3DPT_LINESTRIP ? "line" : "triangle";
    }

    // The bytes in one pixel, or in one block of 4x4 pixels. 0 if the format isn't known here.
    UINT PixelBytes(D3DFORMAT format, UINT& pixelsWide)
    {
        pixelsWide = 1;
        switch ((DWORD)format) {
        case D3DFMT_DXT1:
            pixelsWide = 4;
            return 8;
        case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5:
            pixelsWide = 4;
            return 16;
        case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A2B10G10R10: case D3DFMT_A8B8G8R8: case D3DFMT_X8B8G8R8:
        case D3DFMT_A2R10G10B10: case D3DFMT_D32: case D3DFMT_D24S8: case D3DFMT_D24X8: case D3DFMT_D24X4S4: case D3DFMT_G16R16:
            return 4;
        case D3DFMT_R8G8B8:
            return 3;
        case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4: case D3DFMT_A8L8:
        case D3DFMT_V8U8: case D3DFMT_D16: case D3DFMT_D16_LOCKABLE: case D3DFMT_D15S1: case D3DFMT_L16: case D3DFMT_A8P8:
        case D3DFMT_A8R3G3B2:
            return 2;
        case D3DFMT_A8: case D3DFMT_L8: case D3DFMT_P8: case D3DFMT_A4L4: case D3DFMT_R3G3B2:
            return 1;
        }
        return 0;
    }

    //////////////////////////////////////////////////////////////////////////
    //
    // What is known about pictures and buffers
    //
    //////////////////////////////////////////////////////////////////////////

    struct Level {
        UINT        width;
        UINT        height;
        uint64_t    contents;

        // while it is locked
        const BYTE* pbits;
        int         pitch;
        RECT        rect;
        bool        bWhole;
        DWORD       flags;
    };

    struct Image {
        std::string         strName;
        D3DFORMAT           format;
        D3DMULTISAMPLE_TYPE smoothing;
        bool                bWrapped;
        bool                bTexture;
        bool                bDrawnOn;       // the graphics card writes to it, so what it holds isn't known
        std::vector<Level>  levels;

        Image(const std::string& strNameArg, D3DFORMAT formatArg, UINT width, UINT height, UINT cLevels, D3DMULTISAMPLE_TYPE smoothingArg,
              bool bTextureArg, bool bDrawnOnArg) :
            strName(strNameArg), format(formatArg), smoothing(smoothingArg), bWrapped(true), bTexture(bTextureArg), bDrawnOn(bDrawnOnArg)
        {
            do {
                Level level = {};
                level.width = width;
                level.height = height;
                levels.push_back(level);
                if (width <= 1 && height <= 1)
                    break;
                width = std::max(width / 2, 1u);
                height = std::max(height / 2, 1u);
            } while (cLevels == 0 || levels.size() < cLevels);
        }

        std::string NameOf(UINT level) const
        {
            return bTexture ? strName + Text(".level%u", level) : strName;
        }

        std::string SurfaceText(UINT level) const
        {
            if (level >= levels.size())
                return NameOf(level);
            return NameOf(level) + "[" + FormatText(format) + Text(",%ux%u,smoothing%d]", levels[level].width, levels[level].height, smoothing);
        }

        std::string PictureText() const
        {
            if (!bWrapped)
                return strName + "[not-wrapped]";
            std::string str = strName + "[" + FormatText(format) + Text(",%ux%u,levels%u,", levels[0].width, levels[0].height, (UINT)levels.size());
            if (bDrawnOn)
                return str + "drawn]";
            uint64_t hash = c_hashStart;
            for (const Level& level : levels)
                hash = Mix(hash, level.contents);
            return str + "#" + HashText(hash) + "]";
        }

        void Locked(UINT iLevel, const D3DLOCKED_RECT* plocked, const RECT* prect, DWORD flags)
        {
            if (iLevel >= levels.size() || !plocked)
                return;
            Level& level = levels[iLevel];
            const RECT all = { 0, 0, (LONG)level.width, (LONG)level.height };
            level.pbits = (const BYTE*)plocked->pBits;
            level.pitch = plocked->Pitch;
            level.rect = prect ? *prect : all;
            level.bWhole = !prect;
            level.flags = flags;
        }

        // Before the unlock, while the pixels can be read. Returns what the log says was written.
        std::string Unlocking(UINT iLevel)
        {
            if (iLevel >= levels.size() || !levels[iLevel].pbits)
                return "not locked";
            Level& level = levels[iLevel];
            const BYTE* pbits = level.pbits;
            level.pbits = nullptr;
            if (level.flags & D3DLOCK_READONLY)
                return "only read";

            UINT pixelsWide;
            const UINT cbPixel = PixelBytes(format, pixelsWide);
            if (cbPixel == 0 || level.rect.right <= level.rect.left || level.rect.bottom <= level.rect.top)
                return "written, in a format or area the log can't read";
            const UINT cbRow = ((level.rect.right - level.rect.left + pixelsWide - 1) / pixelsWide) * cbPixel;
            const UINT cRows = (level.rect.bottom - level.rect.top + pixelsWide - 1) / pixelsWide;
            uint64_t hash = c_hashStart;
            for (UINT y = 0; y < cRows; ++y)
                hash = HashBytes(pbits + (int)y * level.pitch, cbRow, hash);
            level.contents = level.bWhole ? hash : Mix(HashBytes(&level.rect, sizeof(level.rect), level.contents), hash);
            return Text("%u bytes #", cbRow * cRows) + HashText(hash);
        }

        void Changed(UINT iLevel, uint64_t hash)
        {
            if (iLevel < levels.size())
                levels[iLevel].contents = Mix(levels[iLevel].contents, hash);
        }

        uint64_t Contents(UINT iLevel) const { return iLevel < levels.size() ? levels[iLevel].contents : 0; }
    };

    struct Buffer {
        struct Lock {
            UINT        offset;
            UINT        size;
            const BYTE* pdata;
            DWORD       flags;
        };

        std::string         strName;
        UINT                length;
        D3DFORMAT           format;     // of indices
        bool                bDynamic;
        bool                bCopied;    // false if there was no memory for a copy
        std::vector<BYTE>   copy;
        std::vector<Lock>   locks;

        Buffer(const std::string& strNameArg, UINT lengthArg, DWORD usage, D3DFORMAT formatArg) :
            strName(strNameArg), length(lengthArg), format(formatArg), bDynamic((usage & D3DUSAGE_DYNAMIC) != 0), bCopied(true)
        {
        }

        void Locked(UINT offset, UINT size, void* const* ppdata, DWORD flags)
        {
            if (!ppdata || !*ppdata || offset > length)
                return;
            const Lock lock = { offset, size == 0 ? length - offset : std::min(size, length - offset), (const BYTE*)*ppdata, flags };
            locks.push_back(lock);
        }

        std::string Unlocking()
        {
            if (locks.empty())
                return "not locked";
            const Lock lock = locks.back();
            locks.pop_back();
            if (lock.flags & D3DLOCK_READONLY)
                return "only read";
            try {
                if (copy.size() < length)
                    copy.resize(length);
                memcpy(copy.data() + lock.offset, lock.pdata, lock.size);
            } catch (const std::bad_alloc&) {
                bCopied = false;
                return "written, but there is no memory for a copy";
            }
            return DataText(copy.data() + lock.offset, lock.size);
        }

        std::string ContentsText(uint64_t offset, uint64_t size) const
        {
            if (!bCopied || size == 0 || offset + size > copy.size())
                return "#unknown";
            return "#" + HashText(HashBytes(copy.data() + (size_t)offset, (size_t)size));
        }
    };

    typedef std::shared_ptr<Image>  ImageRef;
    typedef std::shared_ptr<Buffer> BufferRef;

    // One surface: a level of a texture, or a picture of its own
    struct SurfaceRef {
        ImageRef    pimage;
        UINT        level;

        SurfaceRef() : level(0) {}
        SurfaceRef(const ImageRef& pimageArg, UINT levelArg) : pimage(pimageArg), level(levelArg) {}

        std::string GetText() const                 { return pimage ? pimage->SurfaceText(level) : "unknown"; }
        D3DFORMAT   GetFormat() const               { return pimage ? pimage->format : D3DFMT_UNKNOWN; }
    };

    // What all stand-ins have. Each lives as long as the game has a reference to it, which the real object counts as well.
    struct Object {
        std::shared_ptr<DeviceLog::Core>    plog;
        void*                               pstandIn;
        void*                               preal;
        ULONG                               cRefs;
        std::string                         strName;
        SurfaceRef                          surface;    // of a surface or texture
        BufferRef                           pbuffer;
    };

    //////////////////////////////////////////////////////////////////////////
    //
    // All settings of the device, as the calls that succeeded left them
    //
    //////////////////////////////////////////////////////////////////////////

    template<size_t c>
    struct Values {
        DWORD values[c];
        DWORD bSet[c];

        void Set(size_t i, DWORD value) { values[i] = value; bSet[i] = 1; }
    };

    const DWORD c_cStages = 8;
    const DWORD c_cSamplers = 21;   // 16, the displacement map's, and 4 for vertex shaders
    const DWORD c_cStreams = 16;
    const DWORD c_cTargets = 4;

    int GetSamplerIndex(DWORD sampler)
    {
        return sampler < 16 ? (int)sampler : sampler >= D3DDMAPSAMPLER && sampler <= D3DVERTEXTEXTURESAMPLER3 ? (int)(sampler - D3DDMAPSAMPLER) + 16 : -1;
    }

    struct Settings {
        struct Choices {
            Values<256>             render;
            Values<c_cStages * 33>  stages;
            DWORD                   fvf;
        };
        struct Stream {
            BufferRef   pbuffer;
            UINT        offset;
            UINT        stride;

            Stream() : offset(0), stride(0) {}
        };

        Choices                     choices;
        Choices                     constants;
        Values<c_cSamplers * 14>    samplers;
        bool                        bChanged;       // since the hashes were made
        uint64_t                    hashChoices;
        uint64_t                    hashConstants;
        uint64_t                    hashSamplers;

        SurfaceRef                  targets[c_cTargets];
        SurfaceRef                  depth;
        D3DVIEWPORT9                viewport;
        RECT                        scissor;
        ImageRef                    pictures[c_cSamplers];
        Stream                      streams[c_cStreams];
        BufferRef                   pindices;
        std::map<DWORD, uint64_t>   transforms;
        uint64_t                    material;
        std::map<DWORD, uint64_t>   lights;
        std::set<DWORD>             lightsOn;
        std::string                 strDeclaration;
        std::string                 strVertexShader;
        std::string                 strPixelShader;
        std::map<std::string, uint64_t> others;     // the game uses none of these

        Settings() :
            bChanged(true), hashChoices(0), hashConstants(0), hashSamplers(0), material(0)
        {
            ZeroMemory(&choices, sizeof(choices));
            ZeroMemory(&constants, sizeof(constants));
            ZeroMemory(&samplers, sizeof(samplers));
            ZeroMemory(&viewport, sizeof(viewport));
            ZeroMemory(&scissor, sizeof(scissor));
        }

        void UpdateHashes()
        {
            if (!bChanged)
                return;
            bChanged = false;
            hashChoices = HashBytes(&choices, sizeof(choices));
            hashConstants = HashBytes(&constants, sizeof(constants));
            hashSamplers = HashBytes(&samplers, sizeof(samplers));
        }

        // Direct3D does this when the first target changes
        void UseWholeTarget()
        {
            const SurfaceRef& target = targets[0];
            if (!target.pimage || target.level >= target.pimage->levels.size())
                return;
            const Level& level = target.pimage->levels[target.level];
            const D3DVIEWPORT9 all = { 0, 0, level.width, level.height, 0.0f, 1.0f };
            const RECT rect = { 0, 0, (LONG)level.width, (LONG)level.height };
            viewport = all;
            scissor = rect;
        }

        static std::string ChoicesText(const Choices& values)
        {
            std::string str;
            for (DWORD i = 0; i < 256; ++i) {
                if (values.render.bSet[i])
                    str += " " + NameText(c_renderStates, i) + Text("=0x%x", values.render.values[i]);
            }
            for (DWORD i = 0; i < c_cStages * 33; ++i) {
                if (values.stages.bSet[i])
                    str += Text(" stage%u.", i / 33) + NameText(c_stageStates, i % 33) + Text("=0x%x", values.stages.values[i]);
            }
            return str;
        }

        std::string SamplersText() const
        {
            std::string str;
            for (DWORD i = 0; i < c_cSamplers * 14; ++i) {
                if (samplers.bSet[i])
                    str += Text(" sampler%u.", i / 14) + NameText(c_samplerStates, i % 14) + Text("=0x%x", samplers.values[i]);
            }
            return str;
        }
    };
}

//////////////////////////////////////////////////////////////////////////////
//
// The log itself, which all stand-ins share
//
//////////////////////////////////////////////////////////////////////////////

class DeviceLog::Core : public std::enable_shared_from_this<DeviceLog::Core> {
private:
    std::shared_ptr<DeviceLogOutput>            m_poutput;
    const unsigned int                          m_every;
    unsigned int                                m_frame;
    bool                                        m_bEveryCall;       // of this frame
    bool                                        m_bFrameNamed;
    std::map<std::string, int>                  m_cNames;
    std::unordered_map<void*, Object*>          m_standIns;
    std::unordered_map<void*, Object*>          m_reals;
    std::unordered_map<void*, ImageRef>         m_notWrapped;
    std::set<std::pair<char, uint64_t>>         m_named;            // hashes whose values are in the log
    std::map<uint64_t, int>                     m_combinations;

public:
    Settings                                    m_settings;
    bool                                        m_bRecording;       // between BeginStateBlock and EndStateBlock, nothing is set

    Core(std::shared_ptr<DeviceLogOutput> poutput, unsigned int every) :
        m_poutput(poutput), m_every(every ? every : 1), m_frame(0), m_bEveryCall(true), m_bFrameNamed(false), m_bRecording(false)
    {
        m_poutput->Write(Text("# Direct3D 9 call log, format 1, every call of 1 frame in %u", m_every));
    }

    ~Core()
    {
        m_poutput->Write("# end");
        m_poutput->Flush();
    }

    //
    // Lines
    //

    bool LogsEveryCall() const { return m_bEveryCall; }

    void Line(const std::string& str)
    {
        if (!m_bFrameNamed) {
            m_bFrameNamed = true;
            m_poutput->Write(Text("frame %u, %s", m_frame, m_bEveryCall ? "every call" : "some calls"));
        }
        m_poutput->Write(str);
    }

    void Call(const std::string& strObject, const char* szMethod, const std::string& strArguments, const std::string& strResult)
    {
        Line(strObject + "." + szMethod + "(" + strArguments + ")" + (strResult.empty() ? "" : " -> " + strResult));
    }

    void EndFrame()
    {
        ++m_frame;
        m_bEveryCall = m_frame % m_every == 0;
        m_bFrameNamed = false;
        m_poutput->Flush();
    }

    void Flush() { m_poutput->Flush(); }

    //
    // Objects
    //

    std::string NewName(const char* szKind) { return szKind + Text("%d", ++m_cNames[szKind]); }

    void Add(Object* pobject)
    {
        m_standIns[pobject->pstandIn] = pobject;
        m_reals[pobject->preal] = pobject;
    }

    void Remove(Object* pobject)
    {
        m_standIns.erase(pobject->pstandIn);
        auto it = m_reals.find(pobject->preal);
        if (it != m_reals.end() && it->second == pobject)
            m_reals.erase(it);
    }

    Object* FindStandIn(void* p) const
    {
        auto it = m_standIns.find(p);
        return it == m_standIns.end() ? nullptr : it->second;
    }

    Object* FindReal(void* p) const
    {
        auto it = m_reals.find(p);
        return it == m_reals.end() ? nullptr : it->second;
    }

    // What the real device has to be given. Anything that isn't a stand-in is already real.
    template<class I>
    I* Real(I* p) const
    {
        Object* pobject = p ? FindStandIn(p) : nullptr;
        return pobject ? (I*)pobject->preal : p;
    }

    std::string NameOf(void* p) const
    {
        if (!p)
            return "none";
        if (Object* pobject = FindStandIn(p))
            return pobject->strName;
        auto it = m_notWrapped.find(p);
        return it == m_notWrapped.end() ? "unknown" : it->second->strName;
    }

    SurfaceRef SurfaceOf(IDirect3DSurface9* p) const
    {
        Object* pobject = p ? FindStandIn(p) : nullptr;
        return pobject ? pobject->surface : SurfaceRef();
    }

    std::string SurfaceTextOf(IDirect3DSurface9* p) const { return p ? SurfaceOf(p).GetText() : "none"; }

    ImageRef PictureOf(void* p) const
    {
        if (!p)
            return nullptr;
        if (Object* pobject = FindStandIn(p))
            return pobject->surface.pimage;
        auto it = m_notWrapped.find(p);
        return it == m_notWrapped.end() ? NotWrappedImage("unknown") : it->second;
    }

    static ImageRef NotWrappedImage(const std::string& strName)
    {
        ImageRef pimage = std::make_shared<Image>(strName, D3DFMT_UNKNOWN, 0, 0, 1, D3DMULTISAMPLE_NONE, true, true);
        pimage->bWrapped = false;
        return pimage;
    }

    void AddNotWrapped(void* preal, const std::string& strName) { m_notWrapped[preal] = NotWrappedImage(strName); }

    // Each gives the game a stand-in for a reference to a real object that Direct3D has just returned.
    IDirect3DDevice9*       GiveDevice(IDirect3DDevice9* preal, const std::string& strName);
    IDirect3DSurface9*      GiveSurface(IDirect3DSurface9* preal, const SurfaceRef& surface);
    IDirect3DTexture9*      GiveTexture(IDirect3DTexture9* preal, const ImageRef& pimage);
    IDirect3DVertexBuffer9* GiveVertices(IDirect3DVertexBuffer9* preal, const BufferRef& pbuffer);
    IDirect3DIndexBuffer9*  GiveIndices(IDirect3DIndexBuffer9* preal, const BufferRef& pbuffer);

    void* GiveExisting(void* preal)
    {
        Object* pobject = FindReal(preal);
        if (!pobject)
            return nullptr;
        ++pobject->cRefs;
        return pobject->pstandIn;
    }

    //
    // Settings
    //

    bool Follows(HRESULT hr) const { return SUCCEEDED(hr) && !m_bRecording; }

    void ResetSettings(const D3DPRESENT_PARAMETERS& params)
    {
        m_settings = Settings();
        const UINT width = params.BackBufferWidth, height = params.BackBufferHeight;
        m_settings.targets[0] = SurfaceRef(std::make_shared<Image>("backbuffer0", params.BackBufferFormat, width, height, 1,
            params.MultiSampleType, false, true), 0);
        if (params.EnableAutoDepthStencil) {
            m_settings.depth = SurfaceRef(std::make_shared<Image>("autodepth", params.AutoDepthStencilFormat, width, height, 1,
                params.MultiSampleType, false, true), 0);
        }
        m_settings.UseWholeTarget();
        m_backBuffer = m_settings.targets[0];
    }

    SurfaceRef m_backBuffer;

    void NameHash(char kind, const char* szKind, uint64_t hash, const std::string& strValues)
    {
        if (m_named.insert(std::make_pair(kind, hash)).second)
            Line(szKind + (" " + HashText(hash)) + " =" + strValues);
    }

    // The combination of settings, if this is the first draw with it
    void LogCombination(HRESULT hr, D3DPRIMITIVETYPE type, UINT stride)
    {
        if (FAILED(hr))
            return;
        Settings& s = m_settings;
        s.UpdateHashes();
        uint64_t key = Mix(Mix(s.hashChoices, s.hashSamplers), stride);
        key = HashBytes(ShapeText(type), strlen(ShapeText(type)), key);
        for (const SurfaceRef& target : s.targets)
            key = Mix(key, target.pimage ? target.GetFormat() + 1ull : 0);
        key = Mix(key, s.depth.pimage ? s.depth.GetFormat() + 1ull : 0);
        key = Mix(key, s.targets[0].pimage ? s.targets[0].pimage->smoothing : 0);
        for (DWORD i = 0; i < c_cSamplers; ++i)
            key = Mix(key, s.pictures[i] ? i + 1 : 0);
        key = Mix(key, s.lightsOn.size());
        const std::string strShaders = s.strDeclaration + "/" + s.strVertexShader + "/" + s.strPixelShader;
        key = HashBytes(strShaders.data(), strShaders.size(), key);
        const int number = (int)m_combinations.size() + 1;
        if (!m_combinations.insert(std::make_pair(key, number)).second)
            return;

        NameHash('s', "states", s.hashChoices, StatesText());
        NameHash('f', "samplers", s.hashSamplers, s.SamplersText());
        std::string strTargets, strPictures;
        for (const SurfaceRef& target : s.targets) {
            if (target.pimage)
                strTargets += (strTargets.empty() ? "" : "+") + FormatText(target.GetFormat());
        }
        for (DWORD i = 0; i < c_cSamplers; ++i) {
            if (s.pictures[i])
                strPictures += Text(strPictures.empty() ? "%u" : "+%u", i);
        }
        Line(Text("combination %d = shape=%s states=", number, ShapeText(type)) + HashText(s.hashChoices) + " samplers=" + HashText(s.hashSamplers)
            + Text(" stride=%u target=", stride) + (strTargets.empty() ? "none" : strTargets)
            + " depth=" + (s.depth.pimage ? FormatText(s.depth.GetFormat()) : "none")
            + Text(" smoothing=%d", s.targets[0].pimage ? s.targets[0].pimage->smoothing : 0)
            + " pictures=" + (strPictures.empty() ? "none" : strPictures) + Text(" lights=%u", (UINT)s.lightsOn.size())
            + (strShaders == "//" ? "" : " shaders=" + strShaders));
    }

    std::string StatesText() const
    {
        return Settings::ChoicesText(m_settings.choices) + Text(" vertices=0x%x", m_settings.choices.fvf);
    }

    std::string TargetsText() const
    {
        const Settings& s = m_settings;
        std::string str;
        for (DWORD i = 0; i < c_cTargets; ++i) {
            if (i == 0 || s.targets[i].pimage)
                str += Text(" target%u=", i) + (s.targets[i].pimage ? s.targets[i].GetText() : "none");
        }
        str += " depth=" + (s.depth.pimage ? s.depth.GetText() : "none") + " viewport=" + ViewportText(&s.viewport) + " scissor=";
        const bool bScissor = s.choices.render.bSet[D3DRS_SCISSORTESTENABLE] && s.choices.render.values[D3DRS_SCISSORTESTENABLE];
        return str + (bScissor ? "on" : "off") + RectText(&s.scissor);
    }

    std::string HashOf(DWORD transform) const
    {
        auto it = m_settings.transforms.find(transform);
        return it == m_settings.transforms.end() ? "unset" : HashText(it->second);
    }

    // Everything but the vertices
    std::string SettingsText()
    {
        Settings& s = m_settings;
        s.UpdateHashes();
        NameHash('s', "states", s.hashChoices, StatesText());
        NameHash('f', "samplers", s.hashSamplers, s.SamplersText());
        NameHash('c', "constants", s.hashConstants, Settings::ChoicesText(s.constants));

        std::string str = "  with states=" + HashText(s.hashChoices) + " samplers=" + HashText(s.hashSamplers) + " constants="
            + HashText(s.hashConstants) + TargetsText();
        for (DWORD i = 0; i < c_cSamplers; ++i) {
            if (s.pictures[i])
                str += Text(" stage%u=", i) + s.pictures[i]->PictureText();
        }
        str += " world=" + HashOf(D3DTS_WORLD) + " view=" + HashOf(D3DTS_VIEW) + " projection=" + HashOf(D3DTS_PROJECTION);
        for (const auto& transform : s.transforms) {
            if (transform.first != D3DTS_WORLD && transform.first != D3DTS_VIEW && transform.first != D3DTS_PROJECTION)
                str += Text(" transform%u=", transform.first) + HashText(transform.second);
        }
        str += " material=" + HashText(s.material);

        uint64_t lights = c_hashStart;
        for (DWORD index : s.lightsOn) {
            auto it = s.lights.find(index);
            lights = Mix(lights, it == s.lights.end() ? 0 : it->second);
        }
        str += s.lightsOn.empty() ? " lights=0" : Text(" lights=%u#", (UINT)s.lightsOn.size()) + HashText(lights);

        if (!s.strDeclaration.empty())
            str += " declaration=" + s.strDeclaration;
        if (!s.strVertexShader.empty())
            str += " vertexshader=" + s.strVertexShader;
        if (!s.strPixelShader.empty())
            str += " pixelshader=" + s.strPixelShader;
        if (!s.others.empty()) {
            uint64_t others = c_hashStart;
            for (const auto& other : s.others)
                others = Mix(HashBytes(other.first.data(), other.first.size(), others), other.second);
            str += " others=" + HashText(others);
        }
        return str;
    }

    // The vertices of a draw from buffers, and with bIndexed the indices
    std::string BuffersText(INT first, UINT cVertices, bool bIndexed, UINT startIndex, UINT cIndices)
    {
        const Settings& s = m_settings;
        std::string str, strFrom;
        for (DWORD i = 0; i < c_cStreams; ++i) {
            const Settings::Stream& stream = s.streams[i];
            if (!stream.pbuffer)
                continue;
            const int64_t offset = (int64_t)stream.offset + (int64_t)first * stream.stride;
            str += Text(" stream%u=stride%u", i, stream.stride)
                + (offset < 0 ? "#unknown" : stream.pbuffer->ContentsText((uint64_t)offset, (uint64_t)cVertices * stream.stride));
            strFrom += (strFrom.empty() ? " from=" : ",") + stream.pbuffer->strName + Text("+%lld", offset);
        }
        if (bIndexed) {
            const UINT cbIndex = s.pindices && s.pindices->format == D3DFMT_INDEX32 ? 4 : 2;
            str += " indices=" + (s.pindices ? s.pindices->ContentsText((uint64_t)startIndex * cbIndex, (uint64_t)cIndices * cbIndex) : "none");
            if (s.pindices)
                strFrom += (strFrom.empty() ? " from=" : ",") + s.pindices->strName + Text("+%u", startIndex * cbIndex);
        }
        return str + strFrom;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// The stand-ins
//
// Each calls the real object first, with the arguments as they came. Only then is the call logged and followed.
//
//////////////////////////////////////////////////////////////////////////////

// The arguments are only made into text if this frame is logged call by call.
#define LOG_CALL(method, arguments, result) \
    do { if (plog->LogsEveryCall()) plog->Call(strName, method, arguments, result); } while (false)

namespace {
    bool Implements(IDirect3DDevice9*, REFIID riid)
    {
        return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DDevice9);
    }
    bool Implements(IDirect3DSurface9*, REFIID riid)
    {
        return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(IDirect3DSurface9);
    }
    bool Implements(IDirect3DTexture9*, REFIID riid)
    {
        return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(IDirect3DBaseTexture9)
            || riid == __uuidof(IDirect3DTexture9);
    }
    bool Implements(IDirect3DVertexBuffer9*, REFIID riid)
    {
        return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(IDirect3DVertexBuffer9);
    }
    bool Implements(IDirect3DIndexBuffer9*, REFIID riid)
    {
        return riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(IDirect3DIndexBuffer9);
    }

    std::string CountText(ULONG c) { return Text("%u", c); }

    template<class I>
    class StandIn : public I, protected Object {
    protected:
        I* m_p;

        StandIn(DeviceLog::Core* pcore, I* p, const std::string& strNameArg) :
            m_p(p)
        {
            plog = pcore->shared_from_this();
            pstandIn = static_cast<I*>(this);
            preal = p;
            cRefs = 1;
            strName = strNameArg;
        }
        virtual ~StandIn() {}

        // Called for the last reference, before the stand-in goes
        virtual void Released() {}

    public:
        STDMETHOD(QueryInterface)(REFIID riid, void** ppv)
        {
            const HRESULT hr = m_p->QueryInterface(riid, ppv);
            const char* szGiven = "none";
            if (SUCCEEDED(hr) && ppv && *ppv) {
                if (Implements(m_p, riid)) {
                    *ppv = static_cast<I*>(this);
                    ++cRefs;
                    szGiven = "itself";
                }
                else if (void* pexisting = plog->GiveExisting(*ppv)) {
                    *ppv = pexisting;
                    szGiven = "another object";
                }
                else
                    szGiven = "an object that is not wrapped";
            }
            LOG_CALL("QueryInterface", szGiven, ResultText(hr));
            return hr;
        }

        STDMETHOD_(ULONG, AddRef)()
        {
            const ULONG c = m_p->AddRef();
            ++cRefs;
            LOG_CALL("AddRef", "", CountText(c));
            return c;
        }

        STDMETHOD_(ULONG, Release)()
        {
            const ULONG c = m_p->Release();
            if (--cRefs == 0) {
                // a resource that is gone is always logged, but not each short use of a surface
                if (c == 0 || plog->LogsEveryCall())
                    plog->Call(strName, "Release", "", CountText(c));
                Released();
                plog->Remove(this);
                delete this;
            }
            else
                LOG_CALL("Release", "", CountText(c));
            return c;
        }
    };

    template<class I>
    class ResourceStandIn : public StandIn<I> {
    protected:
        using StandIn<I>::m_p;
        using StandIn<I>::plog;
        using StandIn<I>::strName;

        ResourceStandIn(DeviceLog::Core* pcore, I* preal, const std::string& strNameArg) :
            StandIn<I>(pcore, preal, strNameArg)
        {
        }

    public:
        STDMETHOD(GetDevice)(IDirect3DDevice9** ppdevice)
        {
            const HRESULT hr = m_p->GetDevice(ppdevice);
            if (SUCCEEDED(hr) && ppdevice && *ppdevice)
                *ppdevice = plog->GiveDevice(*ppdevice, "device");
            LOG_CALL("GetDevice", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetPrivateData)(REFGUID guid, CONST void* pdata, DWORD cb, DWORD flags)
        {
            const HRESULT hr = m_p->SetPrivateData(guid, pdata, cb, flags);
            LOG_CALL("SetPrivateData", Text("%u bytes, flags=0x%x", cb, flags), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetPrivateData)(REFGUID guid, void* pdata, DWORD* pcb)
        {
            const HRESULT hr = m_p->GetPrivateData(guid, pdata, pcb);
            LOG_CALL("GetPrivateData", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(FreePrivateData)(REFGUID guid)
        {
            const HRESULT hr = m_p->FreePrivateData(guid);
            LOG_CALL("FreePrivateData", "", ResultText(hr));
            return hr;
        }
        STDMETHOD_(DWORD, SetPriority)(DWORD priority)
        {
            const DWORD result = m_p->SetPriority(priority);
            LOG_CALL("SetPriority", CountText(priority), CountText(result));
            return result;
        }
        STDMETHOD_(DWORD, GetPriority)()
        {
            const DWORD result = m_p->GetPriority();
            LOG_CALL("GetPriority", "", CountText(result));
            return result;
        }
        STDMETHOD_(void, PreLoad)()
        {
            m_p->PreLoad();
            LOG_CALL("PreLoad", "", "");
        }
        STDMETHOD_(D3DRESOURCETYPE, GetType)()
        {
            const D3DRESOURCETYPE result = m_p->GetType();
            LOG_CALL("GetType", "", CountText(result));
            return result;
        }
    };

    std::string DescText(const D3DSURFACE_DESC* p)
    {
        return FormatText(p->Format) + Text(", type=%d, usage=0x%x, pool=", p->Type, p->Usage) + PoolText(p->Pool)
            + Text(", smoothing=%d/%u, %ux%u", p->MultiSampleType, p->MultiSampleQuality, p->Width, p->Height);
    }

    class SurfaceStandIn : public ResourceStandIn<IDirect3DSurface9> {
    public:
        SurfaceStandIn(DeviceLog::Core* pcore, IDirect3DSurface9* preal, const SurfaceRef& surfaceArg) :
            ResourceStandIn<IDirect3DSurface9>(pcore, preal, surfaceArg.pimage ? surfaceArg.pimage->NameOf(surfaceArg.level) : "surface")
        {
            surface = surfaceArg;
            pcore->Add(this);
        }

        STDMETHOD(GetContainer)(REFIID riid, void** ppv)
        {
            const HRESULT hr = m_p->GetContainer(riid, ppv);
            const char* szGiven = "none";
            if (SUCCEEDED(hr) && ppv && *ppv) {
                szGiven = "wrapped";
                if (void* pexisting = plog->GiveExisting(*ppv))
                    *ppv = pexisting;
                else if (riid == __uuidof(IDirect3DDevice9))
                    *ppv = plog->GiveDevice((IDirect3DDevice9*)*ppv, "device");
                else if (surface.pimage && surface.pimage->bTexture && Implements((IDirect3DTexture9*)nullptr, riid))
                    *ppv = plog->GiveTexture((IDirect3DTexture9*)*ppv, surface.pimage);
                else
                    szGiven = "not wrapped";
            }
            LOG_CALL("GetContainer", szGiven, ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDesc)(D3DSURFACE_DESC* pdesc)
        {
            const HRESULT hr = m_p->GetDesc(pdesc);
            LOG_CALL("GetDesc", SUCCEEDED(hr) && pdesc ? DescText(pdesc) : "", ResultText(hr));
            return hr;
        }
        STDMETHOD(LockRect)(D3DLOCKED_RECT* plocked, CONST RECT* prect, DWORD flags)
        {
            const HRESULT hr = m_p->LockRect(plocked, prect, flags);
            if (SUCCEEDED(hr) && surface.pimage)
                surface.pimage->Locked(surface.level, plocked, prect, flags);
            plog->Call(strName, "LockRect", "rect=" + RectText(prect) + Text(", flags=0x%x", flags), ResultText(hr));
            return hr;
        }
        STDMETHOD(UnlockRect)()
        {
            const std::string strWritten = surface.pimage ? surface.pimage->Unlocking(surface.level) : "unknown";
            const HRESULT hr = m_p->UnlockRect();
            plog->Call(strName, "UnlockRect", strWritten, ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDC)(HDC* phdc)
        {
            const HRESULT hr = m_p->GetDC(phdc);
            plog->Call(strName, "GetDC", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(ReleaseDC)(HDC hdc)
        {
            const HRESULT hr = m_p->ReleaseDC(hdc);
            if (SUCCEEDED(hr) && surface.pimage)
                surface.pimage->Changed(surface.level, 1);      // by Windows, so not known
            plog->Call(strName, "ReleaseDC", "", ResultText(hr));
            return hr;
        }
    };

    class TextureStandIn : public ResourceStandIn<IDirect3DTexture9> {
    public:
        TextureStandIn(DeviceLog::Core* pcore, IDirect3DTexture9* preal, const ImageRef& pimage) :
            ResourceStandIn<IDirect3DTexture9>(pcore, preal, pimage->strName)
        {
            surface = SurfaceRef(pimage, 0);
            pcore->Add(this);
        }

        STDMETHOD_(DWORD, SetLOD)(DWORD lod)
        {
            const DWORD result = m_p->SetLOD(lod);
            LOG_CALL("SetLOD", CountText(lod), CountText(result));
            return result;
        }
        STDMETHOD_(DWORD, GetLOD)()
        {
            const DWORD result = m_p->GetLOD();
            LOG_CALL("GetLOD", "", CountText(result));
            return result;
        }
        STDMETHOD_(DWORD, GetLevelCount)()
        {
            const DWORD result = m_p->GetLevelCount();
            LOG_CALL("GetLevelCount", "", CountText(result));
            return result;
        }
        STDMETHOD(SetAutoGenFilterType)(D3DTEXTUREFILTERTYPE filter)
        {
            const HRESULT hr = m_p->SetAutoGenFilterType(filter);
            plog->Call(strName, "SetAutoGenFilterType", CountText(filter), ResultText(hr));
            return hr;
        }
        STDMETHOD_(D3DTEXTUREFILTERTYPE, GetAutoGenFilterType)()
        {
            const D3DTEXTUREFILTERTYPE result = m_p->GetAutoGenFilterType();
            LOG_CALL("GetAutoGenFilterType", "", CountText(result));
            return result;
        }
        STDMETHOD_(void, GenerateMipSubLevels)()
        {
            m_p->GenerateMipSubLevels();
            plog->Call(strName, "GenerateMipSubLevels", "", "");
        }
        STDMETHOD(GetLevelDesc)(UINT level, D3DSURFACE_DESC* pdesc)
        {
            const HRESULT hr = m_p->GetLevelDesc(level, pdesc);
            LOG_CALL("GetLevelDesc", Text("level=%u", level) + (SUCCEEDED(hr) && pdesc ? ", " + DescText(pdesc) : ""), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetSurfaceLevel)(UINT level, IDirect3DSurface9** ppsurface)
        {
            const HRESULT hr = m_p->GetSurfaceLevel(level, ppsurface);
            if (SUCCEEDED(hr) && ppsurface && *ppsurface)
                *ppsurface = plog->GiveSurface(*ppsurface, SurfaceRef(surface.pimage, level));
            LOG_CALL("GetSurfaceLevel", Text("level=%u", level), ResultText(hr));
            return hr;
        }
        STDMETHOD(LockRect)(UINT level, D3DLOCKED_RECT* plocked, CONST RECT* prect, DWORD flags)
        {
            const HRESULT hr = m_p->LockRect(level, plocked, prect, flags);
            if (SUCCEEDED(hr))
                surface.pimage->Locked(level, plocked, prect, flags);
            plog->Call(strName, "LockRect", Text("level=%u, rect=", level) + RectText(prect) + Text(", flags=0x%x", flags), ResultText(hr));
            return hr;
        }
        STDMETHOD(UnlockRect)(UINT level)
        {
            const std::string strWritten = surface.pimage->Unlocking(level);
            const HRESULT hr = m_p->UnlockRect(level);
            plog->Call(strName, "UnlockRect", Text("level=%u, ", level) + strWritten, ResultText(hr));
            return hr;
        }
        STDMETHOD(AddDirtyRect)(CONST RECT* prect)
        {
            const HRESULT hr = m_p->AddDirtyRect(prect);
            plog->Call(strName, "AddDirtyRect", RectText(prect), ResultText(hr));
            return hr;
        }
    };

    // Vertex and index buffers
    template<class I>
    class BufferStandIn : public ResourceStandIn<I> {
    protected:
        using StandIn<I>::m_p;
        using StandIn<I>::plog;
        using StandIn<I>::strName;
        using StandIn<I>::pbuffer;

        bool IsLogged() const { return !pbuffer->bDynamic || plog->LogsEveryCall(); }

    public:
        BufferStandIn(DeviceLog::Core* pcore, I* preal, const BufferRef& pbufferArg) :
            ResourceStandIn<I>(pcore, preal, pbufferArg->strName)
        {
            pbuffer = pbufferArg;
            pcore->Add(this);
        }

        STDMETHOD(Lock)(UINT offset, UINT size, void** ppdata, DWORD flags)
        {
            const HRESULT hr = m_p->Lock(offset, size, ppdata, flags);
            if (SUCCEEDED(hr))
                pbuffer->Locked(offset, size, ppdata, flags);
            if (IsLogged())
                plog->Call(strName, "Lock", Text("offset=%u, size=%u, flags=0x%x", offset, size, flags), ResultText(hr));
            return hr;
        }
        STDMETHOD(Unlock)()
        {
            const std::string strWritten = pbuffer->Unlocking();
            const HRESULT hr = m_p->Unlock();
            if (IsLogged())
                plog->Call(strName, "Unlock", strWritten, ResultText(hr));
            return hr;
        }
    };

    class VerticesStandIn : public BufferStandIn<IDirect3DVertexBuffer9> {
    public:
        VerticesStandIn(DeviceLog::Core* pcore, IDirect3DVertexBuffer9* preal, const BufferRef& pbufferArg) :
            BufferStandIn<IDirect3DVertexBuffer9>(pcore, preal, pbufferArg)
        {
        }
        STDMETHOD(GetDesc)(D3DVERTEXBUFFER_DESC* pdesc)
        {
            const HRESULT hr = m_p->GetDesc(pdesc);
            LOG_CALL("GetDesc", "", ResultText(hr));
            return hr;
        }
    };

    class IndicesStandIn : public BufferStandIn<IDirect3DIndexBuffer9> {
    public:
        IndicesStandIn(DeviceLog::Core* pcore, IDirect3DIndexBuffer9* preal, const BufferRef& pbufferArg) :
            BufferStandIn<IDirect3DIndexBuffer9>(pcore, preal, pbufferArg)
        {
        }
        STDMETHOD(GetDesc)(D3DINDEXBUFFER_DESC* pdesc)
        {
            const HRESULT hr = m_p->GetDesc(pdesc);
            LOG_CALL("GetDesc", "", ResultText(hr));
            return hr;
        }
    };

    //////////////////////////////////////////////////////////////////////////
    //
    // The device
    //
    //////////////////////////////////////////////////////////////////////////

    class DeviceStandIn : public StandIn<IDirect3DDevice9> {
    private:
        Settings& GetSettings() { return plog->m_settings; }

        virtual void Released() { plog->Flush(); }

        // For what the game never uses: names the object and says that it isn't wrapped.
        template<class I>
        void LogNotWrapped(const char* szMethod, const char* szKind, HRESULT hr, I** pp)
        {
            std::string strMade;
            if (SUCCEEDED(hr) && pp && *pp) {
                strMade = plog->NewName(szKind);
                plog->AddNotWrapped(*pp, strMade);
                strMade += ", not wrapped";
            }
            plog->Call(strName, szMethod, strMade, ResultText(hr));
        }

        void SetOther(HRESULT hr, const std::string& strWhat, const void* pdata, size_t cb)
        {
            if (plog->Follows(hr) && pdata)
                GetSettings().others[strWhat] = HashBytes(pdata, cb);
        }

        // For the calls that make a surface of its own
        void GiveNewSurface(const char* szMethod, const char* szKind, HRESULT hr, IDirect3DSurface9** ppsurface, UINT width, UINT height,
                            D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, bool bDrawnOn, const std::string& strMore)
        {
            std::string strMade;
            if (SUCCEEDED(hr) && ppsurface && *ppsurface) {
                strMade = plog->NewName(szKind);
                *ppsurface = plog->GiveSurface(*ppsurface,
                    SurfaceRef(std::make_shared<Image>(strMade, format, width, height, 1, smoothing, false, bDrawnOn), 0));
                strMade = ", made " + strMade;
            }
            plog->Call(strName, szMethod, Text("%ux%u, ", width, height) + FormatText(format) + strMore + strMade, ResultText(hr));
        }

        void LogDraw(const char* szMethod, D3DPRIMITIVETYPE type, HRESULT hr, const std::string& strArguments, const std::string& strVertices)
        {
            plog->Call(strName, szMethod, PrimitiveText(type) + strArguments, ResultText(hr));
            plog->Line(plog->SettingsText() + strVertices);
        }

        // A draw from memory leaves the first stream, and the indices, without a buffer.
        void ForgetBuffers(HRESULT hr, bool bIndices)
        {
            if (!plog->Follows(hr))
                return;
            GetSettings().streams[0] = Settings::Stream();
            if (bIndices)
                GetSettings().pindices = nullptr;
        }

    public:
        DeviceStandIn(DeviceLog::Core* pcore, IDirect3DDevice9* preal, const std::string& strNameArg) :
            StandIn<IDirect3DDevice9>(pcore, preal, strNameArg)
        {
            pcore->Add(this);
        }

        STDMETHOD(TestCooperativeLevel)()
        {
            const HRESULT hr = m_p->TestCooperativeLevel();
            LOG_CALL("TestCooperativeLevel", "", ResultText(hr));
            return hr;
        }
        STDMETHOD_(UINT, GetAvailableTextureMem)()
        {
            const UINT result = m_p->GetAvailableTextureMem();
            LOG_CALL("GetAvailableTextureMem", "", "");
            return result;
        }
        STDMETHOD(EvictManagedResources)()
        {
            const HRESULT hr = m_p->EvictManagedResources();
            plog->Call(strName, "EvictManagedResources", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDirect3D)(IDirect3D9** ppd3d)
        {
            const HRESULT hr = m_p->GetDirect3D(ppd3d);
            LOG_CALL("GetDirect3D", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDeviceCaps)(D3DCAPS9* pcaps)
        {
            const HRESULT hr = m_p->GetDeviceCaps(pcaps);
            LOG_CALL("GetDeviceCaps", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDisplayMode)(UINT chain, D3DDISPLAYMODE* pmode)
        {
            const HRESULT hr = m_p->GetDisplayMode(chain, pmode);
            LOG_CALL("GetDisplayMode", Text("chain=%u", chain), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS* pparams)
        {
            const HRESULT hr = m_p->GetCreationParameters(pparams);
            LOG_CALL("GetCreationParameters", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetCursorProperties)(UINT x, UINT y, IDirect3DSurface9* psurface)
        {
            const HRESULT hr = m_p->SetCursorProperties(x, y, plog->Real(psurface));
            LOG_CALL("SetCursorProperties", Text("%u, %u, ", x, y) + plog->SurfaceTextOf(psurface), ResultText(hr));
            return hr;
        }
        STDMETHOD_(void, SetCursorPosition)(int x, int y, DWORD flags)
        {
            m_p->SetCursorPosition(x, y, flags);
            LOG_CALL("SetCursorPosition", Text("%d, %d, flags=0x%x", x, y, flags), "");
        }
        STDMETHOD_(BOOL, ShowCursor)(BOOL bShow)
        {
            const BOOL result = m_p->ShowCursor(bShow);
            LOG_CALL("ShowCursor", Text("%d", bShow), Text("%d", result));
            return result;
        }
        STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS* pparams, IDirect3DSwapChain9** ppchain)
        {
            const HRESULT hr = m_p->CreateAdditionalSwapChain(pparams, ppchain);
            LogNotWrapped("CreateAdditionalSwapChain", "chain", hr, ppchain);
            return hr;
        }
        STDMETHOD(GetSwapChain)(UINT chain, IDirect3DSwapChain9** ppchain)
        {
            const HRESULT hr = m_p->GetSwapChain(chain, ppchain);
            LogNotWrapped("GetSwapChain", "chain", hr, ppchain);
            return hr;
        }
        STDMETHOD_(UINT, GetNumberOfSwapChains)()
        {
            const UINT result = m_p->GetNumberOfSwapChains();
            LOG_CALL("GetNumberOfSwapChains", "", CountText(result));
            return result;
        }
        STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* pparams)
        {
            const std::string strAsked = pparams ? ParametersText(*pparams) : "none";
            const HRESULT hr = m_p->Reset(pparams);
            if (SUCCEEDED(hr) && pparams) {
                plog->m_bRecording = false;
                plog->ResetSettings(*pparams);
            }
            plog->Call(strName, "Reset", strAsked, ResultText(hr));
            return hr;
        }
        STDMETHOD(Present)(CONST RECT* prectSource, CONST RECT* prectDest, HWND hwnd, CONST RGNDATA* pregion)
        {
            const HRESULT hr = m_p->Present(prectSource, prectDest, hwnd, pregion);
            LOG_CALL("Present", RectText(prectSource) + ", " + RectText(prectDest) + ", window=" + SetText(hwnd) + ", region=" + SetText(pregion), ResultText(hr));
            plog->EndFrame();
            return hr;
        }
        STDMETHOD(GetBackBuffer)(UINT chain, UINT buffer, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** ppsurface)
        {
            const HRESULT hr = m_p->GetBackBuffer(chain, buffer, type, ppsurface);
            if (SUCCEEDED(hr) && ppsurface && *ppsurface) {
                SurfaceRef surface = plog->m_backBuffer;
                if (chain != 0 || buffer != 0) {
                    surface.pimage = std::make_shared<Image>(*surface.pimage);
                    surface.pimage->strName = chain == 0 ? Text("backbuffer%u", buffer) : Text("chain%u.backbuffer%u", chain, buffer);
                }
                *ppsurface = plog->GiveSurface(*ppsurface, surface);
            }
            LOG_CALL("GetBackBuffer", Text("chain=%u, buffer=%u, type=%d", chain, buffer, type), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetRasterStatus)(UINT chain, D3DRASTER_STATUS* pstatus)
        {
            const HRESULT hr = m_p->GetRasterStatus(chain, pstatus);
            LOG_CALL("GetRasterStatus", Text("chain=%u", chain), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetDialogBoxMode)(BOOL bEnable)
        {
            const HRESULT hr = m_p->SetDialogBoxMode(bEnable);
            plog->Call(strName, "SetDialogBoxMode", Text("%d", bEnable), ResultText(hr));
            return hr;
        }
        STDMETHOD_(void, SetGammaRamp)(UINT chain, DWORD flags, CONST D3DGAMMARAMP* pramp)
        {
            m_p->SetGammaRamp(chain, flags, pramp);
            plog->Call(strName, "SetGammaRamp", Text("chain=%u, flags=0x%x, ", chain, flags) + DataText(pramp, sizeof(*pramp)), "");
        }
        STDMETHOD_(void, GetGammaRamp)(UINT chain, D3DGAMMARAMP* pramp)
        {
            m_p->GetGammaRamp(chain, pramp);
            LOG_CALL("GetGammaRamp", Text("chain=%u", chain), "");
        }

        //
        // Making things
        //

        STDMETHOD(CreateTexture)(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** pptexture, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateTexture(width, height, levels, usage, format, pool, pptexture, pshared);
            std::string strMade;
            if (SUCCEEDED(hr) && pptexture && *pptexture) {
                strMade = plog->NewName("texture");
                const bool bDrawnOn = (usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) != 0;
                *pptexture = plog->GiveTexture(*pptexture,
                    std::make_shared<Image>(strMade, format, width, height, levels, D3DMULTISAMPLE_NONE, true, bDrawnOn));
                strMade = ", made " + strMade;
            }
            plog->Call(strName, "CreateTexture", Text("%ux%u, levels=%u, usage=0x%x, ", width, height, levels, usage) + FormatText(format) + ", "
                + PoolText(pool) + (pshared ? ", shared" : "") + strMade, ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateVolumeTexture)(UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9** pptexture, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateVolumeTexture(width, height, depth, levels, usage, format, pool, pptexture, pshared);
            LogNotWrapped("CreateVolumeTexture", "volume", hr, pptexture);
            return hr;
        }
        STDMETHOD(CreateCubeTexture)(UINT edge, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** pptexture, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateCubeTexture(edge, levels, usage, format, pool, pptexture, pshared);
            LogNotWrapped("CreateCubeTexture", "cube", hr, pptexture);
            return hr;
        }
        STDMETHOD(CreateVertexBuffer)(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** ppvb, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateVertexBuffer(length, usage, fvf, pool, ppvb, pshared);
            std::string strMade;
            if (SUCCEEDED(hr) && ppvb && *ppvb) {
                strMade = plog->NewName("vertices");
                *ppvb = plog->GiveVertices(*ppvb, std::make_shared<Buffer>(strMade, length, usage, D3DFMT_UNKNOWN));
                strMade = ", made " + strMade;
            }
            plog->Call(strName, "CreateVertexBuffer", Text("%u bytes, usage=0x%x, vertices=0x%x, ", length, usage, fvf) + PoolText(pool)
                + (pshared ? ", shared" : "") + strMade, ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateIndexBuffer)(UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** ppib, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateIndexBuffer(length, usage, format, pool, ppib, pshared);
            std::string strMade;
            if (SUCCEEDED(hr) && ppib && *ppib) {
                strMade = plog->NewName("indices");
                *ppib = plog->GiveIndices(*ppib, std::make_shared<Buffer>(strMade, length, usage, format));
                strMade = ", made " + strMade;
            }
            plog->Call(strName, "CreateIndexBuffer", Text("%u bytes, usage=0x%x, ", length, usage) + FormatText(format) + ", " + PoolText(pool)
                + (pshared ? ", shared" : "") + strMade, ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateRenderTarget)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, DWORD quality, BOOL bLockable, IDirect3DSurface9** ppsurface, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateRenderTarget(width, height, format, smoothing, quality, bLockable, ppsurface, pshared);
            GiveNewSurface("CreateRenderTarget", "target", hr, ppsurface, width, height, format, smoothing, true,
                Text(", smoothing=%d/%u, lockable=%d", smoothing, quality, bLockable) + (pshared ? ", shared" : ""));
            return hr;
        }
        STDMETHOD(CreateDepthStencilSurface)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE smoothing, DWORD quality, BOOL bDiscard, IDirect3DSurface9** ppsurface, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateDepthStencilSurface(width, height, format, smoothing, quality, bDiscard, ppsurface, pshared);
            GiveNewSurface("CreateDepthStencilSurface", "depth", hr, ppsurface, width, height, format, smoothing, true,
                Text(", smoothing=%d/%u, discard=%d", smoothing, quality, bDiscard) + (pshared ? ", shared" : ""));
            return hr;
        }
        STDMETHOD(CreateOffscreenPlainSurface)(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** ppsurface, HANDLE* pshared)
        {
            const HRESULT hr = m_p->CreateOffscreenPlainSurface(width, height, format, pool, ppsurface, pshared);
            GiveNewSurface("CreateOffscreenPlainSurface", "plain", hr, ppsurface, width, height, format, D3DMULTISAMPLE_NONE, false,
                ", " + PoolText(pool) + (pshared ? ", shared" : ""));
            return hr;
        }

        //
        // Copying
        //

        STDMETHOD(UpdateSurface)(IDirect3DSurface9* psource, CONST RECT* prect, IDirect3DSurface9* pdest, CONST POINT* ppoint)
        {
            const HRESULT hr = m_p->UpdateSurface(plog->Real(psource), prect, plog->Real(pdest), ppoint);
            const SurfaceRef source = plog->SurfaceOf(psource), dest = plog->SurfaceOf(pdest);
            if (SUCCEEDED(hr) && source.pimage && dest.pimage) {
                uint64_t hash = source.pimage->Contents(source.level);
                hash = prect ? HashBytes(prect, sizeof(*prect), hash) : hash;
                dest.pimage->Changed(dest.level, ppoint ? HashBytes(ppoint, sizeof(*ppoint), hash) : hash);
            }
            plog->Call(strName, "UpdateSurface", plog->SurfaceTextOf(psource) + ", " + RectText(prect) + ", " + plog->SurfaceTextOf(pdest) + ", "
                + (ppoint ? Text("(%d,%d)", ppoint->x, ppoint->y) : "none"), ResultText(hr));
            return hr;
        }
        STDMETHOD(UpdateTexture)(IDirect3DBaseTexture9* psource, IDirect3DBaseTexture9* pdest)
        {
            const HRESULT hr = m_p->UpdateTexture(plog->Real(psource), plog->Real(pdest));
            const ImageRef pimageSource = plog->PictureOf(psource), pimageDest = plog->PictureOf(pdest);
            if (SUCCEEDED(hr) && pimageSource && pimageDest) {
                for (UINT i = 0; i < pimageDest->levels.size(); ++i)
                    pimageDest->Changed(i, pimageSource->Contents(i));
            }
            plog->Call(strName, "UpdateTexture", plog->NameOf(psource) + ", " + plog->NameOf(pdest), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetRenderTargetData)(IDirect3DSurface9* ptarget, IDirect3DSurface9* pdest)
        {
            const HRESULT hr = m_p->GetRenderTargetData(plog->Real(ptarget), plog->Real(pdest));
            LOG_CALL("GetRenderTargetData", plog->SurfaceTextOf(ptarget) + ", " + plog->SurfaceTextOf(pdest), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetFrontBufferData)(UINT chain, IDirect3DSurface9* pdest)
        {
            const HRESULT hr = m_p->GetFrontBufferData(chain, plog->Real(pdest));
            LOG_CALL("GetFrontBufferData", Text("chain=%u, ", chain) + plog->SurfaceTextOf(pdest), ResultText(hr));
            return hr;
        }
        STDMETHOD(StretchRect)(IDirect3DSurface9* psource, CONST RECT* prectSource, IDirect3DSurface9* pdest, CONST RECT* prectDest, D3DTEXTUREFILTERTYPE filter)
        {
            const HRESULT hr = m_p->StretchRect(plog->Real(psource), prectSource, plog->Real(pdest), prectDest, filter);
            LOG_CALL("StretchRect", plog->SurfaceTextOf(psource) + ", " + RectText(prectSource) + ", " + plog->SurfaceTextOf(pdest) + ", " + RectText(prectDest)
                + Text(", filter=%d", filter), ResultText(hr));
            return hr;
        }
        STDMETHOD(ColorFill)(IDirect3DSurface9* psurface, CONST RECT* prect, D3DCOLOR color)
        {
            const HRESULT hr = m_p->ColorFill(plog->Real(psurface), prect, color);
            LOG_CALL("ColorFill", plog->SurfaceTextOf(psurface) + ", " + RectText(prect) + Text(", 0x%08x", color), ResultText(hr));
            return hr;
        }

        //
        // Targets
        //

        STDMETHOD(SetRenderTarget)(DWORD index, IDirect3DSurface9* ptarget)
        {
            const HRESULT hr = m_p->SetRenderTarget(index, plog->Real(ptarget));
            if (SUCCEEDED(hr) && index < c_cTargets) {
                SurfaceRef target = plog->SurfaceOf(ptarget);
                if (ptarget && !target.pimage)
                    target.pimage = plog->PictureOf(ptarget);   // not wrapped
                GetSettings().targets[index] = target;
                if (index == 0)
                    GetSettings().UseWholeTarget();
            }
            LOG_CALL("SetRenderTarget", Text("%u, ", index) + plog->SurfaceTextOf(ptarget), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetRenderTarget)(DWORD index, IDirect3DSurface9** pptarget)
        {
            const HRESULT hr = m_p->GetRenderTarget(index, pptarget);
            if (SUCCEEDED(hr) && pptarget && *pptarget)
                *pptarget = plog->GiveSurface(*pptarget, index < c_cTargets ? GetSettings().targets[index] : SurfaceRef());
            LOG_CALL("GetRenderTarget", Text("%u", index), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9* pdepth)
        {
            const HRESULT hr = m_p->SetDepthStencilSurface(plog->Real(pdepth));
            if (SUCCEEDED(hr)) {
                GetSettings().depth = plog->SurfaceOf(pdepth);
                if (pdepth && !GetSettings().depth.pimage)
                    GetSettings().depth.pimage = plog->PictureOf(pdepth);
            }
            LOG_CALL("SetDepthStencilSurface", plog->SurfaceTextOf(pdepth), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface9** ppdepth)
        {
            const HRESULT hr = m_p->GetDepthStencilSurface(ppdepth);
            if (SUCCEEDED(hr) && ppdepth && *ppdepth)
                *ppdepth = plog->GiveSurface(*ppdepth, GetSettings().depth);
            LOG_CALL("GetDepthStencilSurface", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(BeginScene)()
        {
            const HRESULT hr = m_p->BeginScene();
            LOG_CALL("BeginScene", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(EndScene)()
        {
            const HRESULT hr = m_p->EndScene();
            LOG_CALL("EndScene", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(Clear)(DWORD cRects, CONST D3DRECT* prects, DWORD flags, D3DCOLOR color, float z, DWORD stencil)
        {
            const HRESULT hr = m_p->Clear(cRects, prects, flags, color, z, stencil);
            if (plog->LogsEveryCall()) {
                std::string strRects = prects ? "" : "all";
                for (DWORD i = 0; prects && i < cRects; ++i)
                    strRects += Text("(%d,%d,%d,%d)", prects[i].x1, prects[i].y1, prects[i].x2, prects[i].y2);
                plog->Call(strName, "Clear", strRects + Text(", flags=0x%x, 0x%08x, z=%.9g, stencil=%u", flags, color, z, stencil), ResultText(hr));
                plog->Line("  with" + plog->TargetsText());
            }
            return hr;
        }

        //
        // Settings
        //

        STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE state, CONST D3DMATRIX* pmatrix)
        {
            const HRESULT hr = m_p->SetTransform(state, pmatrix);
            if (plog->Follows(hr) && pmatrix)
                GetSettings().transforms[state] = HashBytes(pmatrix, sizeof(*pmatrix));
            LOG_CALL("SetTransform", NameText(c_transforms, state) + ", " + FloatsText(pmatrix ? &pmatrix->m[0][0] : nullptr, 16), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE state, D3DMATRIX* pmatrix)
        {
            const HRESULT hr = m_p->GetTransform(state, pmatrix);
            LOG_CALL("GetTransform", NameText(c_transforms, state), ResultText(hr));
            return hr;
        }
        STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE state, CONST D3DMATRIX* pmatrix)
        {
            const HRESULT hr = m_p->MultiplyTransform(state, pmatrix);
            if (plog->Follows(hr) && pmatrix)
                GetSettings().transforms[state] = HashBytes(pmatrix, sizeof(*pmatrix), GetSettings().transforms[state]);
            LOG_CALL("MultiplyTransform", NameText(c_transforms, state) + ", " + FloatsText(pmatrix ? &pmatrix->m[0][0] : nullptr, 16), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* pviewport)
        {
            const HRESULT hr = m_p->SetViewport(pviewport);
            if (plog->Follows(hr) && pviewport)
                GetSettings().viewport = *pviewport;
            LOG_CALL("SetViewport", ViewportText(pviewport), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetViewport)(D3DVIEWPORT9* pviewport)
        {
            const HRESULT hr = m_p->GetViewport(pviewport);
            LOG_CALL("GetViewport", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetMaterial)(CONST D3DMATERIAL9* pmaterial)
        {
            const HRESULT hr = m_p->SetMaterial(pmaterial);
            if (plog->Follows(hr) && pmaterial)
                GetSettings().material = HashBytes(pmaterial, sizeof(*pmaterial));
            LOG_CALL("SetMaterial", FloatsText((const float*)pmaterial, sizeof(*pmaterial) / sizeof(float)), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetMaterial)(D3DMATERIAL9* pmaterial)
        {
            const HRESULT hr = m_p->GetMaterial(pmaterial);
            LOG_CALL("GetMaterial", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetLight)(DWORD index, CONST D3DLIGHT9* plight)
        {
            const HRESULT hr = m_p->SetLight(index, plight);
            if (plog->Follows(hr) && plight)
                GetSettings().lights[index] = HashBytes(plight, sizeof(*plight));
            LOG_CALL("SetLight", Text("%u, type=%d, ", index, plight ? plight->Type : 0)
                + FloatsText(plight ? &plight->Diffuse.r : nullptr, (sizeof(*plight) - sizeof(plight->Type)) / sizeof(float)), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetLight)(DWORD index, D3DLIGHT9* plight)
        {
            const HRESULT hr = m_p->GetLight(index, plight);
            LOG_CALL("GetLight", CountText(index), ResultText(hr));
            return hr;
        }
        STDMETHOD(LightEnable)(DWORD index, BOOL bEnable)
        {
            const HRESULT hr = m_p->LightEnable(index, bEnable);
            if (plog->Follows(hr)) {
                if (bEnable)
                    GetSettings().lightsOn.insert(index);
                else
                    GetSettings().lightsOn.erase(index);
            }
            LOG_CALL("LightEnable", Text("%u, %d", index, bEnable), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetLightEnable)(DWORD index, BOOL* pbEnable)
        {
            const HRESULT hr = m_p->GetLightEnable(index, pbEnable);
            LOG_CALL("GetLightEnable", CountText(index), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetClipPlane)(DWORD index, CONST float* pplane)
        {
            const HRESULT hr = m_p->SetClipPlane(index, pplane);
            SetOther(hr, Text("plane%u", index), pplane, 4 * sizeof(float));
            LOG_CALL("SetClipPlane", Text("%u, ", index) + FloatsText(pplane, 4), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetClipPlane)(DWORD index, float* pplane)
        {
            const HRESULT hr = m_p->GetClipPlane(index, pplane);
            LOG_CALL("GetClipPlane", CountText(index), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE state, DWORD value)
        {
            const HRESULT hr = m_p->SetRenderState(state, value);
            if (plog->Follows(hr) && (DWORD)state < 256) {
                (IsConstant(state) ? GetSettings().constants : GetSettings().choices).render.Set(state, value);
                GetSettings().bChanged = true;
            }
            LOG_CALL("SetRenderState", NameText(c_renderStates, state) + Text(", 0x%x", value), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE state, DWORD* pvalue)
        {
            const HRESULT hr = m_p->GetRenderState(state, pvalue);
            LOG_CALL("GetRenderState", NameText(c_renderStates, state), ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** ppblock)
        {
            const HRESULT hr = m_p->CreateStateBlock(type, ppblock);
            LogNotWrapped("CreateStateBlock", "stateblock", hr, ppblock);
            return hr;
        }
        STDMETHOD(BeginStateBlock)()
        {
            const HRESULT hr = m_p->BeginStateBlock();
            if (SUCCEEDED(hr))
                plog->m_bRecording = true;
            plog->Call(strName, "BeginStateBlock", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(EndStateBlock)(IDirect3DStateBlock9** ppblock)
        {
            const HRESULT hr = m_p->EndStateBlock(ppblock);
            if (SUCCEEDED(hr))
                plog->m_bRecording = false;
            LogNotWrapped("EndStateBlock", "stateblock", hr, ppblock);
            return hr;
        }
        STDMETHOD(SetClipStatus)(CONST D3DCLIPSTATUS9* pstatus)
        {
            const HRESULT hr = m_p->SetClipStatus(pstatus);
            LOG_CALL("SetClipStatus", DataText(pstatus, sizeof(*pstatus)), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetClipStatus)(D3DCLIPSTATUS9* pstatus)
        {
            const HRESULT hr = m_p->GetClipStatus(pstatus);
            LOG_CALL("GetClipStatus", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(GetTexture)(DWORD stage, IDirect3DBaseTexture9** pptexture)
        {
            const HRESULT hr = m_p->GetTexture(stage, pptexture);
            std::string strGiven = "none";
            if (SUCCEEDED(hr) && pptexture && *pptexture) {
                const int i = GetSamplerIndex(stage);
                const ImageRef pimage = i >= 0 ? GetSettings().pictures[i] : nullptr;
                if (void* pexisting = plog->GiveExisting(*pptexture))
                    *pptexture = (IDirect3DBaseTexture9*)pexisting;
                else if (pimage && pimage->bWrapped)
                    *pptexture = plog->GiveTexture((IDirect3DTexture9*)*pptexture, pimage);
                strGiven = plog->NameOf(*pptexture);
            }
            LOG_CALL("GetTexture", Text("%u, ", stage) + strGiven, ResultText(hr));
            return hr;
        }
        STDMETHOD(SetTexture)(DWORD stage, IDirect3DBaseTexture9* ptexture)
        {
            const HRESULT hr = m_p->SetTexture(stage, plog->Real(ptexture));
            const int i = GetSamplerIndex(stage);
            if (plog->Follows(hr) && i >= 0)
                GetSettings().pictures[i] = plog->PictureOf(ptexture);
            LOG_CALL("SetTexture", Text("%u, ", stage) + plog->NameOf(ptexture), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* pvalue)
        {
            const HRESULT hr = m_p->GetTextureStageState(stage, type, pvalue);
            LOG_CALL("GetTextureStageState", Text("%u, ", stage) + NameText(c_stageStates, type), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
        {
            const HRESULT hr = m_p->SetTextureStageState(stage, type, value);
            if (plog->Follows(hr) && stage < c_cStages && (DWORD)type < 33) {
                (IsConstantOfStage(type) ? GetSettings().constants : GetSettings().choices).stages.Set(stage * 33 + type, value);
                GetSettings().bChanged = true;
            }
            LOG_CALL("SetTextureStageState", Text("%u, ", stage) + NameText(c_stageStates, type) + Text(", 0x%x", value), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetSamplerState)(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* pvalue)
        {
            const HRESULT hr = m_p->GetSamplerState(sampler, type, pvalue);
            LOG_CALL("GetSamplerState", Text("%u, ", sampler) + NameText(c_samplerStates, type), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetSamplerState)(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value)
        {
            const HRESULT hr = m_p->SetSamplerState(sampler, type, value);
            const int i = GetSamplerIndex(sampler);
            if (plog->Follows(hr) && i >= 0 && (DWORD)type < 14) {
                GetSettings().samplers.Set(i * 14 + type, value);
                GetSettings().bChanged = true;
            }
            LOG_CALL("SetSamplerState", Text("%u, ", sampler) + NameText(c_samplerStates, type) + Text(", 0x%x", value), ResultText(hr));
            return hr;
        }
        STDMETHOD(ValidateDevice)(DWORD* pcPasses)
        {
            const HRESULT hr = m_p->ValidateDevice(pcPasses);
            LOG_CALL("ValidateDevice", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetPaletteEntries)(UINT palette, CONST PALETTEENTRY* pentries)
        {
            const HRESULT hr = m_p->SetPaletteEntries(palette, pentries);
            SetOther(hr, Text("palette%u", palette), pentries, 256 * sizeof(*pentries));
            LOG_CALL("SetPaletteEntries", Text("%u, ", palette) + DataText(pentries, 256 * sizeof(*pentries)), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetPaletteEntries)(UINT palette, PALETTEENTRY* pentries)
        {
            const HRESULT hr = m_p->GetPaletteEntries(palette, pentries);
            LOG_CALL("GetPaletteEntries", CountText(palette), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetCurrentTexturePalette)(UINT palette)
        {
            const HRESULT hr = m_p->SetCurrentTexturePalette(palette);
            SetOther(hr, "palette", &palette, sizeof(palette));
            LOG_CALL("SetCurrentTexturePalette", CountText(palette), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetCurrentTexturePalette)(UINT* ppalette)
        {
            const HRESULT hr = m_p->GetCurrentTexturePalette(ppalette);
            LOG_CALL("GetCurrentTexturePalette", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetScissorRect)(CONST RECT* prect)
        {
            const HRESULT hr = m_p->SetScissorRect(prect);
            if (plog->Follows(hr) && prect)
                GetSettings().scissor = *prect;
            LOG_CALL("SetScissorRect", RectText(prect), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetScissorRect)(RECT* prect)
        {
            const HRESULT hr = m_p->GetScissorRect(prect);
            LOG_CALL("GetScissorRect", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetSoftwareVertexProcessing)(BOOL bSoftware)
        {
            const HRESULT hr = m_p->SetSoftwareVertexProcessing(bSoftware);
            SetOther(hr, "software", &bSoftware, sizeof(bSoftware));
            LOG_CALL("SetSoftwareVertexProcessing", Text("%d", bSoftware), ResultText(hr));
            return hr;
        }
        STDMETHOD_(BOOL, GetSoftwareVertexProcessing)()
        {
            const BOOL result = m_p->GetSoftwareVertexProcessing();
            LOG_CALL("GetSoftwareVertexProcessing", "", Text("%d", result));
            return result;
        }
        STDMETHOD(SetNPatchMode)(float segments)
        {
            const HRESULT hr = m_p->SetNPatchMode(segments);
            SetOther(hr, "npatch", &segments, sizeof(segments));
            LOG_CALL("SetNPatchMode", Text("%.9g", segments), ResultText(hr));
            return hr;
        }
        STDMETHOD_(float, GetNPatchMode)()
        {
            const float result = m_p->GetNPatchMode();
            LOG_CALL("GetNPatchMode", "", Text("%.9g", result));
            return result;
        }

        //
        // Drawing
        //

        STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE type, UINT start, UINT cPrimitives)
        {
            const HRESULT hr = m_p->DrawPrimitive(type, start, cPrimitives);
            const UINT stride = GetSettings().streams[0].stride;
            plog->LogCombination(hr, type, stride);
            if (plog->LogsEveryCall()) {
                LogDraw("DrawPrimitive", type, hr, Text(", primitives=%u, start=%u", cPrimitives, start),
                    plog->BuffersText((INT)start, CornerCount(type, cPrimitives), false, 0, 0));
            }
            return hr;
        }
        STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE type, INT base, UINT minIndex, UINT cVertices, UINT start, UINT cPrimitives)
        {
            const HRESULT hr = m_p->DrawIndexedPrimitive(type, base, minIndex, cVertices, start, cPrimitives);
            const UINT stride = GetSettings().streams[0].stride;
            plog->LogCombination(hr, type, stride);
            if (plog->LogsEveryCall()) {
                LogDraw("DrawIndexedPrimitive", type, hr, Text(", primitives=%u, vertices=%u, min=%u, base=%d, start=%u", cPrimitives, cVertices, minIndex,
                    base, start), plog->BuffersText(base + (INT)minIndex, cVertices, true, start, CornerCount(type, cPrimitives)));
            }
            return hr;
        }
        STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE type, UINT cPrimitives, CONST void* pvertices, UINT stride)
        {
            const HRESULT hr = m_p->DrawPrimitiveUP(type, cPrimitives, pvertices, stride);
            plog->LogCombination(hr, type, stride);
            if (plog->LogsEveryCall()) {
                LogDraw("DrawPrimitiveUP", type, hr, Text(", primitives=%u", cPrimitives), Text(" stream0=stride%u#", stride)
                    + (pvertices ? HashText(HashBytes(pvertices, (size_t)CornerCount(type, cPrimitives) * stride)) : "none"));
            }
            ForgetBuffers(hr, false);
            return hr;
        }
        STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE type, UINT minIndex, UINT cVertices, UINT cPrimitives, CONST void* pindices, D3DFORMAT format, CONST void* pvertices, UINT stride)
        {
            const HRESULT hr = m_p->DrawIndexedPrimitiveUP(type, minIndex, cVertices, cPrimitives, pindices, format, pvertices, stride);
            plog->LogCombination(hr, type, stride);
            if (plog->LogsEveryCall()) {
                const size_t cbIndices = (size_t)CornerCount(type, cPrimitives) * (format == D3DFMT_INDEX32 ? 4 : 2);
                LogDraw("DrawIndexedPrimitiveUP", type, hr,
                    Text(", primitives=%u, vertices=%u, min=%u, ", cPrimitives, cVertices, minIndex) + FormatText(format),
                    Text(" stream0=stride%u#", stride)
                    + (pvertices ? HashText(HashBytes((const BYTE*)pvertices + (size_t)minIndex * stride, (size_t)cVertices * stride)) : "none")
                    + " indices=#" + (pindices ? HashText(HashBytes(pindices, cbIndices)) : "none"));
            }
            ForgetBuffers(hr, true);
            return hr;
        }
        STDMETHOD(ProcessVertices)(UINT source, UINT dest, UINT cVertices, IDirect3DVertexBuffer9* pdest, IDirect3DVertexDeclaration9* pdeclaration, DWORD flags)
        {
            const HRESULT hr = m_p->ProcessVertices(source, dest, cVertices, plog->Real(pdest), pdeclaration, flags);
            if (Object* pobject = SUCCEEDED(hr) && pdest ? plog->FindStandIn(pdest) : nullptr)
                pobject->pbuffer->bCopied = false;      // written by Direct3D
            plog->Call(strName, "ProcessVertices", Text("%u, %u, %u, ", source, dest, cVertices) + plog->NameOf(pdest) + ", " + plog->NameOf(pdeclaration)
                + Text(", flags=0x%x", flags), ResultText(hr));
            return hr;
        }

        //
        // Vertices and shaders
        //

        STDMETHOD(CreateVertexDeclaration)(CONST D3DVERTEXELEMENT9* pelements, IDirect3DVertexDeclaration9** ppdeclaration)
        {
            const HRESULT hr = m_p->CreateVertexDeclaration(pelements, ppdeclaration);
            LogNotWrapped("CreateVertexDeclaration", "declaration", hr, ppdeclaration);
            return hr;
        }
        STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9* pdeclaration)
        {
            const HRESULT hr = m_p->SetVertexDeclaration(pdeclaration);
            if (plog->Follows(hr)) {
                GetSettings().strDeclaration = pdeclaration ? plog->NameOf(pdeclaration) : "";
                GetSettings().choices.fvf = 0;
                GetSettings().bChanged = true;
            }
            LOG_CALL("SetVertexDeclaration", plog->NameOf(pdeclaration), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetVertexDeclaration)(IDirect3DVertexDeclaration9** ppdeclaration)
        {
            const HRESULT hr = m_p->GetVertexDeclaration(ppdeclaration);
            LOG_CALL("GetVertexDeclaration", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(SetFVF)(DWORD fvf)
        {
            const HRESULT hr = m_p->SetFVF(fvf);
            if (plog->Follows(hr)) {
                GetSettings().choices.fvf = fvf;
                GetSettings().strDeclaration.clear();
                GetSettings().bChanged = true;
            }
            LOG_CALL("SetFVF", Text("0x%x", fvf), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetFVF)(DWORD* pfvf)
        {
            const HRESULT hr = m_p->GetFVF(pfvf);
            LOG_CALL("GetFVF", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateVertexShader)(CONST DWORD* pfunction, IDirect3DVertexShader9** ppshader)
        {
            const HRESULT hr = m_p->CreateVertexShader(pfunction, ppshader);
            LogNotWrapped("CreateVertexShader", "vertexshader", hr, ppshader);
            return hr;
        }
        STDMETHOD(SetVertexShader)(IDirect3DVertexShader9* pshader)
        {
            const HRESULT hr = m_p->SetVertexShader(pshader);
            if (plog->Follows(hr))
                GetSettings().strVertexShader = pshader ? plog->NameOf(pshader) : "";
            LOG_CALL("SetVertexShader", plog->NameOf(pshader), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetVertexShader)(IDirect3DVertexShader9** ppshader)
        {
            const HRESULT hr = m_p->GetVertexShader(ppshader);
            LOG_CALL("GetVertexShader", "", ResultText(hr));
            return hr;
        }

        // The numbers given to shaders
#define SHADER_CONSTANTS(name, type, perRegister)                                                               \
        STDMETHOD(Set##name)(UINT start, CONST type* pdata, UINT c)                                             \
        {                                                                                                       \
            const HRESULT hr = m_p->Set##name(start, pdata, c);                                                 \
            SetOther(hr, Text(#name "%u", start), pdata, c * perRegister * sizeof(type));                       \
            LOG_CALL("Set" #name, Text("%u, ", start) + DataText(pdata, c * perRegister * sizeof(type)), ResultText(hr)); \
            return hr;                                                                                          \
        }                                                                                                       \
        STDMETHOD(Get##name)(UINT start, type* pdata, UINT c)                                                   \
        {                                                                                                       \
            const HRESULT hr = m_p->Get##name(start, pdata, c);                                                 \
            LOG_CALL("Get" #name, Text("%u, %u", start, c), ResultText(hr));                                    \
            return hr;                                                                                          \
        }

        SHADER_CONSTANTS(VertexShaderConstantF, float, 4)
        SHADER_CONSTANTS(VertexShaderConstantI, int, 4)
        SHADER_CONSTANTS(VertexShaderConstantB, BOOL, 1)
        SHADER_CONSTANTS(PixelShaderConstantF, float, 4)
        SHADER_CONSTANTS(PixelShaderConstantI, int, 4)
        SHADER_CONSTANTS(PixelShaderConstantB, BOOL, 1)
#undef SHADER_CONSTANTS

        STDMETHOD(SetStreamSource)(UINT number, IDirect3DVertexBuffer9* pvb, UINT offset, UINT stride)
        {
            const HRESULT hr = m_p->SetStreamSource(number, plog->Real(pvb), offset, stride);
            if (plog->Follows(hr) && number < c_cStreams) {
                Object* pobject = pvb ? plog->FindStandIn(pvb) : nullptr;
                Settings::Stream& stream = GetSettings().streams[number];
                stream.pbuffer = pobject ? pobject->pbuffer : nullptr;
                stream.offset = offset;
                stream.stride = stride;
            }
            LOG_CALL("SetStreamSource", Text("%u, ", number) + plog->NameOf(pvb) + Text(", offset=%u, stride=%u", offset, stride), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetStreamSource)(UINT number, IDirect3DVertexBuffer9** ppvb, UINT* poffset, UINT* pstride)
        {
            const HRESULT hr = m_p->GetStreamSource(number, ppvb, poffset, pstride);
            if (SUCCEEDED(hr) && ppvb && *ppvb)
                *ppvb = plog->GiveVertices(*ppvb, number < c_cStreams ? GetSettings().streams[number].pbuffer : nullptr);
            LOG_CALL("GetStreamSource", CountText(number), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetStreamSourceFreq)(UINT number, UINT setting)
        {
            const HRESULT hr = m_p->SetStreamSourceFreq(number, setting);
            SetOther(hr, Text("frequency%u", number), &setting, sizeof(setting));
            LOG_CALL("SetStreamSourceFreq", Text("%u, 0x%x", number, setting), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetStreamSourceFreq)(UINT number, UINT* psetting)
        {
            const HRESULT hr = m_p->GetStreamSourceFreq(number, psetting);
            LOG_CALL("GetStreamSourceFreq", CountText(number), ResultText(hr));
            return hr;
        }
        STDMETHOD(SetIndices)(IDirect3DIndexBuffer9* pib)
        {
            const HRESULT hr = m_p->SetIndices(plog->Real(pib));
            if (plog->Follows(hr)) {
                Object* pobject = pib ? plog->FindStandIn(pib) : nullptr;
                GetSettings().pindices = pobject ? pobject->pbuffer : nullptr;
            }
            LOG_CALL("SetIndices", plog->NameOf(pib), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetIndices)(IDirect3DIndexBuffer9** ppib)
        {
            const HRESULT hr = m_p->GetIndices(ppib);
            if (SUCCEEDED(hr) && ppib && *ppib)
                *ppib = plog->GiveIndices(*ppib, GetSettings().pindices);
            LOG_CALL("GetIndices", "", ResultText(hr));
            return hr;
        }
        STDMETHOD(CreatePixelShader)(CONST DWORD* pfunction, IDirect3DPixelShader9** ppshader)
        {
            const HRESULT hr = m_p->CreatePixelShader(pfunction, ppshader);
            LogNotWrapped("CreatePixelShader", "pixelshader", hr, ppshader);
            return hr;
        }
        STDMETHOD(SetPixelShader)(IDirect3DPixelShader9* pshader)
        {
            const HRESULT hr = m_p->SetPixelShader(pshader);
            if (plog->Follows(hr))
                GetSettings().strPixelShader = pshader ? plog->NameOf(pshader) : "";
            LOG_CALL("SetPixelShader", plog->NameOf(pshader), ResultText(hr));
            return hr;
        }
        STDMETHOD(GetPixelShader)(IDirect3DPixelShader9** ppshader)
        {
            const HRESULT hr = m_p->GetPixelShader(ppshader);
            LOG_CALL("GetPixelShader", "", ResultText(hr));
            return hr;
        }

        // The game draws no patches, so what these draw with isn't logged.
        STDMETHOD(DrawRectPatch)(UINT handle, CONST float* psegments, CONST D3DRECTPATCH_INFO* pinfo)
        {
            const HRESULT hr = m_p->DrawRectPatch(handle, psegments, pinfo);
            plog->Call(strName, "DrawRectPatch", Text("%u, ", handle) + FloatsText(psegments, 4) + ", not followed", ResultText(hr));
            return hr;
        }
        STDMETHOD(DrawTriPatch)(UINT handle, CONST float* psegments, CONST D3DTRIPATCH_INFO* pinfo)
        {
            const HRESULT hr = m_p->DrawTriPatch(handle, psegments, pinfo);
            plog->Call(strName, "DrawTriPatch", Text("%u, ", handle) + FloatsText(psegments, 3) + ", not followed", ResultText(hr));
            return hr;
        }
        STDMETHOD(DeletePatch)(UINT handle)
        {
            const HRESULT hr = m_p->DeletePatch(handle);
            LOG_CALL("DeletePatch", CountText(handle), ResultText(hr));
            return hr;
        }
        STDMETHOD(CreateQuery)(D3DQUERYTYPE type, IDirect3DQuery9** ppquery)
        {
            const HRESULT hr = m_p->CreateQuery(type, ppquery);
            LogNotWrapped("CreateQuery", "query", hr, ppquery);
            return hr;
        }
    };

    class DeviceLogFile : public DeviceLogOutput {
    private:
        FILE* m_pfile;

    public:
        DeviceLogFile(FILE* pfile) : m_pfile(pfile) {}
        ~DeviceLogFile() { fclose(m_pfile); }

        void Write(const std::string& strLine)
        {
            fwrite(strLine.data(), 1, strLine.size(), m_pfile);
            fputc('\n', m_pfile);
        }
        void Flush() { fflush(m_pfile); }
    };
}

#undef LOG_CALL

//////////////////////////////////////////////////////////////////////////////
//
// Giving out stand-ins
//
//////////////////////////////////////////////////////////////////////////////

IDirect3DDevice9* DeviceLog::Core::GiveDevice(IDirect3DDevice9* preal, const std::string& strName)
{
    if (void* pexisting = GiveExisting(preal))
        return (IDirect3DDevice9*)pexisting;
    return new DeviceStandIn(this, preal, strName);
}

IDirect3DSurface9* DeviceLog::Core::GiveSurface(IDirect3DSurface9* preal, const SurfaceRef& surface)
{
    if (void* pexisting = GiveExisting(preal))
        return (IDirect3DSurface9*)pexisting;
    return new SurfaceStandIn(this, preal, surface);
}

IDirect3DTexture9* DeviceLog::Core::GiveTexture(IDirect3DTexture9* preal, const ImageRef& pimage)
{
    if (void* pexisting = GiveExisting(preal))
        return (IDirect3DTexture9*)pexisting;
    return new TextureStandIn(this, preal, pimage);
}

IDirect3DVertexBuffer9* DeviceLog::Core::GiveVertices(IDirect3DVertexBuffer9* preal, const BufferRef& pbuffer)
{
    if (void* pexisting = GiveExisting(preal))
        return (IDirect3DVertexBuffer9*)pexisting;
    return pbuffer ? new VerticesStandIn(this, preal, pbuffer) : preal;
}

IDirect3DIndexBuffer9* DeviceLog::Core::GiveIndices(IDirect3DIndexBuffer9* preal, const BufferRef& pbuffer)
{
    if (void* pexisting = GiveExisting(preal))
        return (IDirect3DIndexBuffer9*)pexisting;
    return pbuffer ? new IndicesStandIn(this, preal, pbuffer) : preal;
}

//////////////////////////////////////////////////////////////////////////////
//
// DeviceLog
//
//////////////////////////////////////////////////////////////////////////////

std::shared_ptr<DeviceLogOutput> CreateDeviceLogFile(const char* szFile)
{
    FILE* pfile = nullptr;
    if (fopen_s(&pfile, szFile, "wb") != 0 || !pfile)
        return nullptr;
    return std::make_shared<DeviceLogFile>(pfile);
}

DeviceLog::DeviceLog(std::shared_ptr<DeviceLogOutput> poutput, unsigned int every) :
    m_pcore(std::make_shared<Core>(poutput, every))
{
}

DeviceLog::~DeviceLog()
{
}

IDirect3DDevice9* DeviceLog::Wrap(IDirect3DDevice9* pdevice, const D3DPRESENT_PARAMETERS& params)
{
    const std::string strName = m_pcore->NewName("device");
    m_pcore->ResetSettings(params);
    m_pcore->m_bRecording = false;
    m_pcore->Line(strName + " = " + ParametersText(params));
    return m_pcore->GiveDevice(pdevice, strName);
}
