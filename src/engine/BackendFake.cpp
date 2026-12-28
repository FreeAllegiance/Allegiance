#include "BackendFake.h"

#include <algorithm>
#include <cstdio>

namespace {
    // FNV-1a
    std::string Hash(const void* p, size_t size)
    {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ ((const uint8_t*)p)[i]) * 16777619u;
        char sz[12];
        snprintf(sz, sizeof(sz), "#%08x", hash);
        return sz;
    }

    std::string Hex(uint32_t value)
    {
        char sz[12];
        snprintf(sz, sizeof(sz), "0x%08x", value);
        return sz;
    }

    std::string Text(uint32_t value) { return std::to_string(value); }

    std::string Text(float value)
    {
        char sz[32];
        snprintf(sz, sizeof(sz), "%g", value);
        return sz;
    }

    std::string Text(const PixelRect* parea)
    {
        return parea ? "(" + std::to_string(parea->left) + " " + std::to_string(parea->top) + " " + std::to_string(parea->right) + " " + std::to_string(parea->bottom) + ")" : "all";
    }

    std::string Name(TextureHandle texture) { return texture == c_noTexture ? "none" : "texture" + Text(texture); }

    const char* Name(VertexLayout layout)
    {
        static const char* const names[] = { "Model", "ModelLit", "Screen", "ScreenTextured", "ScreenColored", "ScreenLetter", "Letter" };
        return layout < VertexLayout::Count ? names[(size_t)layout] : "?";
    }

    const char* Name(TextureFormat format)
    {
        static const char* const names[] = { "Unknown", "R5G6B5", "X1R5G5B5", "A1R5G5B5", "A4R4G4B4", "X8R8G8B8", "A8R8G8B8", "A8L8", "Letters" };
        return format <= TextureFormat::Letters ? names[(size_t)format] : "?";
    }

    const char* Name(Shapes shapes)
    {
        static const char* const names[] = { "Points", "Lines", "Triangles", "TriangleStrip" };
        return shapes <= Shapes::TriangleStrip ? names[(size_t)shapes] : "?";
    }

    const char* Name(DrawSetting setting)
    {
        static const char* const names[] = {
            "DepthTest", "DepthWrite", "Shading", "Culling", "Blending", "AlphaFrom", "DropClearPixels", "EdgeSmoothing", "Lighting", "CornerColors",
            "Cylinder", "ShrinkFilter", "GrowFilter", "SmallVersionFilter", "TextureEdges"
        };
        static_assert(sizeof(names) / sizeof(*names) == (size_t)DrawSetting::Count, "a name for each");
        return setting < DrawSetting::Count ? names[(size_t)setting] : "?";
    }

    uint32_t GetPixelSize(TextureFormat format)
    {
        return format == TextureFormat::Letters ? 1 : format == TextureFormat::X8R8G8B8 || format == TextureFormat::A8R8G8B8 ? 4 : 2;
    }

    std::string Text(const ScreenSettings& s)
    {
        return Text(s.width) + "x" + Text(s.height) + (s.bWindowed ? " window" : " full " + Text(s.refreshRate) + " Hz") + (s.bVSync ? " vsync" : "") +
            " smoothing " + Text(s.smoothing) + " largest " + Text(s.largestTexture) + (s.bSmallVersions ? " small versions" : "") + (s.adapter ? " adapter " + Text(s.adapter) : "");
    }
}

int BackendFake::CountWrong() const
{
    return (int)std::count_if(calls.begin(), calls.end(), [](const std::string& str) { return str.compare(0, 5, "WRONG") == 0; });
}

bool BackendFake::Refuses(const char* szCall)
{
    if (!failures.count(szCall))
        return false;
    Write("  refused");
    return true;
}

BackendFake::Texture* BackendFake::Find(TextureHandle texture, const char* szCall)
{
    auto it = m_textures.find(texture);
    if (it != m_textures.end())
        return &it->second;
    Wrong(std::string(szCall) + ": there is no " + Name(texture));
    return nullptr;
}

//
// The screen
//

bool BackendFake::GetChoices(uint32_t adapter, ScreenChoices& result)
{
    Write("GetChoices " + Text(adapter));
    result = ScreenChoices();
    if (Refuses("GetChoices"))
        return false;
    ScreenMode mode;
    mode.width = 1920;
    mode.height = 1080;
    mode.refreshRate = 60;
    mode.format = TextureFormat::X8R8G8B8;
    result.modes.push_back(mode);
    result.desktopFormat = TextureFormat::X8R8G8B8;
    return true;
}

bool BackendFake::CanSmooth(uint32_t adapter, TextureFormat format, bool bWindowed, uint32_t samples)
{
    Write("CanSmooth " + Text(adapter) + " " + Name(format) + (bWindowed ? " window " : " full ") + Text(samples));
    return !Refuses("CanSmooth") && samples <= 4;
}

bool BackendFake::Start(void*, const ScreenSettings& settings, CLogFile*)
{
    Write("Start " + Text(settings));
    if (m_bStarted)
        Wrong("Start: it was started already");
    if (Refuses("Start"))
        return false;
    m_bStarted = true;
    m_screen = settings;
    m_state = DrawingState();
    UseWholeTarget();
    return true;
}

void BackendFake::Stop()
{
    Write("Stop");
    m_textures.clear();
    m_targets.clear();
    m_vertices.clear();
    m_indices.clear();
    m_spaces.clear();
    m_bStarted = m_bInFrame = false;
}

bool BackendFake::Resize(const ScreenSettings& settings)
{
    Write("Resize " + Text(settings));
    if (m_bInFrame || !m_targets.empty())
        Wrong("Resize: in the middle of a frame");
    if (Refuses("Resize"))
        return false;
    const ScreenSettings old = m_screen;
    m_screen = settings;
    if (m_screen.width == 0 || m_screen.height == 0) {
        m_screen.width = old.width;
        m_screen.height = old.height;
    }
    cardState = CardState::Working;
    m_state = DrawingState();
    UseWholeTarget();
    return true;
}

CardState BackendFake::GetCardState()
{
    Write("GetCardState");
    return cardState;
}

void BackendFake::SetBrightness(const uint16_t* pramp)
{
    Write("SetBrightness " + Hash(pramp, 3 * 256 * sizeof(*pramp)));
}

bool BackendFake::BeginFrame()
{
    Write("BeginFrame");
    if (m_bInFrame)
        Wrong("BeginFrame: twice");
    if (Refuses("BeginFrame"))
        return false;
    m_bInFrame = true;
    return true;
}

bool BackendFake::EndFrame()
{
    Write("EndFrame");
    if (!m_bInFrame)
        Wrong("EndFrame: without BeginFrame");
    if (!m_targets.empty())
        Wrong("EndFrame: a target is still pushed");
    if (Refuses("EndFrame"))
        return false;
    m_bInFrame = false;
    return true;
}

void BackendFake::ShowFrame()
{
    Write("ShowFrame");
    if (m_bInFrame)
        Wrong("ShowFrame: before EndFrame");
}

bool BackendFake::HasTextureFormat(TextureFormat format)
{
    Write(std::string("HasTextureFormat ") + Name(format));
    return !Refuses("HasTextureFormat");
}

std::string BackendFake::GetCardName()
{
    Write("GetCardName");
    return "Pretend card";
}

void BackendFake::GetFrameCounts(FrameCounts& result, bool bStartOver)
{
    Write(std::string("GetFrameCounts") + (bStartOver ? " and start over" : ""));
    result = m_counts;
    if (bStartOver)
        m_counts = FrameCounts();
}

//
// Textures
//

bool BackendFake::CreateTexture(uint32_t width, uint32_t height, TextureFormat format, const TextureOptions& options, TextureHandle& result)
{
    Write("CreateTexture " + Text(width) + "x" + Text(height) + " " + Name(format) + (options.bSmallVersions ? " small versions" : "") + (options.bMemoryOnly ? " memory only" : "") +
          (options.bKeepCopy ? " keep copy" : ""));
    if (Refuses("CreateTexture"))
        return false;
    Texture texture = {};
    texture.info.width = texture.info.storedWidth = width;
    texture.info.height = texture.info.storedHeight = height;
    texture.info.format = format;
    texture.bMemoryOnly = options.bMemoryOnly;
    texture.bReadable = options.bMemoryOnly || options.bKeepCopy;
    texture.pixels.resize((size_t)width * height * GetPixelSize(format));
    result = ++m_last;
    m_textures[result] = texture;
    Write("  " + Name(result));
    return true;
}

bool BackendFake::CreateTarget(uint32_t width, uint32_t height, TextureHandle& result)
{
    Write("CreateTarget " + Text(width) + "x" + Text(height));
    if (Refuses("CreateTarget"))
        return false;
    Texture texture = {};
    texture.info.width = texture.info.storedWidth = width;
    texture.info.height = texture.info.storedHeight = height;
    texture.info.format = TextureFormat::A8R8G8B8;
    texture.bTarget = true;
    result = ++m_last;
    m_textures[result] = texture;
    Write("  " + Name(result));
    return true;
}

void BackendFake::ReleaseTexture(TextureHandle texture)
{
    Write("ReleaseTexture " + Name(texture));
    if (!Find(texture, "ReleaseTexture"))
        return;
    if (std::find(m_targets.begin(), m_targets.end(), texture) != m_targets.end())
        Wrong("ReleaseTexture: it is being drawn on");
    m_textures.erase(texture);
}

bool BackendFake::GetTextureInfo(TextureHandle texture, TextureInfo& result)
{
    const Texture* ptexture = Find(texture, "GetTextureInfo");
    if (ptexture)
        result = ptexture->info;
    return ptexture != nullptr;
}

bool BackendFake::OpenTexture(TextureHandle texture, TextureAccess access, const PixelRect* parea, void*& ppixels, int& pitch)
{
    static const char* const names[] = { " Read ", " Write ", " ReadWrite " };
    Write("OpenTexture " + Name(texture) + names[(size_t)access] + Text(parea));
    Texture* ptexture = Find(texture, "OpenTexture");
    if (!ptexture)
        return false;
    if (ptexture->bTarget || ptexture->bOpen) {
        Wrong(ptexture->bTarget ? "OpenTexture: it is a target" : "OpenTexture: it is open already");
        return false;
    }
    if (parea && (parea->left < 0 || parea->top < 0 || parea->left >= parea->right || parea->top >= parea->bottom ||
                  parea->right > (int)ptexture->info.width || parea->bottom > (int)ptexture->info.height)) {
        Wrong("OpenTexture: the area isn't in the picture");
        return false;
    }
    if (access == TextureAccess::Read && !ptexture->bReadable) {
        Wrong("OpenTexture: it was made without a copy to read");
        return false;
    }
    if (Refuses("OpenTexture"))
        return false;
    const uint32_t size = GetPixelSize(ptexture->info.format);
    pitch = (int)(ptexture->info.width * size);
    ppixels = ptexture->pixels.data() + (parea ? parea->top * pitch + parea->left * (int)size : 0);
    ptexture->bOpen = true;
    return true;
}

void BackendFake::CloseTexture(TextureHandle texture)
{
    Texture* ptexture = Find(texture, "CloseTexture");
    if (!ptexture)
        return;
    Write("CloseTexture " + Name(texture) + " " + Hash(ptexture->pixels.data(), ptexture->pixels.size()));
    if (!ptexture->bOpen)
        Wrong("CloseTexture: it isn't open");
    ptexture->bOpen = false;
}

//
// Targets
//

void BackendFake::UseWholeTarget()
{
    DrawingArea area;
    area.width = m_targets.empty() ? m_screen.width : m_textures[m_targets.back()].info.width;
    area.height = m_targets.empty() ? m_screen.height : m_textures[m_targets.back()].info.height;
    m_state.area = area;
    const PixelRect whole = { 0, 0, (int)area.width, (int)area.height };
    m_state.cutOff = whole;
}

bool BackendFake::PushTarget(TextureHandle target)
{
    Write("PushTarget " + Name(target));
    const Texture* ptexture = Find(target, "PushTarget");
    if (!ptexture)
        return false;
    if (!ptexture->bTarget) {
        Wrong("PushTarget: it isn't a target");
        return false;
    }
    if (Refuses("PushTarget"))
        return false;
    m_targets.push_back(target);
    UseWholeTarget();
    return true;
}

void BackendFake::PopTarget()
{
    Write("PopTarget");
    if (m_targets.empty()) {
        Wrong("PopTarget: without PushTarget");
        return;
    }
    m_targets.pop_back();
    UseWholeTarget();
}

void BackendFake::SetDrawingArea(const DrawingArea& area)
{
    Write("SetDrawingArea " + Text(area.x) + " " + Text(area.y) + " " + Text(area.width) + "x" + Text(area.height) + " depth " + Text(area.nearest) + " to " + Text(area.farthest));
    m_state.area = area;
}

void BackendFake::SetCutOff(const PixelRect* parea)
{
    Write("SetCutOff " + Text(parea));
    m_state.bCutOff = parea != nullptr;
    if (parea)
        m_state.cutOff = *parea;
}

void BackendFake::Clear(uint32_t what, const PixelRect* parea, uint32_t color, float depth)
{
    Write(std::string("Clear") + (what & ClearColor ? " color " + Hex(color) : "") + (what & ClearDepth ? " depth " + Text(depth) : "") + " " + Text(parea));
}

void BackendFake::FillTarget(TextureHandle target, const PixelRect& area, uint32_t color)
{
    Write("FillTarget " + Name(target) + " " + Text(&area) + " " + Hex(color));
    const Texture* ptexture = Find(target, "FillTarget");
    if (ptexture && !ptexture->bTarget)
        Wrong("FillTarget: it isn't a target");
}

bool BackendFake::ReadTarget(TextureHandle target, ReadPicture& result)
{
    Write("ReadTarget " + Name(target));
    const Texture* ptexture = target == c_noTexture ? nullptr : Find(target, "ReadTarget");
    if (target != c_noTexture && !ptexture || Refuses("ReadTarget"))
        return false;
    result.width = ptexture ? ptexture->info.width : m_screen.width;
    result.height = ptexture ? ptexture->info.height : m_screen.height;
    result.pixels.assign((size_t)result.width * result.height, 0);
    return true;
}

//
// Meshes and one-frame vertices
//

bool BackendFake::CreateVertices(VertexLayout layout, const void* pvertices, uint32_t count, MeshVertices& result)
{
    Write(std::string("CreateVertices ") + Name(layout) + " " + Text(count) + " " + Hash(pvertices, (size_t)count * GetVertexSize(layout)));
    if (count > 65536 || Refuses("CreateVertices"))
        return false;
    MeshVertices vertices;
    vertices.layout = layout;
    vertices.block = ++m_last;
    vertices.offset = 0;
    vertices.count = count;
    m_vertices[vertices.block] = vertices;
    result = vertices;
    Write("  vertices" + Text(vertices.block));
    return true;
}

bool BackendFake::CreateIndices(const uint16_t* pindices, uint32_t count, MeshIndices& result)
{
    Write("CreateIndices " + Text(count) + " " + Hash(pindices, count * sizeof(*pindices)));
    if (Refuses("CreateIndices"))
        return false;
    MeshIndices indices;
    indices.block = ++m_last;
    indices.offset = 0;
    indices.count = count;
    m_indices[indices.block] = indices;
    result = indices;
    Write("  indices" + Text(indices.block));
    return true;
}

void BackendFake::ReleaseVertices(const MeshVertices& vertices)
{
    Write("ReleaseVertices vertices" + Text(vertices.block));
    if (!m_vertices.erase(vertices.block))
        Wrong("ReleaseVertices: there are none");
}

void BackendFake::ReleaseIndices(const MeshIndices& indices)
{
    Write("ReleaseIndices indices" + Text(indices.block));
    if (!m_indices.erase(indices.block))
        Wrong("ReleaseIndices: there are none");
}

bool BackendFake::CreateFrameSpace(VertexLayout layout, uint32_t count, FrameSpace& result)
{
    Write(std::string("CreateFrameSpace ") + Name(layout) + " " + Text(count));
    if (Refuses("CreateFrameSpace"))
        return false;
    Space space = {};
    space.layout = layout;
    space.capacity = count;
    space.bytes.resize((size_t)count * GetVertexSize(layout));
    m_spaces.push_back(space);
    result.layout = layout;
    result.block = (uint32_t)m_spaces.size() - 1;
    Write("  space" + Text(result.block));
    return true;
}

bool BackendFake::OpenFrameVertices(const FrameSpace& handle, uint32_t count, void*& pvertices, uint32_t& first)
{
    Write("OpenFrameVertices space" + Text(handle.block) + " " + Text(count));
    if (handle.block >= m_spaces.size()) {
        Wrong("OpenFrameVertices: there is no such space");
        return false;
    }
    Space& space = m_spaces[handle.block];
    if (space.bOpen || count > space.capacity) {
        Wrong(space.bOpen ? "OpenFrameVertices: it is open already" : "OpenFrameVertices: more than the space was made for");
        return false;
    }
    if (Refuses("OpenFrameVertices"))
        return false;
    const uint32_t next = space.first + space.count;
    space.first = next + count <= space.capacity ? next : 0;
    space.count = count;
    space.bOpen = true;
    pvertices = space.bytes.data() + (size_t)space.first * GetVertexSize(space.layout);
    first = space.first;
    return true;
}

void BackendFake::CloseFrameVertices(const FrameSpace& handle)
{
    if (handle.block >= m_spaces.size() || !m_spaces[handle.block].bOpen) {
        Wrong("CloseFrameVertices: it isn't open");
        return;
    }
    Space& space = m_spaces[handle.block];
    const size_t size = GetVertexSize(space.layout);
    Write("CloseFrameVertices space" + Text(handle.block) + " " + Hash(space.bytes.data() + space.first * size, space.count * size));
    space.bOpen = false;
}

//
// Drawing
//

void BackendFake::SetSetting(DrawSetting setting, uint32_t value)
{
    Write(std::string("SetSetting ") + Name(setting) + " " + Text(value));
    if (setting >= DrawSetting::Count)
        Wrong("SetSetting: there is no such setting");
    else
        m_state.Set(setting, value);
}

void BackendFake::SetTexture(TextureHandle texture)
{
    Write("SetTexture " + Name(texture));
    if (texture != c_noTexture) {
        const Texture* ptexture = Find(texture, "SetTexture");
        if (ptexture && ptexture->bMemoryOnly)
            Wrong("SetTexture: it is only in memory");
    }
    m_state.texture = texture;
}

void BackendFake::SetLighting(const Lighting& lighting)
{
    // The members one by one: the bytes between them can be anything.
    std::vector<float> values;
    const auto add = [&](const LightColor& color) { values.insert(values.end(), { color.r, color.g, color.b, color.a }); };
    add(lighting.materialColor);
    add(lighting.materialAmbient);
    for (const Light& light : lighting.lights) {
        values.push_back(light.bOn ? 1.0f : 0.0f);
        add(light.color);
        add(light.ambient);
        values.insert(values.end(), light.direction, light.direction + 3);
    }
    Write("SetLighting " + Hash(values.data(), values.size() * sizeof(float)) + " ambient " + Hex(lighting.ambient) + " constant " + Hex(lighting.constant));
    m_state.lighting = lighting;
}

void BackendFake::SetMatrix(MatrixUse use, const DrawMatrix& matrix)
{
    static const char* const names[] = { "World", "View", "Projection" };
    Write(std::string("SetMatrix ") + names[(size_t)use] + " " + Hash(&matrix, sizeof(matrix)));
    m_state.matrices[(size_t)use] = matrix;
}

void BackendFake::CheckDraw(uint32_t count, Shapes shapes)
{
    ++m_counts.draws;
    m_counts.shapes += shapes == Shapes::Triangles ? count / 3 : shapes == Shapes::Lines ? count / 2 : shapes == Shapes::TriangleStrip && count > 2 ? count - 2 :
        shapes == Shapes::TriangleStrip ? 0 : count;
    if (!m_bInFrame)
        Wrong("a draw outside BeginFrame and EndFrame");
    if (shapes == Shapes::Triangles && count % 3 != 0 || shapes == Shapes::Lines && count % 2 != 0)
        Wrong("a draw with part of a shape");
    if (m_state.texture != c_noTexture) {
        auto it = m_textures.find(m_state.texture);
        if (it == m_textures.end())
            Wrong("a draw with a texture that is gone");
        else if (it->second.bOpen)
            Wrong("a draw with a texture that is open");
        else if (!m_targets.empty() && m_targets.back() == m_state.texture)
            Wrong("a draw with the texture that is drawn on");
    }
}

void BackendFake::DrawMesh(Shapes shapes, const MeshVertices& vertices, const MeshIndices& indices)
{
    Write(std::string("DrawMesh ") + Name(shapes) + " vertices" + Text(vertices.block) + " indices" + Text(indices.block));
    if (!m_vertices.count(vertices.block) || !m_indices.count(indices.block))
        Wrong("DrawMesh: a part of it is gone");
    CheckDraw(indices.count, shapes);
}

void BackendFake::DrawFrameVertices(Shapes shapes, const FrameSpace& handle, uint32_t first, uint32_t count)
{
    Write(std::string("DrawFrameVertices ") + Name(shapes) + " space" + Text(handle.block) + " " + Text(first) + " " + Text(count));
    if (handle.block >= m_spaces.size())
        Wrong("DrawFrameVertices: there is no such space");
    else if (m_spaces[handle.block].bOpen)
        Wrong("DrawFrameVertices: the space is still open");
    else if ((uint64_t)first + count > m_spaces[handle.block].capacity)
        Wrong("DrawFrameVertices: outside the space");
    CheckDraw(count, shapes);
}

void BackendFake::DrawNow(Shapes shapes, VertexLayout layout, const void* pvertices, uint32_t count, const uint16_t* pindices, uint32_t cindices)
{
    Write(std::string("DrawNow ") + Name(shapes) + " " + Name(layout) + " " + Text(count) + " " + Hash(pvertices, (size_t)count * GetVertexSize(layout)) +
        (pindices ? " by " + Text(cindices) + " " + Hash(pindices, cindices * sizeof(*pindices)) : ""));
    CheckDraw(pindices ? cindices : count, shapes);
}
