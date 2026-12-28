#pragma once

#include <memory>
#include <vector>

#include <d3d9.h>

#include "CardTimer.h"
#include "RenderBackend.h"

//////////////////////////////////////////////////////////////////////////////
//
// The doorway to Direct3D 9. So far it has the meshes and the one-frame vertices, as they were in CVBIBManager, and the textures, as
// they were in CVRAMManager, what is drawn on and where, and the screen: starting, sizes, frames and a lost card. See RenderBackend.md
// for what still has to move. CD3DDevice9 still holds the device, and passes on what the older code asks.
//
// Meshes share buffers of 65,536 corners or indices (32,768 if the processor transforms the corners). One that needs more has a
// buffer of its own. There are at most 256 buffers, those for one-frame vertices included.
//
// Textures are in Direct3D's managed pool, except targets, and those only in memory. Direct3D brings the managed ones back by itself
// when the card was lost. One made with bKeepCopy has its pixels here as well, always the same as the texture's: whatever changes the
// texture changes them too, and they go when it is released. Memory is short in a 32-bit game, so only what will be read has a copy.
//
//////////////////////////////////////////////////////////////////////////////

class CD3DDeviceModeData;
class CLogFile;
struct Picture;

class BackendDX9 : public ScreenBackend, public MeshBackend, public TextureBackend {
public:
    // Ready to use, also after Shutdown. The first mesh or one-frame space has to come after the device was made: they depend on what
    // the card can do.
    static BackendDX9* Get();

    // Releases the meshes and the one-frame vertices. The textures go one by one, with what uses them.
    void Shutdown();
    // Before a device reset, which takes only what Direct3D can bring back by itself. OpenFrameVertices makes the rest again.
    void ReleaseForReset();

    // The Direct3D 9 name of a layout, for SetFVF
    static DWORD GetVertexFormat(VertexLayout layout);
    static bool GetVertexLayout(DWORD format, VertexLayout& result);

    //
    // For drawing, until that is behind the doorway too: these set where the corners and indices come from.
    //

    HRESULT UseMesh(const MeshVertices& vertices, const MeshIndices& indices);
    HRESULT UseFrameVertices(const FrameSpace& space);

    //
    // MeshBackend
    //

    bool CreateVertices(VertexLayout layout, const void* pvertices, uint32_t count, MeshVertices& result) override;
    bool CreateIndices(const uint16_t* pindices, uint32_t count, MeshIndices& result) override;
    void ReleaseVertices(const MeshVertices& vertices) override;
    void ReleaseIndices(const MeshIndices& indices) override;
    bool CreateFrameSpace(VertexLayout layout, uint32_t count, FrameSpace& result) override;
    bool OpenFrameVertices(const FrameSpace& space, uint32_t count, void*& pvertices, uint32_t& first) override;
    void CloseFrameVertices(const FrameSpace& space) override;

    //
    // TextureBackend. A texture that can't be created in any format stops the game, as it always has.
    //

    bool CreateTexture(uint32_t width, uint32_t height, TextureFormat format, const TextureOptions& options, TextureHandle& result) override;
    bool CreateTarget(uint32_t width, uint32_t height, TextureHandle& result) override;
    void ReleaseTexture(TextureHandle texture) override;
    bool GetTextureInfo(TextureHandle texture, TextureInfo& result) override;
    bool OpenTexture(TextureHandle texture, TextureAccess access, const PixelRect* parea, void*& ppixels, int& pitch) override;
    void CloseTexture(TextureHandle texture) override;

    //
    // Textures for the older code, through CVRAMManager. A surface has a handle before it has a texture. Until then, the next call of
    // ReserveTexture gives the same one again.
    //

    static D3DFORMAT GetD3DFormat(TextureFormat format);
    static TextureFormat GetTextureFormat(D3DFORMAT format);
    // A power of 2 stays as it is, and anything else goes up to the next one.
    static uint32_t GetStoredSide(uint32_t side);

    TextureHandle ReserveTexture();
    int GetTextureCount() const { return m_cTextures; }
    bool HasTexture(TextureHandle texture);
    bool CreateTextureAt(TextureHandle texture, uint32_t width, uint32_t height, D3DFORMAT format, const TextureOptions& options);
    // From the bytes of a picture file. If it can't be loaded, the texture is see-through all over, and the result is the error.
    HRESULT CreatePictureAt(TextureHandle texture, const void* pdata, size_t cb, uint32_t width, uint32_t height, bool bBlackIsClear,
                            const TextureOptions& options);
    bool CreateTargetAt(TextureHandle texture, uint32_t width, uint32_t height);

    // OpenTexture and CloseTexture with the flags and errors of Direct3D. Never from the copy
    HRESULT Lock(TextureHandle texture, const RECT* parea, DWORD flags, D3DLOCKED_RECT& result);
    HRESULT Unlock(TextureHandle texture);

    // The format that was asked for
    D3DFORMAT GetD3DTextureFormat(TextureHandle texture);
    // The texture as Direct3D has it, which can be in another format than the one asked for
    bool GetTextureDesc(TextureHandle texture, D3DSURFACE_DESC& result);
    // Null if there is none
    IDirect3DTexture9* GetD3DTexture(TextureHandle texture);

    // Holds a texture for a picture that comes later, with FillTexture. It stays until the result is released. If ReleaseTexture comes
    // before that, its place is never given to another texture.
    HRESULT HoldTexture(TextureHandle texture, IDirect3DSurface9** ppheld);
    // With a picture of the same size and format. Only the largest version
    HRESULT FillTexture(TextureHandle texture, const Picture& picture);
    // Fills a texture with another one, resized
    HRESULT ResizeTexture(TextureHandle source, bool bBlackIsClear, TextureHandle target);

    //
    // TargetBackend, all but ReadTarget, which comes with the saved pictures
    //

    // False if there is nothing to take off with PopTarget. A target that Direct3D refuses counts as pushed: the drawing goes to the one
    // before.
    bool PushTarget(TextureHandle target);
    // Nothing happens if no target was pushed.
    void PopTarget();
    void SetDrawingArea(const DrawingArea& area);
    void SetCutOff(const PixelRect* parea);
    // False if nothing is cut off
    bool GetCutOff(PixelRect& area) const;

    // For the setting Debug.FrameTimes, see CardTimer.h
    void StartCardTime();
    void StopCardTime();
    void TakeCardTime(double& ms, int& cFrames);

    void Clear(uint32_t what, const PixelRect* parea, uint32_t color, float depth);
    void FillTarget(TextureHandle target, const PixelRect& area, uint32_t color);

    //
    // Targets for the older code
    //

    // PushTarget and PopTarget with the errors of Direct3D
    HRESULT PushD3DTarget(TextureHandle target);
    HRESULT PopD3DTarget();
    // Until GetState moves here
    DrawingArea GetDrawingArea();
    // Before a device reset. RestoreTarget makes a target again, empty, if it needs that.
    void ReleaseTargetsForReset();
    bool RestoreTarget(TextureHandle target);

    //
    // ScreenBackend. In BackendDX9Screen.cpp
    //

    bool GetChoices(uint32_t adapter, ScreenChoices& result) override;
    bool CanSmooth(uint32_t adapter, TextureFormat format, bool bWindowed, uint32_t samples) override;
    // If there can't be a device of any kind, the game says so and stops, as it always has. Size 0 is 800 x 600.
    bool Start(void* hwnd, const ScreenSettings& settings, CLogFile* plog = nullptr) override;
    // Pictures go one by one, with what uses them
    void Stop() override;
    bool Resize(const ScreenSettings& settings) override;
    CardState GetCardState() override;
    void SetBrightness(const uint16_t* pramp) override;
    bool BeginFrame() override;
    bool EndFrame() override;
    void ShowFrame() override;
    bool HasTextureFormat(TextureFormat format) override;
    std::string GetCardName() override;
    void GetFrameCounts(FrameCounts& result, bool bStartOver) override;

    //
    // For PromptUserForVideoSettings, which picks from what GetChoices says. mode: a place in its list of modes
    //

    // Asks every card about every mode. Until EndChoosing, GetChoices answers from that, and log gets what was found.
    void StartChoosing(CLogFile& log);
    void EndChoosing();
    // The sizes to switch between without a window, small to large, each with its highest rate up to the mode's own
    void GetSizes(uint32_t adapter, uint32_t mode, std::vector<ScreenMode>& sizes);
    // Has the formats, the filters and the monitor ready for Start. False: there is no monitor
    bool PrepareStart(const ScreenSettings& settings, uint32_t mode);

    //
    // The screen for the older code, through CD3DDevice9: the same with the errors of Direct3D
    //

    HRESULT CreateD3D9(CLogFile& log);
    // After CreateD3D9
    HRESULT StartD3D(HWND hwnd, const ScreenSettings& settings, CLogFile& log);
    HRESULT ResizeD3D(const ScreenSettings& settings);
    HRESULT TestD3D();
    HRESULT BeginD3DFrame();
    HRESULT EndD3DFrame();
    HRESULT ShowD3DFrame();
    // All of it, to black, and the depth
    HRESULT ClearD3DScreen();
    void CreateTargetDepth();
    void ReleaseUsed();

private:
    enum class Kind { Vertices, Indices, FrameVertices };

    struct Buffer {
        Kind                    kind;
        VertexLayout            layout;             // not for indices
        uint32_t                elementSize;
        uint32_t                size;               // in bytes
        uint32_t                used;               // in bytes. For one-frame vertices: in corners
        bool                    bReleased;          // by ReleaseForReset
        IDirect3DVertexBuffer9* pvertices;
        IDirect3DIndexBuffer9*  pindices;
    };

    static HRESULT MakeFrameBuffer(Buffer& buffer);

    bool                m_bInitialised = false;
    uint32_t            m_sharedElements = 0;
    D3DPOOL             m_pool = D3DPOOL_MANAGED;   // of the meshes
    std::vector<Buffer> m_buffers;

    struct Texture {
        IDirect3DTexture9*  ptexture = nullptr;
        D3DFORMAT           format = D3DFMT_UNKNOWN;
        uint32_t            width = 0;              // asked for
        uint32_t            height = 0;
        uint32_t            storedWidth = 0;
        uint32_t            storedHeight = 0;
        bool                bValid = false;         // the handle is in use
        bool                bTarget = false;
        bool                bReleased = false;      // by ReleaseTargetsForReset
        bool                bSmallVersions = false;

        bool                bLocked = false;        // to write to
        bool                bLockedAll = false;
        RECT                lockedArea = {};
        D3DLOCKED_RECT      locked = {};

        std::vector<BYTE>   copy;                   // of the pixels. Empty: none is kept
        int                 copyPitch = 0;
        int                 copyRow = 0;            // bytes of a row that are pixels
        int                 copyPixelBytes = 0;
        bool                bCopyOpen = false;
    };

    struct Bank {
        uint32_t            cReserved = 0;
        Texture             textures[64];
    };

    std::vector<std::unique_ptr<Bank>> m_banks;
    int                 m_cTextures = 0;

    CD3DDeviceModeData* m_pmodes = nullptr;         // between StartChoosing and EndChoosing
    CLogFile*           m_pchoosingLog = nullptr;

    bool                m_bCutOff = false;
    CardTimer           m_cardTimer;
    PixelRect           m_cutOff = {};

    std::vector<IDirect3DSurface9*> m_targetsBefore;    // what each push has to give back. The first is the screen

    Texture* Find(TextureHandle texture);
    static void StartCopy(Texture& texture, const D3DSURFACE_DESC& desc);
    static void UpdateCopy(Texture& texture);
    static void UpdateCopy(Texture& texture, const Picture& picture);

    HRESULT StartAnyDevice(HWND hwnd, const ScreenSettings& settings, CLogFile& log);
    void StoreLargestTexture(uint32_t size);
    void StartSettings();
    void UpdateDeviceText();

    void Initialise();
    // Null, with the reason in the log, if the mesh has to be refused
    Buffer* GetRoom(Kind kind, VertexLayout layout, uint32_t elementSize, uint32_t count);
    bool Store(Kind kind, VertexLayout layout, uint32_t elementSize, const void* pdata, uint32_t count, uint32_t& block, uint32_t& offset);
};
