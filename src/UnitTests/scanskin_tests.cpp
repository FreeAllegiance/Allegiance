#include "doctest/doctest.h"
#include "scanskin.h"

namespace {
    RadarEye Ball(float x, float y, float z, float range)
    {
        return { x, y, range, 0.0f, 0.0f, z, 0.0f };
    }

    const RadarEye source = Ball(0, 0, 0, 100);
    const ScanRock rock = { { 40, 0, 0 }, 20 };
    const ScanPoint farTip = { 100, 0, 0 };

    ScanSkin WideTriangle()
    {
        return { { { { 80, -60, 0 }, 0.8f }, { { 80, 60, 0 }, 0.8f }, { { 80, 0, 60 }, 0.8f } }, { 0, 1, 2 } };
    }

    void CheckUnchanged(const ScanSkin& mesh, const ScanSkin& original)
    {
        CHECK(mesh.corners == original.corners);
        REQUIRE(mesh.vertices.size() == original.vertices.size());
        for (size_t i = 0; i < mesh.vertices.size(); ++i)
        {
            const ScanVertex& a = mesh.vertices[i];
            const ScanVertex& b = original.vertices[i];
            CHECK(a.point.x == b.point.x);
            CHECK(a.point.y == b.point.y);
            CHECK(a.point.z == b.point.z);
            CHECK(a.strength == b.strength);
        }
    }

    // Only corners used by the triangles count.
    void CheckLight(const ScanSkin& mesh, ScanPoint point, float strength)
    {
        bool found = false;
        for (unsigned short i : mesh.corners)
        {
            REQUIRE(i < mesh.vertices.size());
            const ScanVertex& v = mesh.vertices[i];
            if (v.point.x == point.x && v.point.y == point.y && v.point.z == point.z)
            {
                found = true;
                CHECK(v.strength == doctest::Approx(strength));
            }
        }
        CHECK(found);
    }
}

TEST_CASE("The rock hides only the far side of the skin behind it")
{
    CHECK(IsSkinBlind(source, { source }, { rock }, farTip));
    CHECK_FALSE(IsSkinBlind(source, { source }, { rock }, { -100, 0, 0 }));
    CHECK_FALSE(IsSkinBlind(source, { source }, { rock }, { 80, 60, 0 }));
}

TEST_CASE("A smaller ball inside the first clears the skin only as far as it reaches")
{
    CHECK_FALSE(IsSkinBlind(source, { source, Ball(90, 0, 0, 10) }, { rock }, farTip));
    CHECK(IsSkinBlind(source, { source, Ball(90, 0, 0, 9) }, { rock }, farTip));
}

TEST_CASE("Two blocked eyes still miss the point, but a rock must be nearer than the point")
{
    CHECK(IsSkinBlind(source, { source, source }, { rock }, farTip));
    CHECK_FALSE(IsSkinBlind(source, { source }, { { { 100, 0, 0 }, 20 } }, farTip));
    CHECK_FALSE(IsSkinBlind(source, { source }, { { { 101, 0, 0 }, 20 } }, farTip));
}

TEST_CASE("A clear skin stays clear just outside range or with shadows off or no rocks")
{
    CHECK_FALSE(IsSkinBlind(source, { source }, { rock }, { -100.01f, 0, 0 }));
    CHECK_FALSE(IsSkinBlind(source, { source }, { rock }, farTip, false));
    CHECK_FALSE(IsSkinBlind(source, { source }, {}, farTip));
}

TEST_CASE("The whole triangle behind the rock goes dark unless shadows are off")
{
    const ScanSkin original = { { { farTip, 0.8f }, { { 99, 1, 0 }, 0.6f }, { { 99, 0, 1 }, 0.4f } }, { 0, 1, 2 } };
    ScanSkin mesh = original;
    ShadeScanSkin(mesh, source, { source }, { rock }, false);
    CheckUnchanged(mesh, original);

    ShadeScanSkin(mesh, source, { source }, { rock });
    for (const ScanVertex& tip : original.vertices)
        CheckLight(mesh, tip.point, 0.0f);
    for (const ScanVertex& v : mesh.vertices)
        CHECK(v.strength == 0.0f);
}

TEST_CASE("A shadow crosses the middle of an edge even when all three tips are clear")
{
    ScanSkin mesh = WideTriangle();
    ShadeScanSkin(mesh, source, { source }, { rock });
    for (const ScanVertex& tip : WideTriangle().vertices)
        CheckLight(mesh, tip.point, tip.strength);
    CheckLight(mesh, { 80, 0, 0 }, 0.0f);
}

TEST_CASE("Shading keeps strengths and triangle indices in bounds and leaves a skin alone without rocks")
{
    ScanSkin mesh = WideTriangle();
    ShadeScanSkin(mesh, source, { source }, {});
    CheckUnchanged(mesh, WideTriangle());

    ShadeScanSkin(mesh, source, { source }, { rock });
    CHECK_FALSE(mesh.corners.empty());
    CHECK(mesh.corners.size() % 3 == 0);
    for (unsigned short i : mesh.corners)
        CHECK(i < mesh.vertices.size());
    for (const ScanVertex& v : mesh.vertices)
    {
        CHECK(v.strength >= 0.0f);
        CHECK(v.strength <= 0.8f);
    }
}

TEST_CASE("Repeated eyes and rocks give the same light and fit in 65535 vertices")
{
    const std::vector<RadarEye> eyes(100, source);
    const std::vector<ScanRock> rocks(60, rock);
    ScanSkin empty;
    ShadeScanSkin(empty, source, eyes, rocks);
    CHECK(empty.vertices.empty());
    CHECK(empty.corners.empty());

    ScanSkin one = WideTriangle(), many = WideTriangle();
    ShadeScanSkin(one, source, { source }, { rock });
    ShadeScanSkin(many, source, eyes, rocks);
    REQUIRE(many.vertices.size() <= 65535);
    CHECK_FALSE(many.corners.empty());
    for (const ScanVertex& v : one.vertices)
        CheckLight(many, v.point, v.strength);
    for (const ScanVertex& v : many.vertices)
        CheckLight(one, v.point, v.strength);
}

TEST_CASE("Looking straight down, a rock hides the origin until its core is tangent")
{
    const RadarEye above = Ball(0, 0, 100, 100);
    CHECK(IsSkinBlind(above, { above }, { { { 0, 0, 60 }, 20 } }, { 0, 0, 0 }));
    CHECK_FALSE(IsSkinBlind(above, { above }, { { { 10, 0, 60 }, 20 } }, { 0, 0, 0 }));
}
