// Flat F3 fog drawn as one picture.
#include "scanpicture.h"
#include "doctest/doctest.h"
#include <random>

namespace
{
    constexpr int cells = 40;
    constexpr int width = cells + 1;
    constexpr float radius = 6000;

    float ReadPicture(const FogPicture& picture, FogSpot spot)
    {
        const int size = picture.size;
        const auto pixel = [size](float pos) {
            return std::max(0.0f, std::min(pos * size - 0.5f, float(size - 1)));
        };
        const float x = pixel(spot.u), y = pixel(spot.v);
        const int left = int(x), right = std::min(left + 1, size - 1);
        const int top = int(y), bottom = std::min(top + 1, size - 1);
        const auto row = [&](int i) {
            return (1 - (x - left)) * picture.alpha[i * size + left] + (x - left) * picture.alpha[i * size + right];
        };
        return ((1 - (y - top)) * row(top) + (y - top) * row(bottom)) / 255.0f;
    }

    template<class Check>
    void CheckScans(Check check)
    {
        std::mt19937 random(1423);
        std::uniform_int_distribution<int> eyeCount(1, 12), rockCount(0, 10);
        std::uniform_real_distribution<float> position(-5000, 5000), height(-600, 600);
        std::uniform_real_distribution<float> range(1000, 4000), rockRadius(100, 900);
        for (int i = 0; i < 60; ++i)
        {
            CAPTURE(i);
            std::vector<RadarEye> eyes(eyeCount(random));
            std::vector<ScanRock> rocks(rockCount(random));
            for (RadarEye& eye : eyes)
            {
                const float angle = position(random) / 1000;
                eye = { position(random), position(random), range(random), std::cos(angle), std::sin(angle), height(random) };
            }
            for (ScanRock& rock : rocks)
                rock = { { position(random), position(random), height(random) }, rockRadius(random) };

            const float zGround = height(random);
            for (bool shadows : { false, true })
            {
                CAPTURE(shadows);
                const ScanLights lights = ReadScanLights(eyes, rocks, radius, zGround, shadows, cells);
                const RadarLightMesh mesh = MakeScanGround(eyes, rocks, radius, zGround, shadows, cells);
                std::vector<float> expected(width * width, 0.0f);
                for (const LightPoint& point : mesh.points)
                {
                    const int x = int(std::round((point.x / radius + 1) * cells / 2));
                    const int y = int(std::round((point.y / radius + 1) * cells / 2));
                    expected[y * width + x] = point.light;
                }
                check(lights, expected);
            }
        }
    }

    void CheckEmpty(const ScanLights& lights)
    {
        CHECK(lights.cells == 0);
        CHECK(lights.lights.empty());
        const FogPicture picture = MakeFogPicture(lights);
        CHECK(picture.size == 0);
        CHECK(picture.alpha.empty());
    }
}

TEST_SUITE("Scan picture")
{
    TEST_CASE("the lights match the mesh exactly and are zero where it leaves out points")
    {
        CheckScans([](const ScanLights& lights, const std::vector<float>& expected) {
            REQUIRE(lights.cells == cells);
            REQUIRE(lights.lights.size() == expected.size());
            for (int i = 0; i < width * width; ++i)
            {
                CAPTURE(i);
                REQUIRE(lights.lights[i] == expected[i]);
            }
        });
    }

    TEST_CASE("the picture rounds lights to bytes and starts at the highest y")
    {
        const FogPicture picture = MakeFogPicture({ 1, { 0, 0.5f, 1, 0 } });
        const std::vector<unsigned char> expected = { 255, 0, 0, 128 };
        CHECK(picture.size == 2);
        CHECK(picture.alpha == expected);
    }

    TEST_CASE("the picture gives the ground light at every grid point")
    {
        CheckScans([](const ScanLights& lights, const std::vector<float>& expected) {
            const FogPicture picture = MakeFogPicture(lights);
            REQUIRE(picture.size == width);
            REQUIRE(picture.alpha.size() == expected.size());
            for (int y = 0; y < width; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    CAPTURE(x);
                    CAPTURE(y);
                    const FogSpot spot = GetFogSpot((2.0f * x / cells - 1) * radius, (2.0f * y / cells - 1) * radius, radius, cells);
                    REQUIRE(std::fabs(ReadPicture(picture, spot) - expected[y * width + x]) <= 1.0f / 255);
                }
            }
        });
    }

    TEST_CASE("the middle of each cell gives the average of its four corners")
    {
        const ScanLights lights = { 2, { 0, 1, 0.5f, 0.2f, 0, 0.8f, 0.4f, 0.1f, 1 } };
        const FogPicture picture = MakeFogPicture(lights);
        REQUIRE(picture.size == 3);
        REQUIRE(picture.alpha.size() == 9);
        for (int y = 0; y < 2; ++y)
        {
            for (int x = 0; x < 2; ++x)
            {
                const float* p = &lights.lights[y * 3 + x];
                const float average = (p[0] + p[1] + p[3] + p[4]) / 4;
                const FogSpot spot = GetFogSpot((x - 0.5f) * radius, (y - 0.5f) * radius, radius, 2);
                CHECK(std::fabs(ReadPicture(picture, spot) - average) <= 1.0f / 255);
            }
        }
    }

    TEST_CASE("the outer grid points are half a pixel from the edges")
    {
        const FogSpot low = GetFogSpot(-6000, -6000, 6000, 224);
        const FogSpot high = GetFogSpot(6000, 6000, 6000, 224);
        const FogSpot middle = GetFogSpot(0, 0, 6000, 224);
        CHECK(low.u == doctest::Approx(0.5 / 225));
        CHECK(low.v == doctest::Approx(224.5 / 225));
        CHECK(high.u == doctest::Approx(224.5 / 225));
        CHECK(high.v == doctest::Approx(0.5 / 225));
        CHECK(middle.u == doctest::Approx(0.5));
        CHECK(middle.v == doctest::Approx(0.5));
    }

    TEST_CASE("no eyes, no ground or a bad cell count gives no lights or picture")
    {
        const std::vector<RadarEye> eyes = { { 0, 0, 1000, 0, 0 } };
        CheckEmpty(ReadScanLights({}, {}, radius, 0));
        CheckEmpty(ReadScanLights(eyes, {}, 0, 0));
        CheckEmpty(ReadScanLights(eyes, {}, radius, 0, true, 0));
        CheckEmpty(ReadScanLights(eyes, {}, radius, 0, true, 255));
    }

    TEST_CASE("the picture ground covers the square at full light")
    {
        const RadarLightMesh mesh = GetFogGround(6000, 16);
        CHECK(mesh.points.size() == 289);
        REQUIRE(mesh.corners.size() == 1536);
        for (const LightPoint& point : mesh.points)
        {
            CHECK(point.light == 1.0f);
            CHECK(std::fabs(point.x) <= radius);
            CHECK(std::fabs(point.y) <= radius);
        }
        for (unsigned short corner : mesh.corners)
            REQUIRE(corner < mesh.points.size());

        double area = 0;
        for (int i = 0; i < 1536; i += 3)
        {
            const LightPoint& a = mesh.points[mesh.corners[i]];
            const LightPoint& b = mesh.points[mesh.corners[i + 1]];
            const LightPoint& c = mesh.points[mesh.corners[i + 2]];
            area += 0.5 * std::fabs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
        }
        const double square = 12000.0 * 12000.0;
        CHECK(std::fabs(area - square) <= square * 0.001);
    }

    TEST_CASE("no parts or no radius gives an empty picture ground")
    {
        for (const RadarLightMesh& mesh : { GetFogGround(6000, 0), GetFogGround(0, 16) })
        {
            CHECK(mesh.points.empty());
            CHECK(mesh.corners.empty());
        }
    }
}
