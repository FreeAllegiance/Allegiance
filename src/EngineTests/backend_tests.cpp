// The doorway (src/engine/RenderBackend.h) and its pretend renderer. meshcalls_tests.cpp has BackendDX9's calls.
#include <BackendDX9.h>
#include <BackendFake.h>
#include "doctest/doctest.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {
    bool Has(const BackendFake& backend, const std::string& strLine)
    {
        return std::find(backend.calls.begin(), backend.calls.end(), strLine) != backend.calls.end();
    }

    ScreenSettings Screen(uint32_t width, uint32_t height)
    {
        ScreenSettings settings;
        settings.width = width;
        settings.height = height;
        return settings;
    }

    // A frame with some of everything, as the game would ask for it. brightness goes into one corner's color.
    void DrawFrame(RenderBackend& backend, uint32_t brightness)
    {
        REQUIRE(backend.Start(nullptr, Screen(800, 600)));

        const float corners[3][8] = { { 0, 0, 0, 0, 0, 1, 0, 0 }, { 1, 0, 0, 0, 0, 1, 1, 0 }, { 0, 1, 0, 0, 0, 1, 0, 1 } };
        const uint16_t order[3] = { 0, 2, 1 };
        MeshVertices vertices;
        MeshIndices indices;
        REQUIRE(backend.CreateVertices(VertexLayout::Model, corners, 3, vertices));
        REQUIRE(backend.CreateIndices(order, 3, indices));

        TextureHandle picture, screen;
        void* ppixels;
        int pitch;
        REQUIRE(backend.CreateTexture(4, 2, TextureFormat::A8R8G8B8, TextureOptions(), picture));
        REQUIRE(backend.OpenTexture(picture, TextureAccess::Write, nullptr, ppixels, pitch));
        CHECK(pitch == 16);
        memset(ppixels, 0x40, 2 * pitch);
        backend.CloseTexture(picture);
        REQUIRE(backend.CreateTarget(256, 128, screen));

        FrameSpace space;
        REQUIRE(backend.CreateFrameSpace(VertexLayout::ScreenColored, 16, space));

        REQUIRE(backend.BeginFrame());
        backend.Clear(ClearColor | ClearDepth, nullptr, 0xFF000000, 1);
        backend.SetTexture(picture);
        backend.SetSetting(DrawSetting::Blending, (uint32_t)Blending::Add);
        backend.SetMatrix(MatrixUse::World, DrawMatrix());
        backend.DrawMesh(Shapes::Triangles, vertices, indices);

        REQUIRE(backend.PushTarget(screen));
        CHECK(backend.GetState().area.width == 256);
        const PixelRect area = { 1, 2, 30, 40 };
        backend.FillTarget(screen, area, 0);
        void* p;
        uint32_t first;
        REQUIRE(backend.OpenFrameVertices(space, 3, p, first));
        memset(p, 0, 3 * GetVertexSize(space.layout));
        ((uint32_t*)p)[4] = brightness;
        backend.CloseFrameVertices(space);
        backend.DrawFrameVertices(Shapes::Triangles, space, first, 3);
        backend.PopTarget();
        CHECK(backend.GetState().area.width == 800);

        backend.EndFrame();
        backend.ShowFrame();
        backend.ReleaseVertices(vertices);
        backend.ReleaseIndices(indices);
        backend.ReleaseTexture(picture);
        backend.Stop();
    }
}

TEST_SUITE_BEGIN("Renderer doorway");

TEST_CASE("the pretend renderer writes down the same for the same frame, and something else for another")
{
    BackendFake a, b, c;
    DrawFrame(a, 0xFF808080);
    DrawFrame(b, 0xFF808080);
    DrawFrame(c, 0xFF808081);
    CHECK(a.CountWrong() == 0);
    CHECK(a.calls == b.calls);
    REQUIRE(a.calls.size() == c.calls.size());

    std::vector<std::string> different;
    for (size_t i = 0; i < a.calls.size(); ++i) {
        if (a.calls[i] != c.calls[i])
            different.push_back(a.calls[i].substr(0, a.calls[i].find('#')));
    }
    CHECK(different == std::vector<std::string>{ "CloseFrameVertices space0 " });
}

TEST_CASE("the pretend renderer notices when a rule is broken")
{
    BackendFake backend;
    REQUIRE(backend.Start(nullptr, Screen(64, 48)));
    int wrong = 0;
    const auto oneMore = [&] { return backend.CountWrong() == ++wrong; };

    TextureHandle picture, target;
    REQUIRE(backend.CreateTexture(8, 8, TextureFormat::R5G6B5, TextureOptions(), picture));
    REQUIRE(backend.CreateTarget(8, 8, target));
    FrameSpace space;
    REQUIRE(backend.CreateFrameSpace(VertexLayout::Letter, 6, space));
    void* p;
    int pitch;
    uint32_t first;

    backend.DrawFrameVertices(Shapes::Triangles, space, 0, 3);
    CHECK_MESSAGE(oneMore(), "a draw outside the frame");
    REQUIRE(backend.BeginFrame());
    CHECK_FALSE(backend.PushTarget(picture));
    CHECK_MESSAGE(oneMore(), "drawing on a picture");
    CHECK_FALSE(backend.OpenTexture(target, TextureAccess::Read, nullptr, p, pitch));
    CHECK_MESSAGE(oneMore(), "opening a target");
    const PixelRect outside = { 4, 4, 9, 8 };
    CHECK_FALSE(backend.OpenTexture(picture, TextureAccess::Read, &outside, p, pitch));
    CHECK_MESSAGE(oneMore(), "an area outside the picture");
    CHECK_FALSE(backend.OpenFrameVertices(space, 7, p, first));
    CHECK_MESSAGE(oneMore(), "more corners than the space has");
    REQUIRE(backend.OpenFrameVertices(space, 3, p, first));
    backend.DrawFrameVertices(Shapes::Triangles, space, first, 3);
    CHECK_MESSAGE(oneMore(), "a draw from an open space");
    backend.CloseFrameVertices(space);
    backend.DrawFrameVertices(Shapes::Triangles, space, first, 2);
    CHECK_MESSAGE(oneMore(), "two thirds of a triangle");
    REQUIRE(backend.PushTarget(target));
    backend.SetTexture(target);
    backend.DrawFrameVertices(Shapes::Triangles, space, first, 3);
    CHECK_MESSAGE(oneMore(), "a target drawn on itself");
    backend.PopTarget();
    backend.PopTarget();
    CHECK_MESSAGE(oneMore(), "a target too many taken off");
    backend.ReleaseTexture(target);
    backend.DrawFrameVertices(Shapes::Triangles, space, first, 3);
    CHECK_MESSAGE(oneMore(), "a texture that is gone");
    backend.EndFrame();
    CHECK(backend.CountWrong() == wrong);
}

TEST_CASE("the pretend renderer refuses what it is told to")
{
    BackendFake backend;
    backend.failures = { "CreateVertices", "CreateTexture" };
    MeshVertices vertices;
    TextureHandle texture = 77;
    const float corners[8] = {};
    CHECK_FALSE(backend.CreateVertices(VertexLayout::Model, corners, 1, vertices));
    CHECK_FALSE(backend.CreateTexture(4, 4, TextureFormat::R5G6B5, TextureOptions(), texture));
    CHECK(vertices.block == MeshVertices().block);
    CHECK(texture == 77);
    CHECK(backend.CountWrong() == 0);

    REQUIRE(backend.Start(nullptr, Screen(64, 48)));
    backend.failures = { "EndFrame" };
    REQUIRE(backend.BeginFrame());
    CHECK_FALSE(backend.EndFrame());        // the frame isn't over
    backend.failures.clear();
    CHECK(backend.EndFrame());
    CHECK(backend.CountWrong() == 0);
}

TEST_CASE("the pretend renderer counts what is drawn, and has a name")
{
    BackendFake backend;
    DrawFrame(backend, 0xFF808080);
    FrameCounts counts;
    backend.GetFrameCounts(counts, false);
    CHECK((counts.draws == 2 && counts.shapes == 2));
    backend.GetFrameCounts(counts, true);
    CHECK(counts.draws == 2);
    backend.GetFrameCounts(counts, false);
    CHECK((counts.draws == 0 && counts.shapes == 0));
    CHECK(backend.GetCardName() == "Pretend card");
    CHECK(backend.HasTextureFormat(TextureFormat::A1R5G5B5));
    backend.failures.insert("HasTextureFormat");
    CHECK_FALSE(backend.HasTextureFormat(TextureFormat::A1R5G5B5));
}

TEST_CASE("one-frame vertices go behind the last ones, and start over at the end")
{
    BackendFake backend;
    FrameSpace space;
    REQUIRE(backend.CreateFrameSpace(VertexLayout::ScreenLetter, 10, space));
    std::vector<uint32_t> firsts;
    for (uint32_t count : { 4, 4, 4, 6 }) {
        void* p;
        uint32_t first;
        REQUIRE(backend.OpenFrameVertices(space, count, p, first));
        memset(p, 1, count * GetVertexSize(space.layout));
        backend.CloseFrameVertices(space);
        firsts.push_back(first);
    }
    CHECK(firsts == std::vector<uint32_t>{ 0, 4, 0, 4 });
    CHECK(Has(backend, "OpenFrameVertices space0 6"));
}

TEST_CASE("the settings start as Direct3D 9's do")
{
    const DrawingState state;
    CHECK(state.Get(DrawSetting::DepthTest) == 1);
    CHECK(state.Get(DrawSetting::DepthWrite) == 1);
    CHECK(state.Get(DrawSetting::Shading) == (uint32_t)Shading::Smooth);
    CHECK(state.Get(DrawSetting::Culling) == (uint32_t)Culling::CounterClockwise);
    CHECK(state.Get(DrawSetting::Blending) == (uint32_t)Blending::Off);
    CHECK(state.Get(DrawSetting::SmallVersionFilter) == (uint32_t)Filter::None);
    CHECK(state.Get(DrawSetting::DropClearPixels) == 0);
    CHECK(state.texture == c_noTexture);
    CHECK(state.matrices[(size_t)MatrixUse::View].m[2][2] == 1);
    CHECK(state.matrices[(size_t)MatrixUse::View].m[2][1] == 0);
}

TEST_CASE("each layout has a Direct3D 9 name of its own, and its size is that of the members")
{
    for (uint32_t i = 0; i < (uint32_t)VertexLayout::Count; ++i) {
        CAPTURE(i);
        const VertexLayout layout = (VertexLayout)i;
        const DWORD format = BackendDX9::GetVertexFormat(layout);
        VertexLayout found = VertexLayout::Count;
        CHECK(BackendDX9::GetVertexLayout(format, found));
        CHECK(found == layout);

        const DWORD position = format & D3DFVF_POSITION_MASK;
        uint32_t size = position == D3DFVF_XYZRHW ? 16 : position == D3DFVF_XYZ ? 12 : 0;
        size += format & D3DFVF_NORMAL ? 12 : 0;
        size += format & 0x020 ? 4 : 0;         // D3DFVF_RESERVED1, now called PSIZE
        size += format & D3DFVF_DIFFUSE ? 4 : 0;
        size += format & D3DFVF_SPECULAR ? 4 : 0;
        size += 8 * ((format & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT);
        CHECK(GetVertexSize(layout) == size);
    }
    VertexLayout found;
    CHECK_FALSE(BackendDX9::GetVertexLayout(D3DFVF_XYZ, found));
    CHECK_FALSE(BackendDX9::GetVertexLayout(0, found));
}

TEST_SUITE_END();
