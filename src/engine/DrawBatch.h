#pragma once

#include <cstdint>
#include <vector>

#include <d3d9.h>
#include <tref.h>

#include "enginep.h"
#include "UIVertexDefn.h"

//////////////////////////////////////////////////////////////////////////////
//
// 2D pictures, areas, letters and shapes that wait to be drawn together
//
// One at a time, each of them fills its own bit of a vertex buffer, changes settings, draws and changes them back. A screen of the new
// menus or the Modern flying screen has hundreds, and the processor spent more time on that than on all else in a frame. So they wait
// here with all they depend on, and are drawn in one go: one buffer to fill, and one draw for all that follow each other with the
// same settings. What comes later but touches nothing in between joins an earlier draw. The pixels are the same.
//
// Whatever else uses the device comes after them: CD3DDevice9 and BackendDX9 call Finish() before they draw, change what is in a
// texture, draw on something else, or change a setting that the ones that wait depend on. Draw() leaves every setting as it was, so
// nobody has to know that something waited.
//
// Everything goes through BackendDX9 and CD3DDevice9, as the drawing itself always did.
//
//////////////////////////////////////////////////////////////////////////////

enum class BatchFilter : int32_t {
    Nearest,
    Smooth,
    Letters         // sharp at their own size, smooth when they are larger
};

// All that a corner depends on beside itself. Compared byte by byte, so there are no gaps.
struct BatchState {
    uint32_t    texture;                    // a TextureHandle, c_noTexture for none
    int32_t     blend;                      // BlendMode
    int32_t     wrap;                       // WrapMode
    BatchFilter filter;
    int32_t     bDepthTest;
    int32_t     bDepthWrite;
    int32_t     bSmoothEdges;
    int32_t     x, y, width, height;        // the drawing area
    int32_t     bCutOff;
    int32_t     left, top, right, bottom;   // of the cut-off
};

struct BatchBounds {
    float xMin, yMin, xMax, yMax;

    bool Touches(const BatchBounds& other) const
    {
        // Edges are up to a pixel wide
        return xMin < other.xMax + 1 && other.xMin < xMax + 1 && yMin < other.yMax + 1 && other.yMin < yMax + 1;
    }

    void Add(const BatchBounds& other)
    {
        if (other.xMin < xMin) xMin = other.xMin;
        if (other.yMin < yMin) yMin = other.yMin;
        if (other.xMax > xMax) xMax = other.xMax;
        if (other.yMax > yMax) yMax = other.yMax;
    }
};

typedef UIFONTVERTEX BatchCorner;           // VertexLayout::ScreenLetter

// Corners that were asked for together
struct BatchPart {
    BatchState  state;
    BatchBounds bounds;
    Surface*    psurface;                   // of the texture. Not held
    uint32_t    first;
    uint32_t    count;                      // three for each triangle
    int32_t     next;                       // the next part of the same draw, -1 for none
};

class DrawBatch {
public:
    static DrawBatch& Get();

    // Off, everything is drawn when it is asked for. For the tests that compare the two
    static void SetOn(bool bOn);
    static bool IsOn() { return s_bOn; }

    // A new part looks at this many draws before it for one to join. For the tests: with 0, each part is a draw
    static const int c_cLookBack = 24;
    static void SetLookBack(int cDraws) { s_cLookBack = cDraws; }
    static int GetLookBack() { return s_cLookBack; }

    // Draws what waits. Called before anything else uses the device
    static void Finish()
    {
        if (s_bWaiting)
            Get().Draw();
    }

    // Whether something waits that would look different with another value of a setting. Not for the settings that Draw() sets itself, and
    // those that only count for corners that still have to be moved or lit.
    static bool Needs(D3DRENDERSTATETYPE state)                     { return s_bWaiting && DependsOn(state); }
    static bool Needs(DWORD stage, D3DTEXTURESTAGESTATETYPE type)   { return s_bWaiting && DependsOn(stage, type); }
    static bool Needs(DWORD sampler, D3DSAMPLERSTATETYPE type)      { return s_bWaiting && DependsOn(sampler, type); }

    // Room for that many corners. Good until the next call. Close says how many there really are
    BatchCorner* Open(uint32_t count);
    void Close(const BatchState& state, Surface* psurface, uint32_t count, const BatchBounds& bounds);

    // What waits now, in the order it was asked for. The number of draws tells whether it is still the same.
    uint32_t GetDrawCount() const               { return m_cDrawn; }
    uint32_t GetKeptCount() const               { return m_cKept; }     // drawings that were kept and drawn again
    void     CountKept()                        { ++m_cKept; }
    uint32_t GetPartCount() const               { return m_cParts; }
    uint32_t GetCornerCount() const             { return m_cCorners; }
    const BatchPart& GetPart(uint32_t i) const  { return m_pparts[i]; }
    const BatchCorner* GetCorners() const       { return m_pcorners; }

    // Forgets what waits, without drawing it. For when the device is gone
    void Clear();

private:
    struct Run {                            // what is one draw
        int32_t     firstPart;
        int32_t     lastPart;
        uint32_t    count;
        BatchBounds bounds;
    };

    static bool     s_bWaiting;
    static bool     s_bOn;
    static int      s_cLookBack;

    BatchCorner*    m_pcorners = nullptr;
    uint32_t        m_cCorners = 0;
    uint32_t        m_cCornerRoom = 0;
    BatchPart*      m_pparts = nullptr;
    uint32_t        m_cParts = 0;
    uint32_t        m_cPartRoom = 0;
    Run*            m_pruns = nullptr;
    uint32_t        m_cRuns = 0;
    uint32_t        m_cRunRoom = 0;
    uint32_t        m_cDrawn = 0;
    uint32_t        m_cKept = 0;

    void Draw();
    static bool DependsOn(D3DRENDERSTATETYPE state);
    static bool DependsOn(DWORD stage, D3DTEXTURESTAGESTATETYPE type);
    static bool DependsOn(DWORD sampler, D3DSAMPLERSTATETYPE type);
};

//////////////////////////////////////////////////////////////////////////////
//
// A drawing that is kept to be drawn again: see Image::RenderKept. It holds the corners as they were in the batch.
//
//////////////////////////////////////////////////////////////////////////////

// What the context was set to when it was drawn. With anything else it would look different. No gaps
struct KeptState {
    float       matrix[6];
    float       clip[4];
    int32_t     width, height;              // of the surface
    int32_t     blend, shade, wrap;
    int32_t     bLinearFilter, bDepthTest, bDepthWrite, bSmoothEdges, bYAxisInversion;
    uint32_t    locked;                     // the settings that nothing inside may change
    int32_t     bCutOff;
    int32_t     left, top, right, bottom;
};

// What drawing one at a time leaves the device set to, see ContextImpl::CatchUp
struct LeftBehind {
    bool        bCull = false;              // both sides of a triangle show
    int         filter = 0;                 // of the last picture or text
    bool        bLetterColors = false;
};

class KeptDrawing : public IObject {
public:
    // What an IDrawListener was told
    struct Event {
        enum Kind { String, Image, Fill } kind;
        Rect    rect;
        Rect    rectVisible;
        Color   color;
        ZString str;
    };

    struct HeldSurface {
        TRef<Surface>   psurface;
        uint32_t        texture;
    };

    KeptState                   state;
    std::vector<BatchCorner>    corners;
    std::vector<BatchPart>      parts;
    std::vector<HeldSurface>    surfaces;
    bool                        bListened = false;  // events has all there was to tell
    std::vector<Event>          events;
    LeftBehind                  behind;
    int32_t                     bSmoothEdgesAfter = 1;

    // From what waits in the batch, from these places on
    void Fill(const DrawBatch& batch, uint32_t firstPart, uint32_t firstCorner);
    // False if a texture is another one now
    bool IsGood() const;
    void Draw(DrawBatch& batch) const;
};
