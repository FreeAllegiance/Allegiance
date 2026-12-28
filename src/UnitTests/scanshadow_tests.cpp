// Asteroid shadows on the flat F3 map.
#include "scanshadow.h"
#include "doctest/doctest.h"

namespace
{
    const ScanPoint origin = { 0, 0, 0 };
    const RadarEye ship = { 0, 0, 100, -1, 0 };
    const RadarEye ball = { 80, 10, 20, 0, 0 };
    const ScanRock rock = { { 40, 0, 0 }, 20 };

    float LightAt(const RadarLightMesh& mesh, float x)
    {
        for (const LightPoint& point : mesh.points)
            if (std::fabs(point.x - x) <= 0.001f && std::fabs(point.y) <= 0.001f)
                return point.light;
        return 0.0f;
    }

    void CheckEmpty(const RadarLightMesh& mesh)
    {
        CHECK(mesh.points.empty());
        CHECK(mesh.corners.empty());
    }
}

TEST_SUITE("Scan shadows")
{
    TEST_CASE("the shadow starts past the center of the rock")
    {
        const ScanRock behind = { { -40, 0, 0 }, 20 };
        for (float x : { 0.0f, 39.0f, 40.0f, 41.0f, 100.0f })
        {
            CAPTURE(x);
            CHECK(BlocksScan(origin, { x, 0, 0 }, rock) == (x > 40));
            CHECK_FALSE(BlocksScan(origin, { x, 0, 0 }, behind));
        }
    }

    TEST_CASE("a scan must go inside the core to be blocked")
    {
        CHECK(BlocksScan(origin, { 80, 20, 0 }, rock));
        CHECK_FALSE(BlocksScan(origin, { 80, 21, 0 }, rock));
        CHECK(BlocksScan(origin, { 80, 0, 20 }, rock));
        CHECK_FALSE(BlocksScan(origin, { 80, 0, 21 }, rock));
        CHECK_FALSE(BlocksScan(origin, { 80, 0, 0 }, { { 40, 10, 0 }, 20 }));
    }

    TEST_CASE("a rock of zero radius or centered at the eye leaves the scan clear")
    {
        CHECK_FALSE(BlocksScan(origin, { 80, 0, 0 }, { rock.center, 0 }));
        CHECK_FALSE(BlocksScan(origin, { 80, 0, 0 }, { origin, 20 }));
    }

    TEST_CASE("rock equality includes height and radius")
    {
        const ScanRock same = rock;
        const ScanRock higher = { { 40, 0, 1 }, 20 };
        const ScanRock larger = { rock.center, 21 };
        CHECK(rock == same);
        CHECK_FALSE(rock == higher);
        CHECK_FALSE(rock == larger);
    }

    TEST_CASE("scan range includes the limit ahead, behind and below")
    {
        CHECK(ReachesScan(ship, { 100, 0, 0 }));
        CHECK_FALSE(ReachesScan(ship, { 101, 0, 0 }));
        CHECK(ReachesScan(ship, { -25, 0, 0 }));
        CHECK_FALSE(ReachesScan(ship, { -26, 0, 0 }));
        CHECK_FALSE(ReachesScan({ 0, 0, 100, 0, 0, 101 }, origin));
        CHECK(ReachesScan({ 0, 0, 100, 0, 0, 100 }, origin));
    }

    TEST_CASE("either eye can see into the other's shadow")
    {
        const ScanPoint point = { 80, 0, 0 };
        CHECK_FALSE(HasScan({ ship }, { rock }, point));
        CHECK(HasScan({ ship, ball }, { rock }, point));
        CHECK(HasScan({ ball, ship }, { rock }, point));
        CHECK_FALSE(HasScan({}, { rock }, point));
    }

    TEST_CASE("without shadows or rocks the range still applies")
    {
        CHECK(HasScan({ ship }, { rock }, { 80, 0, 0 }, false));
        CHECK_FALSE(HasScan({ ship }, { rock }, { 101, 0, 0 }, false));
        CHECK(HasScan({ ship }, {}, { 80, 0, 0 }));
        CHECK_FALSE(HasScan({ ship }, {}, { 101, 0, 0 }));
    }

    TEST_CASE("a second eye lights the shadow and a duplicate adds no light")
    {
        const RadarLightMesh one = MakeScanGround({ ship }, { rock }, 100, 0, true, 100);
        const RadarLightMesh two = MakeScanGround({ ship, ball }, { rock }, 100, 0, true, 100);
        const RadarLightMesh twice = MakeScanGround({ ship, ship }, { rock }, 100, 0, true, 100);
        CHECK(LightAt(one, 20) > 0.0f);
        CHECK(LightAt(one, 80) == 0.0f);
        CHECK(LightAt(two, 80) > 0.0f);
        CHECK(LightAt(twice, 20) == doctest::Approx(LightAt(one, 20)));
        CHECK(LightAt(twice, 80) == 0.0f);
    }

    TEST_CASE("many eyes and rocks fit on one ground of 224 cells across")
    {
        const std::vector<RadarEye> eyes(100, ship);
        const std::vector<ScanRock> rocks(60, rock);
        CHECK(c_fogCells == 224);
        const RadarLightMesh mesh = MakeScanGround(eyes, rocks, 100, 0);
        CHECK_FALSE(mesh.corners.empty());
        CHECK(mesh.points.size() <= 50625);
        CHECK(mesh.corners.size() <= 301056);
        for (unsigned short corner : mesh.corners)
            CHECK(corner < mesh.points.size());
    }

    TEST_CASE("no eyes, no ground or a bad cell count gives an empty mesh")
    {
        CheckEmpty(MakeScanGround({}, { rock }, 100, 0));
        CheckEmpty(MakeScanGround({ ship }, { rock }, 0, 0));
        CheckEmpty(MakeScanGround({ ship }, { rock }, -100, 0));
        for (int cells : { -1, 0, 255 })
            CheckEmpty(MakeScanGround({ ship }, { rock }, 100, 0, true, cells));
    }
}
