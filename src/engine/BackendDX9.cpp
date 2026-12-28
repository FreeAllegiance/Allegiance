#include "BackendDX9.h"

#include <algorithm>
#include <cstring>

#include <zassert.h>

#include "D3DDevice9.h"
#include "DrawBatch.h"
#include "MeshLimits.h"
#include "PictureTexture.h"
#include "UIVertexDefn.h"
#include "context.h"

static_assert(sizeof(D3DVERTEX) == GetVertexSize(VertexLayout::Model), "VertexLayout::Model");
static_assert(sizeof(D3DLVERTEX) == GetVertexSize(VertexLayout::ModelLit), "VertexLayout::ModelLit");
static_assert(sizeof(D3DTLVERTEX) == GetVertexSize(VertexLayout::Screen), "VertexLayout::Screen");
static_assert(sizeof(UIVERTEX) == GetVertexSize(VertexLayout::ScreenTextured), "VertexLayout::ScreenTextured");
static_assert(sizeof(UICOLOURFILLVERTEX) == GetVertexSize(VertexLayout::ScreenColored), "VertexLayout::ScreenColored");
static_assert(sizeof(UIFONTVERTEX) == GetVertexSize(VertexLayout::ScreenLetter), "VertexLayout::ScreenLetter");
static_assert(sizeof(UIFONTVERTEX2) == GetVertexSize(VertexLayout::Letter), "VertexLayout::Letter");

BackendDX9* BackendDX9::Get()
{
    static BackendDX9* const s_pbackend = new BackendDX9();     // never deleted: the engine may shut down after main
    return s_pbackend;
}

void BackendDX9::Initialise()
{
    if (m_bInitialised)
        return;
    const bool bHardware = CD3DDevice9::Get()->IsHardwareVP();
    m_sharedElements = bHardware ? 65536 : 32768;
    m_pool = bHardware ? D3DPOOL_MANAGED : D3DPOOL_SYSTEMMEM;
    m_buffers.clear();
    m_bInitialised = true;
}

void BackendDX9::Shutdown()
{
    for (Buffer& buffer : m_buffers) {
        if (buffer.pvertices)
            buffer.pvertices->Release();
        if (buffer.pindices)
            buffer.pindices->Release();
    }
    m_buffers.clear();
    m_bInitialised = false;
}

void BackendDX9::ReleaseForReset()
{
    DrawBatch::Get().Clear();
    m_cardTimer.Release();
    for (Buffer& buffer : m_buffers) {
        if (buffer.kind == Kind::FrameVertices && !buffer.bReleased && buffer.pvertices) {
            buffer.pvertices->Release();
            buffer.pvertices = nullptr;
            buffer.used = 0;
            buffer.bReleased = true;
        }
    }
}

DWORD BackendDX9::GetVertexFormat(VertexLayout layout)
{
    switch (layout) {
        case VertexLayout::Model:           return D3DFVF_VERTEX;
        case VertexLayout::ModelLit:        return D3DFVF_LVERTEX;
        case VertexLayout::Screen:          return D3DFVF_TLVERTEX;
        case VertexLayout::ScreenTextured:  return D3DFVF_UIVERTEX;
        case VertexLayout::ScreenColored:   return D3DFVF_UICOLOURVERT;
        case VertexLayout::ScreenLetter:    return D3DFVF_UIFONTVERTEX;
        case VertexLayout::Letter:          return D3DFVF_UIFONTVERTEX2;
        default:                            return 0;
    }
}

bool BackendDX9::GetVertexLayout(DWORD format, VertexLayout& result)
{
    for (uint32_t i = 0; i < (uint32_t)VertexLayout::Count; ++i) {
        if (GetVertexFormat((VertexLayout)i) == format) {
            result = (VertexLayout)i;
            return true;
        }
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////////
//
// Meshes
//
//////////////////////////////////////////////////////////////////////////////

BackendDX9::Buffer* BackendDX9::GetRoom(Kind kind, VertexLayout layout, uint32_t elementSize, uint32_t count)
{
    Initialise();
    if (kind == Kind::Vertices && !IsCornerCountAllowed(count)) {
        LogTooManyCorners(count);
        return nullptr;
    }

    for (Buffer& buffer : m_buffers) {
        if (buffer.kind == kind && (kind == Kind::Indices || buffer.layout == layout) &&
            FitsInMeshBuffer(buffer.used, buffer.size, count, elementSize))
            return &buffer;
    }

    if (!CanAddMeshBuffer(m_buffers.size())) {
        LogRefusedMesh("all 256 mesh buffers are in use");
        return nullptr;
    }

    Buffer buffer = {};
    buffer.kind = kind;
    buffer.layout = layout;
    buffer.elementSize = elementSize;
    buffer.size = GetMeshBufferBytes(count, m_sharedElements, elementSize);
    if (buffer.size == 0) {
        LogRefusedMesh("it is too big for any buffer");
        return nullptr;
    }

    IDirect3DDevice9* pdevice = CD3DDevice9::Get()->Device();
    const DWORD usage = CD3DDevice9::Get()->IsHardwareVP() ? D3DUSAGE_WRITEONLY : D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING;
    HRESULT hr = D3DERR_INVALIDCALL;
    if (pdevice && kind == Kind::Vertices)
        hr = pdevice->CreateVertexBuffer(buffer.size, usage, GetVertexFormat(layout), m_pool, &buffer.pvertices, nullptr);
    else if (pdevice)
        hr = pdevice->CreateIndexBuffer(buffer.size, usage, D3DFMT_INDEX16, m_pool, &buffer.pindices, nullptr);
    if (hr != D3D_OK) {
        LogRefusedMesh("Direct3D can't create a buffer for it");
        return nullptr;
    }

    m_buffers.push_back(buffer);
    return &m_buffers.back();
}

bool BackendDX9::Store(Kind kind, VertexLayout layout, uint32_t elementSize, const void* pdata, uint32_t count, uint32_t& block, uint32_t& offset)
{
    Buffer* pbuffer = GetRoom(kind, layout, elementSize, count);
    if (!pbuffer)
        return false;

    const uint32_t size = count * elementSize;
    void* p = nullptr;
    const HRESULT hr = kind == Kind::Vertices ? pbuffer->pvertices->Lock(pbuffer->used, size, &p, 0) : pbuffer->pindices->Lock(pbuffer->used, size, &p, 0);
    if (hr != D3D_OK) {
        LogRefusedMesh("its buffer can't be locked");
        return false;
    }
    memcpy(p, pdata, size);
    if (kind == Kind::Vertices)
        pbuffer->pvertices->Unlock();
    else
        pbuffer->pindices->Unlock();

    block = (uint32_t)(pbuffer - m_buffers.data());
    offset = pbuffer->used;
    pbuffer->used += size;
    return true;
}

bool BackendDX9::CreateVertices(VertexLayout layout, const void* pvertices, uint32_t count, MeshVertices& result)
{
    MeshVertices vertices;
    vertices.layout = layout;
    vertices.count = count;
    if (count != 0 && !Store(Kind::Vertices, layout, GetVertexSize(layout), pvertices, count, vertices.block, vertices.offset))
        return false;
    result = vertices;
    return true;
}

bool BackendDX9::CreateIndices(const uint16_t* pindices, uint32_t count, MeshIndices& result)
{
    MeshIndices indices;
    indices.count = count;
    if (count != 0 && !Store(Kind::Indices, VertexLayout::Count, sizeof(uint16_t), pindices, count, indices.block, indices.offset))
        return false;
    result = indices;
    return true;
}

// The game has never given the memory of a mesh back, and the calls are to stay as they are.
void BackendDX9::ReleaseVertices(const MeshVertices&)
{
}

void BackendDX9::ReleaseIndices(const MeshIndices&)
{
}

HRESULT BackendDX9::UseMesh(const MeshVertices& vertices, const MeshIndices& indices)
{
    const Buffer& corners = m_buffers[vertices.block];
    CD3DDevice9::Get()->SetStreamSource(0, corners.pvertices, vertices.offset, corners.elementSize);
    return CD3DDevice9::Get()->SetIndices(m_buffers[indices.block].pindices);
}

//////////////////////////////////////////////////////////////////////////////
//
// One-frame vertices
//
//////////////////////////////////////////////////////////////////////////////

// Dynamic: only then is it allowed to write behind what the card still draws, and to start over with fresh memory.
HRESULT BackendDX9::MakeFrameBuffer(Buffer& buffer)
{
    const DWORD usage = CD3DDevice9::Get()->IsHardwareVP() ? D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC :
                                                             D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC | D3DUSAGE_SOFTWAREPROCESSING;
    return CD3DDevice9::Get()->Device()->CreateVertexBuffer(buffer.size, usage, GetVertexFormat(buffer.layout), D3DPOOL_DEFAULT, &buffer.pvertices,
        nullptr);
}

bool BackendDX9::CreateFrameSpace(VertexLayout layout, uint32_t count, FrameSpace& result)
{
    Initialise();
    const uint32_t elementSize = GetVertexSize(layout);
    result = FrameSpace();

    // The space of the same layout is shared if it isn't larger than what is asked for.
    uint32_t block = 0;
    while (block < m_buffers.size() && !(m_buffers[block].kind == Kind::FrameVertices && m_buffers[block].layout == layout &&
                                         m_buffers[block].size <= count * elementSize))
        ++block;

    if (block == m_buffers.size()) {
        if (!CanAddMeshBuffer(block)) {
            retailf("Dynamic vertex buffer refused: all %u mesh buffers are in use\n", c_cMaxMeshBuffers);
            return false;
        }

        Buffer buffer = {};
        buffer.kind = Kind::FrameVertices;
        buffer.layout = layout;
        buffer.elementSize = elementSize;
        buffer.size = count * elementSize;

        IDirect3DDevice9* pdevice = CD3DDevice9::Get()->Device();
        // BT - 10/17 - Hunting for the reason CreateVertexBuffer is failing.
        if (pdevice == nullptr)
            (*(int*)0) = 0; // Force exception here.

        const HRESULT hr = MakeFrameBuffer(buffer);
        ZRetailAssert(hr != D3DERR_INVALIDCALL && hr != D3DERR_OUTOFVIDEOMEMORY && hr != E_OUTOFMEMORY);
        buffer.bReleased = FAILED(hr);      // OpenFrameVertices tries again
        m_buffers.push_back(buffer);
    }

    m_buffers[block].used = 0;
    result.layout = layout;
    result.block = block;
    return true;
}

bool BackendDX9::OpenFrameVertices(const FrameSpace& space, uint32_t count, void*& pvertices, uint32_t& first)
{
    if (space.block >= m_buffers.size())
        return false;       // This space was refused.
    Buffer& buffer = m_buffers[space.block];

    if (buffer.bReleased) {
        if (FAILED(MakeFrameBuffer(buffer)))
            return false;       // the device isn't back yet
        buffer.bReleased = false;
    }

    // Behind what was written before, which the card may still be drawing. At the end, start over with fresh memory.
    const uint32_t size = count * buffer.elementSize;
    DWORD flags = D3DLOCK_NOOVERWRITE;
    if (buffer.used * buffer.elementSize > buffer.size - size) {
        flags = D3DLOCK_DISCARD;
        buffer.used = 0;
    }
    if (buffer.pvertices->Lock(buffer.used * buffer.elementSize, size, &pvertices, flags) != D3D_OK)
        return false;

    first = buffer.used;
    buffer.used += count;
    return true;
}

void BackendDX9::CloseFrameVertices(const FrameSpace& space)
{
    m_buffers[space.block].pvertices->Unlock();
}

HRESULT BackendDX9::UseFrameVertices(const FrameSpace& space)
{
    const Buffer& buffer = m_buffers[space.block];
    return CD3DDevice9::Get()->SetStreamSource(0, buffer.pvertices, 0, buffer.elementSize);
}

//////////////////////////////////////////////////////////////////////////////
//
// Textures
//
// A handle is the number of a bank (the top 8 bits) and a place in it. Each bank has 64.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    const uint32_t c_bankSize = 64;

    // 0 for what the game doesn't use
    int GetPixelBytes(D3DFORMAT format)
    {
        switch (format) {
            case D3DFMT_R5G6B5:
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5:
            case D3DFMT_A4R4G4B4:
            case D3DFMT_A8L8:       return 2;
            case D3DFMT_X8R8G8B8:
            case D3DFMT_A8R8G8B8:   return 4;
            default:                return 0;
        }
    }
}

uint32_t BackendDX9::GetStoredSide(uint32_t side)
{
    uint32_t cBits = 0, cOnes = 0;
    for (uint32_t value = side; value != 0; value >>= 1) {
        ++cBits;
        cOnes += value & 1;
    }
    return cOnes == 1 ? side : 1u << cBits;
}

D3DFORMAT BackendDX9::GetD3DFormat(TextureFormat format)
{
    switch (format) {
        case TextureFormat::R5G6B5:     return D3DFMT_R5G6B5;
        case TextureFormat::X1R5G5B5:   return D3DFMT_X1R5G5B5;
        case TextureFormat::A1R5G5B5:   return D3DFMT_A1R5G5B5;
        case TextureFormat::A4R4G4B4:   return D3DFMT_A4R4G4B4;
        case TextureFormat::X8R8G8B8:   return D3DFMT_X8R8G8B8;
        case TextureFormat::A8R8G8B8:   return D3DFMT_A8R8G8B8;
        case TextureFormat::A8L8:       return D3DFMT_A8L8;
        case TextureFormat::Letters:    return D3DFMT_A8;
        default:                        return D3DFMT_UNKNOWN;
    }
}

TextureFormat BackendDX9::GetTextureFormat(D3DFORMAT format)
{
    for (uint32_t i = 0; i <= (uint32_t)TextureFormat::Letters; ++i) {
        if (GetD3DFormat((TextureFormat)i) == format)
            return (TextureFormat)i;
    }
    return TextureFormat::Unknown;
}

BackendDX9::Texture* BackendDX9::Find(TextureHandle texture)
{
    const uint32_t bank = texture >> 24, place = texture & 0x00FFFFFF;
    return bank < m_banks.size() && place < c_bankSize ? &m_banks[bank]->textures[place] : nullptr;
}

TextureHandle BackendDX9::ReserveTexture()
{
    uint32_t bank = 0, place = c_bankSize;
    for (; bank < m_banks.size(); ++bank) {
        if (m_banks[bank]->cReserved == c_bankSize)
            continue;
        place = 0;
        while (place < c_bankSize && m_banks[bank]->textures[place].bValid)
            ++place;
        if (place < c_bankSize)
            break;
    }
    if (bank == m_banks.size()) {
        ZAssert(bank < 256);
        place = 0;
        m_banks.push_back(std::unique_ptr<Bank>(new Bank()));
        // Every bank but the first has always counted its first texture twice, and so is full one early.
        if (bank != 0)
            ++m_banks[bank]->cReserved;
    }
    ++m_banks[bank]->cReserved;
    ++m_cTextures;
    return bank << 24 | place;
}

bool BackendDX9::HasTexture(TextureHandle texture)
{
    const Texture* ptexture = Find(texture);
    return ptexture && ptexture->bValid;
}

IDirect3DTexture9* BackendDX9::GetD3DTexture(TextureHandle texture)
{
    const Texture* ptexture = Find(texture);
    return ptexture ? ptexture->ptexture : nullptr;
}

D3DFORMAT BackendDX9::GetD3DTextureFormat(TextureHandle texture)
{
    const Texture* ptexture = Find(texture);
    return ptexture ? ptexture->format : D3DFMT_UNKNOWN;
}

bool BackendDX9::GetTextureDesc(TextureHandle texture, D3DSURFACE_DESC& result)
{
    const Texture* ptexture = Find(texture);
    return ptexture && ptexture->ptexture && SUCCEEDED(ptexture->ptexture->GetLevelDesc(0, &result));
}

void BackendDX9::StartCopy(Texture& texture, const D3DSURFACE_DESC& desc)
{
    const int bytes = GetPixelBytes(desc.Format);
    texture.copy.clear();
    texture.copyPitch = 0;
    if (bytes == 0)
        return;
    texture.copyPitch = ((int)desc.Width * bytes + 3) & ~3;        // rows of 16 bits are read two pixels at a time
    texture.copyPixelBytes = bytes;
    texture.copyRow = (int)desc.Width * bytes;
    texture.copy.resize((size_t)texture.copyPitch * desc.Height);
}

// From the pixels of a texture that is locked
void BackendDX9::UpdateCopy(Texture& texture)
{
    const int height = (int)(texture.copy.size() / texture.copyPitch);
    const RECT all = { 0, 0, texture.copyRow / texture.copyPixelBytes, height };
    const RECT& area = texture.bLockedAll ? all : texture.lockedArea;
    const size_t cbRow = (size_t)(area.right - area.left) * texture.copyPixelBytes;
    for (int y = area.top; y < area.bottom; ++y)
        memcpy(&texture.copy[(size_t)y * texture.copyPitch + area.left * texture.copyPixelBytes],
               (const BYTE*)texture.locked.pBits + (ptrdiff_t)(y - area.top) * texture.locked.Pitch, cbRow);
}

void BackendDX9::UpdateCopy(Texture& texture, const Picture& picture)
{
    if (texture.copy.empty())
        return;
    if (picture.levels.empty() || picture.levels[0].pitch != texture.copyRow ||
        (size_t)picture.levels[0].height * texture.copyPitch != texture.copy.size()) {
        texture.copy.clear();       // better none than a wrong one: it is read from Direct3D then
        return;
    }
    const PictureLevel& level = picture.levels[0];
    for (int y = 0; y < level.height; ++y)
        memcpy(&texture.copy[(size_t)y * texture.copyPitch], picture.GetPixels() + (size_t)y * level.pitch, level.pitch);
}

bool BackendDX9::CreateTexture(uint32_t width, uint32_t height, TextureFormat format, const TextureOptions& options, TextureHandle& result)
{
    const TextureHandle texture = ReserveTexture();
    if (!CreateTextureAt(texture, width, height, GetD3DFormat(format), options))
        return false;
    result = texture;
    return true;
}

bool BackendDX9::CreateTextureAt(TextureHandle texture, uint32_t width, uint32_t height, D3DFORMAT format, const TextureOptions& options)
{
    Texture& t = *Find(texture);
    t.width = width;
    t.height = height;
    t.copy.clear();

    // Textures greater than 2048 wide/height not supported on all cards.
    ZAssert(options.bMemoryOnly || width <= 2048);

    IDirect3DDevice9* pdevice = CD3DDevice9::Get()->Device();
    const D3DPOOL pool = options.bMemoryOnly ? D3DPOOL_SCRATCH : D3DPOOL_MANAGED;
    HRESULT hr = pdevice->CreateTexture(width, height, options.bSmallVersions ? 0 : 1, options.bSmallVersions ? D3DUSAGE_AUTOGENMIPMAP : 0,
                                        format, pool, &t.ptexture, nullptr);

    // BT - 10/17 - On some cards, the target texture format cannot be created because it's not supported. Let's find one that is.
    for (int i = D3DFMT_R8G8B8; i < D3DFMT_A16B16G16R16 && FAILED(hr); i++)
        hr = pdevice->CreateTexture(width, height, 1, 0, (D3DFORMAT)i, pool, &t.ptexture, nullptr);

    if (FAILED(hr)) {
        debugf("Direct3D made no texture of %u x %u in format %d, hr=0x%08x\n", width, height, (int)format, hr);
        t.ptexture = nullptr;
        return false;
    }

    D3DSURFACE_DESC desc = {};
    t.ptexture->GetLevelDesc(0, &desc);
    t.storedWidth = GetStoredSide(desc.Width);
    t.storedHeight = GetStoredSide(desc.Height);
    if (hr == D3D_OK) {
        t.format = format;      // the one asked for, also if the card has it in another
        t.bValid = true;
    }
    if (options.bSmallVersions) {
        t.ptexture->SetAutoGenFilterType(CD3DDevice9::Get()->GetMipFilter());
        t.bSmallVersions = true;
    }
    if (options.bKeepCopy)
        StartCopy(t, desc);
    return hr == D3D_OK;
}

HRESULT BackendDX9::CreatePictureAt(TextureHandle texture, const void* pdata, size_t cb, uint32_t width, uint32_t height, bool bBlackIsClear,
                                    const TextureOptions& options)
{
    Texture& t = *Find(texture);
    PictureOptions wanted;
    wanted.width = width;
    wanted.height = height;
    wanted.bBlackIsClear = bBlackIsClear;
    if (options.bSmallVersions) {
        t.bSmallVersions = true;
        wanted.cMipLevels = 0;      // all of them
    }

    IDirect3DDevice9* pdevice = CD3DDevice9::Get()->Device();
    Picture picture;
    const HRESULT hr = CreatePictureTexture(pdevice, pdata, cb, wanted, &t.ptexture, options.bKeepCopy ? &picture : nullptr);
    if (FAILED(hr))
        CreateBlankTexture(pdevice, width, height, &t.ptexture);

    t.width = width;
    t.height = height;
    t.storedWidth = GetStoredSide(width);
    t.storedHeight = GetStoredSide(height);
    t.format = D3DFMT_A8R8G8B8;

    // Without even a blank texture (no memory), the handle stays taken: another picture in its place would show up here.
    t.bValid = true;

    if (t.ptexture) {
        D3DSURFACE_DESC desc = {};
        t.ptexture->GetLevelDesc(0, &desc);
        t.storedWidth = GetStoredSide(desc.Width);
        t.storedHeight = GetStoredSide(desc.Height);
        t.format = desc.Format;
        if (options.bKeepCopy) {
            StartCopy(t, desc);
            if (SUCCEEDED(hr))
                UpdateCopy(t, picture);     // the blank one is all zeros, as the new copy is
        }
    }
    return hr;
}

bool BackendDX9::CreateTarget(uint32_t width, uint32_t height, TextureHandle& result)
{
    const TextureHandle texture = ReserveTexture();
    if (!CreateTargetAt(texture, width, height))
        return false;
    result = texture;
    return true;
}

bool BackendDX9::CreateTargetAt(TextureHandle texture, uint32_t width, uint32_t height)
{
    ZAssert((width != 0) && (height != 0) && "Render target created with zero dimension");
    Texture& t = *Find(texture);
    t.width = width;
    t.height = height;
    t.storedWidth = GetStoredSide(width);
    t.storedHeight = GetStoredSide(height);

    // Fixed format for now. Render targets must go in DEFAULT pool.
    const HRESULT hr = CD3DDevice9::Get()->Device()->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
                                                                   &t.ptexture, nullptr);
    if (hr == D3D_OK) {
        t.format = D3DFMT_A8R8G8B8;
        t.bValid = true;
        t.bTarget = true;
        t.bReleased = false;
    }
    ZAssert(hr == D3D_OK);
    return hr == D3D_OK;
}

void BackendDX9::ReleaseTargetsForReset()
{
    for (const std::unique_ptr<Bank>& pbank : m_banks) {
        for (Texture& t : pbank->textures) {
            if (t.bValid && t.bTarget && !t.bReleased) {
                t.ptexture->Release();
                t.ptexture = nullptr;
                t.bReleased = true;
            }
        }
    }
}

bool BackendDX9::RestoreTarget(TextureHandle target)
{
    const Texture& t = *Find(target);
    return !t.bReleased || CreateTargetAt(target, t.width, t.height);
}

void BackendDX9::ReleaseTexture(TextureHandle texture)
{
    Texture* ptexture = Find(texture);
    if (!ptexture || !ptexture->bValid || !ptexture->ptexture)
        return;
    DrawBatch::Finish();
    // While something else holds on to it, the place stays taken.
    if (ptexture->ptexture->Release() == 0) {
        --m_banks[texture >> 24]->cReserved;
        --m_cTextures;
        *ptexture = Texture();
    }
}

bool BackendDX9::GetTextureInfo(TextureHandle texture, TextureInfo& result)
{
    const Texture* ptexture = Find(texture);
    if (!ptexture)
        return false;
    result.width = ptexture->width;
    result.height = ptexture->height;
    result.storedWidth = ptexture->storedWidth;
    result.storedHeight = ptexture->storedHeight;
    result.format = GetTextureFormat(ptexture->format);
    return ptexture->bValid;
}

HRESULT BackendDX9::Lock(TextureHandle texture, const RECT* parea, DWORD flags, D3DLOCKED_RECT& result)
{
    // BT - 10/17 - Fixing VRAMManager crash when a surface that doesn't have a texture is attempted to be painted.
    Texture* ptexture = Find(texture);
    if (!ptexture || !ptexture->ptexture)
        return D3DERR_NOTAVAILABLE;

    DrawBatch::Finish();
    const HRESULT hr = ptexture->ptexture->LockRect(0, &result, parea, flags);
    if (hr == D3D_OK) {
        ptexture->locked = result;
        ptexture->bLocked = (flags & D3DLOCK_READONLY) == 0;
        ptexture->bLockedAll = parea == nullptr;
        if (parea)
            ptexture->lockedArea = *parea;
    }
    return hr;
}

HRESULT BackendDX9::Unlock(TextureHandle texture)
{
    Texture& t = *Find(texture);
    if (t.bCopyOpen) {
        t.bCopyOpen = false;
        return D3D_OK;
    }

    if (t.bLocked && !t.copy.empty())
        UpdateCopy(t);
    t.bLocked = false;
    const HRESULT hr = t.ptexture->UnlockRect(0);
    if (t.bSmallVersions)
        t.ptexture->GenerateMipSubLevels();
    return hr;
}

// The flags are 0 for reading as well: that is what the game has always asked for.
bool BackendDX9::OpenTexture(TextureHandle texture, TextureAccess access, const PixelRect* parea, void*& ppixels, int& pitch)
{
    Texture* ptexture = Find(texture);
    if (access == TextureAccess::Read && ptexture && !ptexture->copy.empty()) {
        if (ptexture->bLocked || ptexture->bCopyOpen)
            return false;
        const PixelRect all = { 0, 0, ptexture->copyRow / ptexture->copyPixelBytes, (int)(ptexture->copy.size() / ptexture->copyPitch) };
        const PixelRect area = parea ? *parea : all;
        if (area.left < 0 || area.top < 0 || area.left >= area.right || area.top >= area.bottom || area.right > all.right || area.bottom > all.bottom)
            return false;
        ppixels = &ptexture->copy[(size_t)area.top * ptexture->copyPitch + area.left * ptexture->copyPixelBytes];
        pitch = ptexture->copyPitch;
        ptexture->bCopyOpen = true;
        return true;
    }

    const RECT area = parea ? RECT{ parea->left, parea->top, parea->right, parea->bottom } : RECT();
    D3DLOCKED_RECT locked;
    if (FAILED(Lock(texture, parea ? &area : nullptr, 0, locked)))
        return false;
    ppixels = locked.pBits;
    pitch = locked.Pitch;
    return true;
}

void BackendDX9::CloseTexture(TextureHandle texture)
{
    Unlock(texture);
}

HRESULT BackendDX9::HoldTexture(TextureHandle texture, IDirect3DSurface9** ppheld)
{
    IDirect3DTexture9* const ptexture = GetD3DTexture(texture);
    return ptexture ? ptexture->GetSurfaceLevel(0, ppheld) : D3DERR_NOTAVAILABLE;
}

HRESULT BackendDX9::FillTexture(TextureHandle texture, const Picture& picture)
{
    D3DSURFACE_DESC desc;
    if (!GetTextureDesc(texture, desc))
        return D3DERR_NOTAVAILABLE;
    const PictureLevel& size = picture.levels[0];
    if (desc.Format != picture.format || desc.Width != (UINT)size.width || desc.Height != (UINT)size.height)
        return D3DERR_INVALIDCALL;

    DrawBatch::Finish();
    Texture& t = *Find(texture);
    D3DLOCKED_RECT locked;
    const HRESULT hr = t.ptexture->LockRect(0, &locked, nullptr, 0);
    if (FAILED(hr))
        return hr;
    for (int y = 0; y < size.height; ++y)
        memcpy((BYTE*)locked.pBits + (ptrdiff_t)y * locked.Pitch, picture.GetPixels() + (size_t)y * size.pitch, size.pitch);
    UpdateCopy(t, picture);
    return t.ptexture->UnlockRect(0);
}

HRESULT BackendDX9::ResizeTexture(TextureHandle source, bool bBlackIsClear, TextureHandle target)
{
    DrawBatch::Finish();
    IDirect3DSurface9 *psource = nullptr, *ptarget = nullptr;
    HRESULT hr = Find(source)->ptexture->GetSurfaceLevel(0, &psource);
    if (SUCCEEDED(hr))
        hr = Find(target)->ptexture->GetSurfaceLevel(0, &ptarget);
    Texture& t = *Find(target);
    Picture picture;
    if (SUCCEEDED(hr))
        hr = ResizeSurface(psource, bBlackIsClear, ptarget, t.copy.empty() ? nullptr : &picture);
    if (SUCCEEDED(hr))
        UpdateCopy(t, picture);
    if (ptarget)
        ptarget->Release();
    if (psource)
        psource->Release();
    return hr;
}

HRESULT BackendDX9::PushD3DTarget(TextureHandle target)
{
    ZAssert(target != c_noTexture);
    DrawBatch::Finish();
    TextureInfo info;
    GetTextureInfo(target, info);

    // Following a device reset, this makes the target again.
    const bool bRestored = RestoreTarget(target);
    ZAssert(bRestored);
    (void)bRestored;
    IDirect3DTexture9* const ptexture = GetD3DTexture(target);

    CD3DDevice9* const pDev = CD3DDevice9::Get();
    IDirect3DSurface9* pbefore = nullptr;
    HRESULT hr = pDev->Device()->GetRenderTarget(0, &pbefore);
    if (hr != D3D_OK)
        return hr;

    // Only the screen is smoothed, and a depth buffer has to be like what is drawn on.
    if (pDev->IsAntiAliased() && m_targetsBefore.empty())
        pDev->SetRTDepthStencil();
    m_targetsBefore.push_back(pbefore);

    IDirect3DSurface9* psurface = nullptr;
    try
    {
        ptexture->GetSurfaceLevel(0, &psurface);
        pDev->Device()->SetRenderTarget(0, psurface);
        psurface->Release();
    }
    catch (...)
    {
        // BT - 7/15 - There was a memory access error when getting GetSurfaceLevel(0), so disable the device's color buffer.
        // It appears to happen when the chat window is being drawn while in full screen mode.
        pDev->Device()->SetRenderTarget(0, nullptr);
        if (psurface)
            psurface->Release();
    }

    // Direct3D has the cut-off around all of it now.
    m_cutOff = { 0, 0, (int)info.width, (int)info.height };
    const D3DVIEWPORT9 viewport = { 0, 0, info.width, info.height, 0.0f, 1.0f };
    hr = pDev->SetViewport(&viewport);
    ZAssert(hr == D3D_OK);

    const D3DRECT all = { 0, 0, (LONG)info.width, (LONG)info.height };
    hr = pDev->Clear(1, &all, D3DCLEAR_TARGET, 0x00000000, 1.0f, 0);
    ZAssert(hr == D3D_OK);
    return hr;
}

HRESULT BackendDX9::PopD3DTarget()
{
    ZAssert(!m_targetsBefore.empty());
    if (m_targetsBefore.empty())
        return D3DERR_INVALIDCALL;
    DrawBatch::Finish();

    CD3DDevice9* const pDev = CD3DDevice9::Get();
    IDirect3DSurface9* const psurface = m_targetsBefore.back();
    m_targetsBefore.pop_back();
    HRESULT hr = pDev->Device()->SetRenderTarget(0, psurface);
    ZAssert(hr == D3D_OK);

    D3DSURFACE_DESC desc;
    psurface->GetDesc(&desc);
    m_cutOff = { 0, 0, (int)desc.Width, (int)desc.Height };
    const D3DVIEWPORT9 viewport = { 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
    hr = pDev->SetViewport(&viewport);
    ZAssert(hr == D3D_OK);
    psurface->Release();

    if (pDev->IsAntiAliased() && m_targetsBefore.empty()) {
        hr = pDev->SetBackBufferDepthStencil();
        ZAssert(hr == D3D_OK);
    }
    return hr;
}

bool BackendDX9::PushTarget(TextureHandle target)
{
    const size_t cBefore = m_targetsBefore.size();
    PushD3DTarget(target);
    return m_targetsBefore.size() > cBefore;
}

void BackendDX9::PopTarget()
{
    if (!m_targetsBefore.empty())
        PopD3DTarget();
}

void BackendDX9::SetDrawingArea(const DrawingArea& area)
{
    const D3DVIEWPORT9 viewport = { area.x, area.y, area.width, area.height, area.nearest, area.farthest };
    CD3DDevice9::Get()->SetViewport(&viewport);
}

DrawingArea BackendDX9::GetDrawingArea()
{
    D3DVIEWPORT9 viewport = {};
    CD3DDevice9::Get()->GetViewport(&viewport);
    DrawingArea area;
    area.x = viewport.X;
    area.y = viewport.Y;
    area.width = viewport.Width;
    area.height = viewport.Height;
    area.nearest = viewport.MinZ;
    area.farthest = viewport.MaxZ;
    return area;
}

bool BackendDX9::GetCutOff(PixelRect& area) const
{
    area = m_cutOff;
    return m_bCutOff;
}

void BackendDX9::SetCutOff(const PixelRect* parea)
{
    m_bCutOff = parea != nullptr;
    if (parea) {
        m_cutOff = *parea;
        const RECT rect = { parea->left, parea->top, parea->right, parea->bottom };
        CD3DDevice9::Get()->SetScissorRect(&rect);
    }
    CD3DDevice9::Get()->SetRenderState(D3DRS_SCISSORTESTENABLE, parea ? TRUE : FALSE);
}

void BackendDX9::Clear(uint32_t what, const PixelRect* parea, uint32_t color, float depth)
{
    const DWORD flags = ((what & ClearColor) ? D3DCLEAR_TARGET : 0) | ((what & ClearDepth) ? D3DCLEAR_ZBUFFER : 0);
    D3DRECT rect = {};
    if (parea)
        rect = { parea->left, parea->top, parea->right, parea->bottom };
    CD3DDevice9::Get()->Clear(parea ? 1 : 0, parea ? &rect : nullptr, flags, color, depth, 0);
}

void BackendDX9::FillTarget(TextureHandle target, const PixelRect& area, uint32_t color)
{
    IDirect3DSurface9* psurface = nullptr;
    // BT - 7/15 - There was a memory access error when getting GetSurfaceLevel(0).
    // It appears to happen when the chat window is being drawn while in full screen mode.
    try
    {
        const RECT rect = { area.left, area.top, area.right, area.bottom };
        IDirect3DTexture9* const ptexture = GetD3DTexture(target);
        if (ptexture && SUCCEEDED(ptexture->GetSurfaceLevel(0, &psurface)))
            CD3DDevice9::Get()->ColorFill(psurface, &rect, color);
    }
    catch (...)
    {
        debugf("BackendDX9: a target can't be filled\r\n");
    }
    if (psurface)
        psurface->Release();
}

//////////////////////////////////////////////////////////////////////////////
//
// Pictures into textures: see PictureTexture.h
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    int GetNextPower2(int side)
    {
        int power = 1;
        while (power < side)
            power *= 2;
        return power;
    }

    HRESULT CreateManagedTexture(IDirect3DDevice9* pdevice, int width, int height, size_t cLevels, D3DFORMAT format,
                                 IDirect3DTexture9** pptexture)
    {
        return pdevice->CreateTexture(width, height, (UINT)cLevels, 0, format, D3DPOOL_MANAGED, pptexture, NULL);
    }
}

// The same steps in the same order as D3DX takes, so a texture keeps the size it always had.
void FitTextureSize(const D3DCAPS9& caps, bool bSmallVersions, int& width, int& height)
{
    if (caps.MaxTextureWidth != 0)
        width = (int)std::min((DWORD)width, caps.MaxTextureWidth);
    if (caps.MaxTextureHeight != 0)
        height = (int)std::min((DWORD)height, caps.MaxTextureHeight);

    if ((caps.TextureCaps & D3DPTEXTURECAPS_POW2) != 0 &&
            (bSmallVersions || (caps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) == 0)) {
        width  = GetNextPower2(width);
        height = GetNextPower2(height);
    }
    if ((caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY) != 0)
        width = height = std::min(width, height);
    if (caps.MaxTextureAspectRatio != 0) {
        const long long ratio = caps.MaxTextureAspectRatio;
        width  = (int)std::min((long long)width,  height * ratio);
        height = (int)std::min((long long)height, width  * ratio);
    }
}

HRESULT CreatePictureTexture(IDirect3DDevice9* pdevice, const void* pdata, size_t cb, const PictureOptions& options,
                             IDirect3DTexture9** pptexture, Picture* ppicture)
{
    *pptexture = NULL;
    PictureOptions fitted = options;
    if (options.width == 0 || options.height == 0) {
        PictureInfo info;
        const HRESULT hr = ReadPictureInfo(pdata, cb, info);
        if (FAILED(hr))
            return hr;
        fitted.width  = options.width  != 0 ? options.width  : info.width;
        fitted.height = options.height != 0 ? options.height : info.height;
    }
    if (fitted.width < 0 || fitted.height < 0)
        return E_INVALIDARG;

    D3DCAPS9 caps;
    HRESULT hr = pdevice->GetDeviceCaps(&caps);
    if (FAILED(hr))
        return hr;
    FitTextureSize(caps, options.cMipLevels != 1, fitted.width, fitted.height);

    Picture picture;
    hr = LoadPicture(pdata, cb, fitted, picture);
    if (FAILED(hr))
        return hr;

    IDirect3DTexture9* ptexture = NULL;
    hr = CreateManagedTexture(pdevice, fitted.width, fitted.height, picture.levels.size(), picture.format, &ptexture);
    if (FAILED(hr))
        return hr;
    for (size_t i = 0; i < picture.levels.size() && SUCCEEDED(hr); ++i) {
        IDirect3DSurface9* psurface = NULL;
        hr = ptexture->GetSurfaceLevel((UINT)i, &psurface);
        if (SUCCEEDED(hr)) {
            hr = CopyPictureToSurface(picture, i, psurface);
            psurface->Release();
        }
    }
    if (FAILED(hr))
        ptexture->Release();
    else
        *pptexture = ptexture;
    if (SUCCEEDED(hr) && ppicture)
        *ppicture = std::move(picture);
    return hr;
}

HRESULT CreateBlankTexture(IDirect3DDevice9* pdevice, int width, int height, IDirect3DTexture9** pptexture)
{
    *pptexture = NULL;
    width  = std::max(1, width);
    height = std::max(1, height);
    D3DCAPS9 caps;
    HRESULT hr = pdevice->GetDeviceCaps(&caps);
    if (FAILED(hr))
        return hr;
    FitTextureSize(caps, false, width, height);

    IDirect3DTexture9* ptexture = NULL;
    hr = CreateManagedTexture(pdevice, width, height, 1, D3DFMT_A8R8G8B8, &ptexture);
    if (FAILED(hr))
        return hr;
    D3DLOCKED_RECT locked;
    hr = ptexture->LockRect(0, &locked, NULL, 0);
    if (FAILED(hr)) {
        ptexture->Release();
        return hr;
    }
    for (int y = 0; y < height; ++y)
        memset((BYTE*)locked.pBits + (ptrdiff_t)y * locked.Pitch, 0, (size_t)width * 4);
    ptexture->UnlockRect(0);
    *pptexture = ptexture;
    return S_OK;
}

HRESULT CopyPictureToSurface(const Picture& picture, size_t level, IDirect3DSurface9* psurface)
{
    const PictureLevel& size = picture.levels[level];
    D3DSURFACE_DESC desc;
    HRESULT hr = psurface->GetDesc(&desc);
    if (FAILED(hr))
        return hr;
    if (desc.Format != picture.format || desc.Width != (UINT)size.width || desc.Height != (UINT)size.height)
        return D3DERR_INVALIDCALL;

    D3DLOCKED_RECT locked;
    hr = psurface->LockRect(&locked, NULL, 0);
    if (FAILED(hr))
        return hr;
    const BYTE* pdata = picture.GetPixels(level);
    for (int y = 0; y < size.height; ++y)
        memcpy((BYTE*)locked.pBits + (ptrdiff_t)y * locked.Pitch, pdata + (size_t)y * size.pitch, size.pitch);
    return psurface->UnlockRect();
}

HRESULT ResizeSurface(IDirect3DSurface9* psource, bool bBlackIsClear, IDirect3DSurface9* ptarget, Picture* ppicture)
{
    D3DSURFACE_DESC source, target;
    HRESULT hr = psource->GetDesc(&source);
    if (SUCCEEDED(hr))
        hr = ptarget->GetDesc(&target);
    if (FAILED(hr))
        return hr;

    D3DLOCKED_RECT locked;
    hr = psource->LockRect(&locked, NULL, D3DLOCK_READONLY);
    if (FAILED(hr))
        return hr;
    PictureOptions options;
    options.width         = (int)target.Width;
    options.height        = (int)target.Height;
    options.bBlackIsClear = bBlackIsClear;
    const RawPicture raw = { source.Format, (int)source.Width, (int)source.Height, locked.Pitch, (const BYTE*)locked.pBits };
    Picture picture;
    hr = LoadPicture(raw, options, picture);
    psource->UnlockRect();
    if (SUCCEEDED(hr))
        hr = CopyPictureToSurface(picture, 0, ptarget);
    if (SUCCEEDED(hr) && ppicture)
        *ppicture = std::move(picture);
    return hr;
}
