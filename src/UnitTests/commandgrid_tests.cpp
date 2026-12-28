#include "doctest/doctest.h"

#include <commandgrid.h>

TEST_SUITE("Command view grid")
{
    TEST_CASE("The lines are where the old grid has them and stay inside the circle")
    {
        const float radius = 7500.0f;
        const auto lines = GetCommandGrid(radius, 40);
        int cMinor = 0, cMajor = 0, cEdge = 0, cLetter = 0;
        for (const GridLine& line : lines)
        {
            CHECK(std::hypot(line.x1, line.y1) <= radius * 1.001f);
            CHECK(std::hypot(line.x2, line.y2) <= radius * 1.001f);
            switch (line.kind)
            {
                case GridLineKind::Minor:   ++cMinor;   break;
                case GridLineKind::Major:   ++cMajor;   break;
                case GridLineKind::Edge:    ++cEdge;    break;
                case GridLineKind::Letter:  ++cLetter;  break;
            }
        }
        // 39 inside each way, and every fifth of them is a major one
        CHECK(cMajor == 7 * 2);
        CHECK(cMinor == 32 * 2);
        CHECK(cEdge >= 90);
        CHECK(cLetter == 3 + 8 + 7 + 2 + 3);
    }

    TEST_CASE("The circle is closed")
    {
        float sumX = 0.0f, sumY = 0.0f;
        for (const GridLine& line : GetCommandGrid(100.0f, 10))
        {
            if (line.kind != GridLineKind::Edge)
                continue;
            sumX += line.x2 - line.x1;
            sumY += line.y2 - line.y1;
        }
        CHECK(sumX == doctest::Approx(0.0f).epsilon(0.001));
        CHECK(sumY == doctest::Approx(0.0f).epsilon(0.001));
    }

    TEST_CASE("NORTH is in the north and in the middle")
    {
        float left = 1e9f, right = -1e9f;
        for (const GridLine& line : GetCommandGrid(1000.0f, 40))
        {
            if (line.kind != GridLineKind::Letter)
                continue;
            CHECK(line.y1 > 800.0f);
            CHECK(line.y2 > 800.0f);
            left = std::fmin(left, std::fmin(line.x1, line.x2));
            right = std::fmax(right, std::fmax(line.x1, line.x2));
        }
        CHECK(left == doctest::Approx(-right));
    }

    TEST_CASE("A dashed line starts and ends with a dash")
    {
        const auto dashes = GetDashes(100.0f, 7.0f, 5.0f, 500);
        REQUIRE(dashes.size() >= 7);
        CHECK(dashes.front().first == 0.0f);
        CHECK(dashes.back().second == 100.0f);
        for (size_t i = 0; i < dashes.size(); ++i)
        {
            CHECK(dashes[i].first < dashes[i].second);
            if (i > 0)
                CHECK(dashes[i - 1].second < dashes[i].first);
        }
    }

    TEST_CASE("A short line is one dash and a long one never has too many")
    {
        const auto shortOne = GetDashes(3.0f, 7.0f, 5.0f, 500);
        REQUIRE(shortOne.size() == 1);
        CHECK(shortOne[0].second == 3.0f);
        CHECK(GetDashes(1e6f, 1.0f, 1.0f, 500).size() == 500);
        CHECK(GetDashes(0.0f, 7.0f, 5.0f, 500).empty());
        CHECK(GetDashes(100.0f, 0.0f, 5.0f, 500).empty());
        CHECK(GetDashes(100.0f, 7.0f, 0.0f, 500).empty());
    }
}
