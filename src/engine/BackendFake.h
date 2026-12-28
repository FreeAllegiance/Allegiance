#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "RenderBackend.h"

//////////////////////////////////////////////////////////////////////////////
//
// A renderer for tests: it draws nothing and only writes down what it was asked, one line for each call. Same calls, same lines:
// there are no addresses, and what a mesh or picture holds is a hash. Textures and one-frame vertices have memory to write to.
//
// It checks the rules of RenderBackend.h as well. A call that breaks one gets a line that starts with "WRONG".
//
//////////////////////////////////////////////////////////////////////////////

class BackendFake : public RenderBackend {
public:
    std::vector<std::string>    calls;
    std::set<std::string>       failures;           // the calls to refuse, by name
    CardState                   cardState = CardState::Working;

    int CountWrong() const;

    bool GetChoices(uint32_t adapter, ScreenChoices& result) override;
    bool CanSmooth(uint32_t adapter, TextureFormat format, bool bWindowed, uint32_t samples) override;      // up to 4
    bool Start(void* hwnd, const ScreenSettings& settings, CLogFile* plog = nullptr) override;
    void Stop() override;
    bool Resize(const ScreenSettings& settings) override;
    CardState GetCardState() override;
    void SetBrightness(const uint16_t* pramp) override;
    bool BeginFrame() override;
    bool EndFrame() override;
    void ShowFrame() override;
    bool HasTextureFormat(TextureFormat format) override;
    std::string GetCardName() override;
    void GetFrameCounts(FrameCounts& result, bool bStartOver) override;      // only the draws and their shapes

    bool CreateTexture(uint32_t width, uint32_t height, TextureFormat format, const TextureOptions& options, TextureHandle& result) override;
    bool CreateTarget(uint32_t width, uint32_t height, TextureHandle& result) override;
    void ReleaseTexture(TextureHandle texture) override;
    bool GetTextureInfo(TextureHandle texture, TextureInfo& result) override;
    bool OpenTexture(TextureHandle texture, TextureAccess access, const PixelRect* parea, void*& ppixels, int& pitch) override;
    void CloseTexture(TextureHandle texture) override;

    bool PushTarget(TextureHandle target) override;
    void PopTarget() override;
    void SetDrawingArea(const DrawingArea& area) override;
    void SetCutOff(const PixelRect* parea) override;
    void Clear(uint32_t what, const PixelRect* parea, uint32_t color, float depth) override;
    void FillTarget(TextureHandle target, const PixelRect& area, uint32_t color) override;
    bool ReadTarget(TextureHandle target, ReadPicture& result) override;

    bool CreateVertices(VertexLayout layout, const void* pvertices, uint32_t count, MeshVertices& result) override;
    bool CreateIndices(const uint16_t* pindices, uint32_t count, MeshIndices& result) override;
    void ReleaseVertices(const MeshVertices& vertices) override;
    void ReleaseIndices(const MeshIndices& indices) override;
    bool CreateFrameSpace(VertexLayout layout, uint32_t count, FrameSpace& result) override;
    bool OpenFrameVertices(const FrameSpace& space, uint32_t count, void*& pvertices, uint32_t& first) override;
    void CloseFrameVertices(const FrameSpace& space) override;

    void SetSetting(DrawSetting setting, uint32_t value) override;
    void SetTexture(TextureHandle texture) override;
    void SetLighting(const Lighting& lighting) override;
    void SetMatrix(MatrixUse use, const DrawMatrix& matrix) override;
    const DrawingState& GetState() const override { return m_state; }
    void DrawMesh(Shapes shapes, const MeshVertices& vertices, const MeshIndices& indices) override;
    void DrawFrameVertices(Shapes shapes, const FrameSpace& space, uint32_t first, uint32_t count) override;
    void DrawNow(Shapes shapes, VertexLayout layout, const void* pvertices, uint32_t count, const uint16_t* pindices, uint32_t cindices) override;

private:
    struct Texture {
        TextureInfo             info;
        bool                    bTarget;
        bool                    bMemoryOnly;
        bool                    bReadable;
        bool                    bOpen;
        std::vector<uint8_t>    pixels;
    };
    struct Space {
        VertexLayout            layout;
        uint32_t                capacity;
        uint32_t                first;          // of what was opened last
        uint32_t                count;
        bool                    bOpen;
        std::vector<uint8_t>    bytes;
    };

    DrawingState                               m_state;
    ScreenSettings                          m_screen;
    bool                                    m_bStarted = false;
    bool                                    m_bInFrame = false;
    FrameCounts                             m_counts;
    std::map<TextureHandle, Texture>        m_textures;
    std::vector<TextureHandle>              m_targets;      // the pushed ones, the innermost last
    std::map<uint32_t, MeshVertices>        m_vertices;     // by block, which is a number of their own here
    std::map<uint32_t, MeshIndices>         m_indices;
    std::vector<Space>                      m_spaces;
    uint32_t                                m_last = 0;     // the last number given to a texture or mesh

    void Write(const std::string& strCall) { calls.push_back(strCall); }
    void Wrong(const std::string& strWhy) { calls.push_back("WRONG: " + strWhy); }
    bool Refuses(const char* szCall);
    void CheckDraw(uint32_t count, Shapes shapes);
    Texture* Find(TextureHandle texture, const char* szCall);
    void UseWholeTarget();
};
