// Soft edges of the flat F3 fog.
#include "softfog.h"
#include "doctest/doctest.h"
#include <chrono>
#include <random>

namespace
{
    FogPicture Solid(int size, unsigned char alpha)
    {
        return { size, std::vector<unsigned char>(size * size, alpha) };
    }

    FogPicture RandomPicture(int size)
    {
        std::mt19937 random(1423);
        FogPicture picture = Solid(size, 0);
        for (unsigned char& alpha : picture.alpha)
            alpha = random() % 2 ? 255 : 0;
        return picture;
    }

    void CheckSize(const FogPicture& result, const FogPicture& picture)
    {
        REQUIRE(result.size == picture.size);
        REQUIRE(result.alpha.size() == picture.alpha.size());
    }

    void CheckSame(const FogPicture& result, const FogPicture& picture)
    {
        CHECK(result.size == picture.size);
        CHECK(result.alpha == picture.alpha);
    }

    template<class Index>
    FogPicture Rearrange(const FogPicture& picture, Index index)
    {
        FogPicture result = Solid(picture.size, 0);
        for (int y = 0; y < picture.size; ++y)
            for (int x = 0; x < picture.size; ++x)
                result.alpha[index(x, y)] = picture.alpha[y * picture.size + x];
        return result;
    }
}

TEST_SUITE("Soft fog")
{
    TEST_CASE("solid pictures stay solid right into the corners")
    {
        for (int reach : { 1, 2, 3, 5 })
        {
            CAPTURE(reach);
            for (int alpha : { 0, 255 })
            {
                CAPTURE(alpha);
                const FogPicture picture = Solid(41, (unsigned char)alpha);
                CheckSame(SoftenFog(picture, reach), picture);
            }
        }
    }

    TEST_CASE("a straight edge rises smoothly and stays centered")
    {
        constexpr int size = 41;
        constexpr int edge = size / 2;
        FogPicture picture = Solid(size, 0);
        for (int y = 0; y < size; ++y)
            for (int x = edge; x < size; ++x)
                picture.alpha[y * size + x] = 255;

        const FogPicture result = SoftenFog(picture, 3);
        CheckSize(result, picture);
        for (int y = 0; y < size; ++y)
        {
            CAPTURE(y);
            const int first = y * size;
            CHECK(std::abs(result.alpha[first + edge - 1] + result.alpha[first + edge] - 255) <= 2);
            for (int x = 0; x < size; ++x)
            {
                CAPTURE(x);
                const int i = first + x;
                if (x < edge - 3 || x >= edge + 3)
                    CHECK(result.alpha[i] == picture.alpha[i]);
                if (x > 0)
                {
                    const int rise = result.alpha[i] - result.alpha[i - 1];
                    CHECK(rise >= 0);
                    CHECK(rise <= 90);
                }
            }
        }
    }

    TEST_CASE("a quarter turn and both reflections give exactly the same alphas in their new places")
    {
        constexpr int size = 41;
        const FogPicture picture = RandomPicture(size);
        const FogPicture result = SoftenFog(picture);
        CheckSize(result, picture);
        const auto check = [&](auto index) {
            CheckSame(SoftenFog(Rearrange(picture, index)), Rearrange(result, index));
        };
        check([=](int x, int y) { return x * size + (size - 1 - y); });
        check([=](int x, int y) { return y * size + (size - 1 - x); });
        check([=](int x, int y) { return (size - 1 - y) * size + x; });
    }

    TEST_CASE("the diagonal stair stays even between picture points")
    {
        constexpr int size = 61;
        FogPicture picture = Solid(size, 0);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                if (x + y > 60)
                    picture.alpha[y * size + x] = 255;

        const FogPicture result = SoftenFog(picture, 3);
        CheckSize(result, picture);
        for (int sum = 54; sum <= 66; ++sum)
        {
            CAPTURE(sum);
            float low = 255, high = 0;
            for (int x = 3; x < 57; ++x)
            {
                const int y = sum - x;
                if (y <= 3 || y > 57)
                    continue;
                // (x + 0.5, y - 0.5) is on the same line as (x, y).
                const int i = y * size + x;
                const float point = result.alpha[i];
                const float halfway = (point + result.alpha[i + 1] + result.alpha[i - size]
                                       + result.alpha[i - size + 1]) / 4;
                low = std::min(low, std::min(point, halfway));
                high = std::max(high, std::max(point, halfway));
            }
            CHECK(high - low <= 12);
        }
    }

    TEST_CASE("one bright point keeps its light within reach and peaks in the middle")
    {
        constexpr int size = 17;
        constexpr int middle = size / 2;
        constexpr int center = middle * size + middle;
        FogPicture picture = Solid(size, 0);
        picture.alpha[center] = 255;
        const FogPicture result = SoftenFog(picture, 3);
        CheckSize(result, picture);
        int sum = 0;
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const int alpha = result.alpha[y * size + x];
                sum += alpha;
                CHECK(alpha <= result.alpha[center]);
                if (std::abs(x - middle) > 3 || std::abs(y - middle) > 3)
                    CHECK(alpha == 0);
            }
        }
        CHECK(sum >= 230);
        CHECK(sum <= 280);
    }

    TEST_CASE("empty and single point pictures and nonpositive reaches leave the picture alone")
    {
        CheckSame(SoftenFog({}), {});
        const FogPicture single = Solid(1, 137);
        CheckSame(SoftenFog(single), single);
        const FogPicture picture = RandomPicture(41);
        CheckSame(SoftenFog(picture, 0), picture);
        CheckSame(SoftenFog(picture, -1), picture);
    }

    TEST_CASE("100 pictures of 225 by 225 points take less than two seconds")
    {
        const FogPicture picture = RandomPicture(225);
        size_t points = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 100; ++i)
            points += SoftenFog(picture, 3).alpha.size();
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        CHECK(points == 100 * picture.alpha.size());
        CHECK(elapsed.count() < 2.0);
    }
}
