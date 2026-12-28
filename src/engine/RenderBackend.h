#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CLogFile;

//////////////////////////////////////////////////////////////////////////////
//
// The doorway between the game and the graphics card: everything the game asks of one, in our own words. Behind it is
//
//     BackendDX9      Direct3D 9: the code that was in CD3DDevice9, CVRAMManager and CVBIBManager, moved here step by step
//     BackendDX12     DirectX 12, later (src/render12)
//     BackendFake     for tests: only writes down what it was asked
//
// RenderBackend.md lists every place that calls Direct3D 9 today, which entry here takes its place, and when it moves.
//
// This file includes nothing from the game and nothing from DirectX, so that a renderer can be built without either.
//
// The entries come in groups, each a class of its own. BackendDX9 takes on one group at a time, and is a RenderBackend once it has
// them all. Until then, the code of the groups it doesn't have calls Direct3D 9 as before.
//
// The rules:
//   - Main thread only.
//   - Things are drawn in the order they are asked for.
//   - Positions on the screen are Direct3D 9's: the middle of a pixel is a whole number. The game keeps its own half-pixel shifts,
//     and a backend whose pixels have their middle at .5 makes up for the difference.
//   - A setting stays until it is changed. BackendDX9 passes each change on at once, as old screens count on settings that others
//     left behind. A backend that needs all settings with every draw keeps a DrawingState, and draws with the whole of it.
//   - Colors are 0xAARRGGBB unless they are four floats.
//   - What can fail returns false and says why in the log. Its result is then not to be used.
//
//////////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////////
//
// Meshes and one-frame vertices
//
//////////////////////////////////////////////////////////////////////////////

// All the kinds of corner there are, member by member. Colors are 0xAARRGGBB, everything else is a float.
enum class VertexLayout : uint32_t {
    Model,              // x y z, normal x y z, u v
    ModelLit,           // x y z, unused, color, shine color, u v
    Screen,             // x y z 1/w, color, shine color, u v         "Screen" kinds are flattened to screen positions already
    ScreenTextured,     // x y z 1/w, u v
    ScreenColored,      // x y z 1/w, color
    ScreenLetter,       // x y z 1/w, color, u v
    Letter,             // x y z, color, u v

    Count
};

constexpr uint32_t GetVertexSize(VertexLayout layout)
{
    switch (layout) {
        case VertexLayout::Model:           return 32;
        case VertexLayout::ModelLit:        return 32;
        case VertexLayout::Screen:          return 32;
        case VertexLayout::ScreenTextured:  return 24;
        case VertexLayout::ScreenColored:   return 20;
        case VertexLayout::ScreenLetter:    return 28;
        case VertexLayout::Letter:          return 24;
        default:                            return 0;
    }
}

// Corners stored to be drawn again and again. Only the backend that filled it in knows what block and offset mean.
struct MeshVertices {
    VertexLayout    layout = VertexLayout::Model;
    uint32_t        block = 0xFFFFFFFF;
    uint32_t        offset = 0xFFFFFFFF;
    uint32_t        count = 0;
};

// The order to draw corners in: 16-bit numbers that count from the first corner of the MeshVertices they are drawn with
struct MeshIndices {
    uint32_t        block = 0xFFFFFFFF;
    uint32_t        offset = 0xFFFFFFFF;
    uint32_t        count = 0;
};

// A place to write corners that are drawn once. Made once, at the start.
struct FrameSpace {
    VertexLayout    layout = VertexLayout::ScreenTextured;
    uint32_t        block = 0xFFFFFFFF;
};

class MeshBackend {
public:
    virtual ~MeshBackend() {}

    // They copy what they are given. Nothing at all can be stored, and isn't drawn. At most 65,536 corners.
    virtual bool CreateVertices(VertexLayout layout, const void* pvertices, uint32_t count, MeshVertices& result) = 0;
    virtual bool CreateIndices(const uint16_t* pindices, uint32_t count, MeshIndices& result) = 0;

    // The game no longer draws them. BackendDX9 keeps the memory until the end, as the game always has.
    virtual void ReleaseVertices(const MeshVertices& vertices) = 0;
    virtual void ReleaseIndices(const MeshIndices& indices) = 0;

    // count: the most corners that are written at once. Two spaces may share memory.
    virtual bool CreateFrameSpace(VertexLayout layout, uint32_t count, FrameSpace& result) = 0;

    // Room for count corners, to be written before CloseFrameVertices and drawn from corner first on. They are good for this frame
    // only. One space can't be opened twice at the same time.
    virtual bool OpenFrameVertices(const FrameSpace& space, uint32_t count, void*& pvertices, uint32_t& first) = 0;
    virtual void CloseFrameVertices(const FrameSpace& space) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Textures
//
//////////////////////////////////////////////////////////////////////////////

// The game's TEXHANDLE
typedef uint32_t TextureHandle;
const TextureHandle c_noTexture = 0xFFFFFFFF;

enum class TextureFormat : uint32_t {
    Unknown,
    R5G6B5,
    X1R5G5B5,
    A1R5G5B5,
    A4R4G4B4,
    X8R8G8B8,
    A8R8G8B8,
    A8L8,               // brightness, then how solid: the letters
    Letters             // one byte: how solid. Not used yet
};

struct TextureInfo {
    uint32_t        width = 0;              // of the picture
    uint32_t        height = 0;
    uint32_t        storedWidth = 0;        // of the texture, which can be larger
    uint32_t        storedHeight = 0;
    TextureFormat   format = TextureFormat::Unknown;
};

struct TextureOptions {
    bool            bSmallVersions = false; // makes them, and makes them again after each change
    bool            bMemoryOnly = false;    // never drawn with: only read and written
    bool            bKeepCopy = false;      // a copy of the pixels stays in memory, as they will be read
};

struct PixelRect {
    int left, top, right, bottom;           // right and bottom are just outside
};

enum class TextureAccess {
    Read,
    Write,              // everything in the area is written
    ReadWrite
};

class TextureBackend {
public:
    virtual ~TextureBackend() {}

    // Its pixels aren't set.
    virtual bool CreateTexture(uint32_t width, uint32_t height, TextureFormat format, const TextureOptions& options, TextureHandle& result) = 0;
    // A texture that can be drawn on. It is empty again after the screen changed or the card was lost.
    virtual bool CreateTarget(uint32_t width, uint32_t height, TextureHandle& result) = 0;
    virtual void ReleaseTexture(TextureHandle texture) = 0;
    virtual bool GetTextureInfo(TextureHandle texture, TextureInfo& result) = 0;

    // The pixels, to change or read before CloseTexture. pitch: the bytes from one row to the next. No area: all of it.
    // Reading never waits for the card, and is for textures made with bKeepCopy or bMemoryOnly. BackendDX9 can read the others too:
    // Direct3D 9 keeps a copy of each. Not for targets: see ReadTarget.
    virtual bool OpenTexture(TextureHandle texture, TextureAccess access, const PixelRect* parea, void*& ppixels, int& pitch) = 0;
    // Also makes the small versions again
    virtual void CloseTexture(TextureHandle texture) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Targets: what is drawn on
//
//////////////////////////////////////////////////////////////////////////////

struct DrawingArea {
    uint32_t    x = 0, y = 0, width = 0, height = 0;
    float       nearest = 0, farthest = 1;  // depth
};

enum ClearWhat : uint32_t {
    ClearColor = 1,
    ClearDepth = 2
};

struct ReadPicture {
    uint32_t                width = 0;
    uint32_t                height = 0;
    std::vector<uint32_t>   pixels;         // 0xAARRGGBB, row by row from the top left
};

class TargetBackend {
public:
    virtual ~TargetBackend() {}

    // Draw on it until PopTarget, which goes back to the one before. Both set the drawing area to the whole target, and the push
    // clears the target's color to clear black. Neither clears depth.
    virtual bool PushTarget(TextureHandle target) = 0;
    virtual void PopTarget() = 0;

    virtual void SetDrawingArea(const DrawingArea& area) = 0;
    // Nothing is drawn outside it. None: no limit. When the target changes, a cut-off that is on becomes the whole new target.
    virtual void SetCutOff(const PixelRect* parea) = 0;

    // what: of ClearWhat. No area: the whole drawing area
    virtual void Clear(uint32_t what, const PixelRect* parea, uint32_t color, float depth) = 0;
    // Any target, not only the one being drawn on
    virtual void FillTarget(TextureHandle target, const PixelRect& area, uint32_t color) = 0;

    // Waits for the card: only for tests and saved pictures. c_noTexture: the screen, before ShowFrame
    virtual bool ReadTarget(TextureHandle target, ReadPicture& result) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Drawing
//
//////////////////////////////////////////////////////////////////////////////

enum class Shapes : uint32_t { Points, Lines, Triangles, TriangleStrip };

enum class Shading   : uint32_t { Flat, Smooth };
enum class Culling   : uint32_t { None, Clockwise, CounterClockwise };      // the triangles that are left out
enum class Blending  : uint32_t { Off, SourceColor, Add, SourceAlpha, SourceAlphaDone };    // Done: the color is multiplied already
enum class AlphaFrom : uint32_t { Texture, TextureTimesCorner, TextureTimesConstant };
enum class Filter    : uint32_t { None, Nearest, Smooth, Anisotropic };
enum class Edges     : uint32_t { Repeat, Clamp };

enum class DrawSetting : uint32_t {
    DepthTest,          // 0 or 1. Passes if as near or nearer
    DepthWrite,         // 0 or 1
    Shading,
    Culling,
    Blending,
    AlphaFrom,
    DropClearPixels,    // 0 or 1. Alpha below 8 of 255 isn't drawn
    EdgeSmoothing,      // 0 or 1. Only where the target has it
    Lighting,           // 0 or 1. SetLighting says how
    CornerColors,       // 0 or 1. The material's color is that of the corner, if it has one
    Cylinder,           // 1: u goes the short way around, 2: v does, 3: both
    ShrinkFilter,
    GrowFilter,
    SmallVersionFilter,
    TextureEdges,

    Count
};

struct LightColor { float r = 0, g = 0, b = 0, a = 0; };

struct Light {
    bool        bOn = false;
    LightColor  color;
    LightColor  ambient;                    // added wherever it shines from
    float       direction[3] = { 0, 0, 1 };
};

// All the lighting the game does: one color, one light, two opposed lights, or gray
struct Lighting {
    LightColor  materialColor;
    LightColor  materialAmbient;
    uint32_t    ambient = 0;
    uint32_t    constant = 0;               // the color of AlphaFrom::TextureTimesConstant
    Light       lights[2];
};

enum class MatrixUse : uint32_t { World, View, Projection, Count };

// Rows as Direct3D 9 has them: a position is a row, and goes in front
struct DrawMatrix { float m[4][4]; };

// Everything a draw depends on. A backend that needs it all with each draw keeps one of these up to date from the calls it gets.
// It starts as Direct3D 9 does.
struct DrawingState {
    uint32_t        settings[(size_t)DrawSetting::Count];
    TextureHandle   texture = c_noTexture;
    Lighting        lighting;
    DrawMatrix      matrices[(size_t)MatrixUse::Count];
    DrawingArea     area;
    bool            bCutOff = false;
    PixelRect       cutOff = {};

    DrawingState() : settings(), matrices()
    {
        for (DrawMatrix& matrix : matrices) {
            for (int i = 0; i < 4; ++i)
                matrix.m[i][i] = 1;
        }
        Set(DrawSetting::DepthTest, 1);
        Set(DrawSetting::DepthWrite, 1);
        Set(DrawSetting::Shading, Shading::Smooth);
        Set(DrawSetting::Culling, Culling::CounterClockwise);
        Set(DrawSetting::EdgeSmoothing, 1);
        Set(DrawSetting::Lighting, 1);
        Set(DrawSetting::CornerColors, 1);
        Set(DrawSetting::ShrinkFilter, Filter::Nearest);
        Set(DrawSetting::GrowFilter, Filter::Nearest);
    }

    template<class T>
    void Set(DrawSetting setting, T value) { settings[(size_t)setting] = (uint32_t)value; }
    uint32_t Get(DrawSetting setting) const { return settings[(size_t)setting]; }
};

class DrawBackend {
public:
    virtual ~DrawBackend() {}

    virtual void SetSetting(DrawSetting setting, uint32_t value) = 0;
    virtual void SetTexture(TextureHandle texture) = 0;
    virtual void SetLighting(const Lighting& lighting) = 0;
    virtual void SetMatrix(MatrixUse use, const DrawMatrix& matrix) = 0;
    // What is set now, to put it back later. Never asks the card.
    virtual const DrawingState& GetState() const = 0;

    virtual void DrawMesh(Shapes shapes, const MeshVertices& vertices, const MeshIndices& indices) = 0;
    // count: corners, from OpenFrameVertices' first on
    virtual void DrawFrameVertices(Shapes shapes, const FrameSpace& space, uint32_t first, uint32_t count) = 0;
    // Corners from the game's own memory. No indices: in the order they come
    virtual void DrawNow(Shapes shapes, VertexLayout layout, const void* pvertices, uint32_t count, const uint16_t* pindices, uint32_t cindices) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// The screen
//
//////////////////////////////////////////////////////////////////////////////

struct ScreenSettings {
    uint32_t    adapter = 0;                // the card, counted from 0. Only for Start
    uint32_t    width = 0;                  // 0: see Resize
    uint32_t    height = 0;
    bool        bWindowed = true;
    uint32_t    refreshRate = 0;            // only without a window. Resize uses it only if the size changes too
    bool        bVSync = false;
    uint32_t    smoothing = 0;              // samples for each pixel, 0 for none
    uint32_t    largestTexture = 256;
    bool        bSmallVersions = false;
};

struct ScreenMode {
    uint32_t        width = 0, height = 0, refreshRate = 0;
    TextureFormat   format = TextureFormat::Unknown;
};

struct ScreenChoices {
    // Those of 32 bits first, then those of 16, each in the card's order. Only what the game can use: 800 x 600 or more, and a depth
    // buffer that fits
    std::vector<ScreenMode> modes;
    TextureFormat           desktopFormat = TextureFormat::Unknown;     // what the screen shows now
};

enum class CardState {
    Working,
    Lost,               // nothing can be drawn. Ask again later
    Returned,           // call Resize: then everything but targets and one-frame vertices is there again
    Unknown             // another error. Nothing can be drawn, and nothing changed: ask again later
};

// What was drawn, for the frame rate text
struct FrameCounts {
    uint32_t    draws = 0;
    uint32_t    shapes = 0;
    uint32_t    settings = 0;               // changes of each
    uint32_t    textures = 0;
    uint32_t    shaders = 0;
};

class ScreenBackend {
public:
    virtual ~ScreenBackend() {}

    // Both work before Start. adapter: the card, counted from 0

    // What the card can show. False if there is no such card, or nothing it shows is of use. Takes long: it asks about every mode
    virtual bool GetChoices(uint32_t adapter, ScreenChoices& result) = 0;
    // Whether the card can smooth edges with that many samples for each pixel, on a screen of that format. Quick
    virtual bool CanSmooth(uint32_t adapter, TextureFormat format, bool bWindowed, uint32_t samples) = 0;

    // hwnd: a HWND. plog: gets what happens. Without one it goes to DeviceCreation.log
    virtual bool Start(void* hwnd, const ScreenSettings& settings, CLogFile* plog = nullptr) = 0;
    // Lets go of everything, whatever is still in use
    virtual void Stop() = 0;

    // Also changes VSync, edge smoothing and the rest. Targets and one-frame vertices are empty afterwards, also if it fails.
    // Width or height 0: the size last used in that mode, and the card is set up again in any case. Otherwise nothing happens if
    // nothing changed.
    virtual bool Resize(const ScreenSettings& settings) = 0;
    virtual CardState GetCardState() = 0;
    // 256 values each for red, green and blue
    virtual void SetBrightness(const uint16_t* pramp) = 0;

    virtual bool BeginFrame() = 0;
    // False: don't show this frame
    virtual bool EndFrame() = 0;
    virtual void ShowFrame() = 0;

    // After Start: whether it has textures of that format. Otherwise CreateTexture gives another one in its place
    virtual bool HasTextureFormat(TextureFormat format) = 0;
    // For the log: the card, how it is used and the smoothing
    virtual std::string GetCardName() = 0;
    // Since the start, or since the last time with bStartOver
    virtual void GetFrameCounts(FrameCounts& result, bool bStartOver) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// All of it
//
//////////////////////////////////////////////////////////////////////////////

class RenderBackend :
    public ScreenBackend,
    public TextureBackend,
    public TargetBackend,
    public MeshBackend,
    public DrawBackend
{
};
