// Helium Run's DirectX 12 renderer, on its own: it includes nothing from the game, and the game doesn't use it yet.
// For now it draws only offscreen, on WARP, Microsoft's software graphics card: no window, and never a real card.
// See README.md in this folder.
#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

struct ID3D12Device;

namespace render12 {

// Every failure is thrown as this. The text holds the DirectX error number and what the debug layer said.
class Error : public std::runtime_error
{
public:
    explicit Error(const std::string& what) : std::runtime_error(what) {}
};

// Pixels are 0xAARRGGBB, row by row from the top left: the game's own order.
struct Picture
{
    int                   width = 0;
    int                   height = 0;
    std::vector<uint32_t> pixels;

    uint32_t At(int x, int y) const { return pixels[(size_t)y * width + x]; }
};

// A corner already flattened to the screen, laid out as the game's own
struct FlatVertex
{
    float    x, y;      // pixels
    float    z;         // 0 to 1
    float    rhw;       // 1/w; 1 for anything without perspective
    uint32_t color;     // 0xAARRGGBB
    float    u, v;
};

enum class Fill
{
    Color,          // the corner colors
    Nearest,        // texture x color, nearest texel
    Smooth,         // texture x color, blended between texels
    Letters         // the color, as solid as the letter sheet says
};

enum class Blend
{
    None,
    SourceAlpha
};

// The game's screen positions are made for DirectX 9, where the middle of a pixel is a whole number. In DirectX 12 it is at .5.
enum class Placement
{
    Shifted,        // moves the shape half a pixel. Right for everything but letters
    WholePixels     // leaves the shape's edges between pixels, where edge smoothing has nothing to blend, and moves the texture back
                    // half a texel instead. For letters: one texel to a pixel, placed on whole pixels
};

struct Texture { int index = -1; };
struct Target  { int index = -1; };

struct DrawSettings
{
    Fill      fill = Fill::Color;
    Blend     blend = Blend::None;
    Placement placement = Placement::Shifted;
    Texture   texture;
};

struct DebugMessage
{
    bool        error;      // an error or corruption; otherwise a warning
    std::string text;
};

struct Options
{
    // Full path of the d3d10warp.dll to use. It must load, or Create throws. Empty: the one in Windows.
    std::wstring warpPath;
    // Microsoft's checker of DirectX 12 use. Windows has it only with the optional "Graphics Tools"; see DebugLayerOn.
    // Not in 32-bit: the 32-bit one of Windows 11 24H2 crashes the program as soon as any texture is created (README.md).
    bool debugLayer = false;
    // Get each texture's and buffer's memory straight from Windows, without AMD's allocator. For finding out whether the allocator
    // is to blame for something.
    bool plainMemory = false;
};

class Renderer
{
public:
    static std::unique_ptr<Renderer> Create(const Options& options);
    virtual ~Renderer() {}

    virtual Texture CreateTexture(int width, int height, const uint32_t* pixels) = 0;
    virtual Texture CreateLetterSheet(int width, int height, const uint8_t* solidness) = 0;
    // samples: 1 for no edge smoothing, or 4. The target starts filled with background, and Clear fills it again.
    virtual Target  CreateTarget(int width, int height, int samples, uint32_t background) = 0;

    // Recorded in order; nothing is drawn until EndFrame or Read
    virtual void Clear(Target target) = 0;
    virtual void Draw(Target target, const DrawSettings& settings, const std::vector<FlatVertex>& triangles) = 0;

    // Sends what was recorded and waits until it is drawn
    virtual void EndFrame() = 0;
    // The target's picture, with its edges smoothed if it has more than one sample
    virtual Picture Read(Target target) = 0;

    // Finishes the frame and lets go of every texture and target; none made before may be used again. Returns how many pieces of
    // graphics memory are still held afterwards: anything but 0 is a leak.
    virtual unsigned ReleaseAll() = 0;

    virtual bool         DebugLayerOn() const = 0;
    // The warnings and errors since the last call. Always empty when the debug layer is off.
    virtual std::vector<DebugMessage> TakeDebugMessages() = 0;

    virtual std::string  CardName() const = 0;
    virtual bool         IsSoftware() const = 0;
    // The d3d10warp.dll in use
    virtual std::wstring WarpPath() const = 0;
    virtual ID3D12Device* Device() const = 0;
};

}
