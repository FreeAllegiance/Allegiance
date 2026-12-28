// What the command view shows of what a team knows: marks with their age, the light of its radar, and the line of a sector without any.
// The rules are in src/Inc/sectormarks.h, and src/WinTrek/sectorsight.cpp calls them.
#include "sectormarks.h"
#include "markernames.h"
#include "doctest/doctest.h"

namespace
{
    SectorSightFacts Dark()
    {
        SectorSightFacts facts;
        facts.bSetting = facts.bKnown = facts.bShows = facts.bVisited = true;
        return facts;
    }

    float GetLargestLight(const RadarLightMesh& mesh)
    {
        float light = 0.0f;
        for (const LightPoint& point : mesh.points)
            light = std::max(light, point.light);
        return light;
    }

    struct Rgb { float red, green, blue; };

    // What the eye gets of a color with this alpha over another one
    Rgb Over(const Rgb& color, float alpha, const Rgb& behind)
    {
        return { color.red * alpha + behind.red * (1.0f - alpha), color.green * alpha + behind.green * (1.0f - alpha),
                 color.blue * alpha + behind.blue * (1.0f - alpha) };
    }

    float GetLuminance(const Rgb& color)
    {
        const auto linear = [](float part) { return part <= 0.04045f ? part / 12.92f : std::pow((part + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * linear(color.red) + 0.7152f * linear(color.green) + 0.0722f * linear(color.blue);
    }

    // From 1 for the same to 21 for white on black. Text needs 4.5, a sign 3 (WCAG 2).
    float GetContrast(const Rgb& a, const Rgb& b)
    {
        const float lightA = GetLuminance(a), lightB = GetLuminance(b);
        return (std::max(lightA, lightB) + 0.05f) / (std::min(lightA, lightB) + 0.05f);
    }

    const Rgb c_black = { 0.0f, 0.0f, 0.0f }, c_white = { 1.0f, 1.0f, 1.0f };
    const Rgb c_nebula = { 155 / 255.0f, 107 / 255.0f, 64 / 255.0f };   // the brightest behind the command view in the pictures of December 26, 2026

    // Black, that nebula and the worst there can be, behind the dark edge
    const Rgb c_behind[] = { Over(c_black, c_nameEdgeAlpha, c_black), Over(c_black, c_nameEdgeAlpha, c_nebula), Over(c_black, c_nameEdgeAlpha, c_white) };
}

TEST_SUITE("Other sectors: what the screen shows")
{
    TEST_CASE("how old a mark is, in words")
    {
        CHECK(GetMarkAgeText(-1.0f) == std::string("0 s ago"));
        CHECK(GetMarkAgeText(12.9f) == std::string("12 s ago"));
        CHECK(GetMarkAgeText(59.9f) == std::string("59 s ago"));
        CHECK(GetMarkAgeText(60.0f) == std::string("1 min ago"));
        CHECK(GetMarkAgeText(3599.0f) == std::string("59 min ago"));
        CHECK(GetMarkAgeText(3900.0f) == std::string("1 h 5 min ago"));
    }

    TEST_CASE("the age of a mark can be read on every sky")
    {
        const Rgb age = { c_markAgeGray, c_markAgeGray, c_markAgeGray };
        for (const Rgb& behind : c_behind)
            CHECK((GetContrast(age, behind) >= 4.5f));
    }

    TEST_CASE("a mark's sign and ring are as strong as a ship's")
    {
        // the two teams of a usual match (missionigc.cpp), and an enemy with "Friend and enemy" (radarimage.cpp)
        const Rgb colors[] = { { 188 / 255.0f, 160 / 255.0f, 0.0f }, { 0.0f, 138 / 255.0f, 217 / 255.0f }, { 1.0f, 125 / 255.0f, 140 / 255.0f } };
        for (const Rgb& color : colors)
        {
            CHECK((GetContrast(Over(color, c_markStrength, c_behind[0]), c_behind[0]) >= 4.5f));
            CHECK((GetContrast(Over(color, c_markStrength, c_behind[1]), c_behind[1]) >= 4.5f));
            CHECK((GetContrast(Over(color, c_markStrength, c_behind[2]), c_behind[2]) >= 3.0f));
        }
    }

    TEST_CASE("what a sector without our radar says")
    {
        SectorSightFacts facts = Dark();
        CHECK(GetNoRadarLine(facts) == std::string("No radar here. You see what your team has found before."));
        CHECK_FALSE(HasQuestionMark(facts));
        facts.bVisited = false;
        CHECK(GetNoRadarLine(facts) == std::string("Nobody has been here yet"));
        CHECK((HasQuestionMark(facts)));
        facts.bRadar = true;
        CHECK(GetNoRadarLine(facts) == std::string());
        CHECK_FALSE(HasQuestionMark(facts));
    }

    TEST_CASE("it says nothing where that would be wrong")
    {
        SectorSightFacts facts = Dark();
        facts.bOurs = true;     // the server's word can be a moment late when we get there
        CHECK(GetNoRadarLine(facts) == std::string());
        facts = Dark();
        facts.bShows = false;
        CHECK(GetNoRadarLine(facts) == std::string());
        facts = Dark();
        facts.bKnown = facts.bVisited = false;  // a match that just started
        CHECK(GetNoRadarLine(facts) == std::string());
        CHECK_FALSE(HasQuestionMark(facts));
        facts = Dark();
        facts.bSetting = facts.bVisited = false;
        CHECK(GetNoRadarLine(facts) == std::string());
        CHECK_FALSE(HasQuestionMark(facts));
    }

    TEST_CASE("the light around a probe")
    {
        const std::vector<RadarEye> eyes = { { 1000.0f, 0.0f, 2000.0f, 0.0f, 0.0f } };
        CHECK(GetRadarLight(eyes, 1000.0f, 0.0f) == doctest::Approx(1.0f));
        CHECK(GetRadarLight(eyes, 1000.0f, 1500.0f) == doctest::Approx(1.0f));
        CHECK(GetRadarLight(eyes, 1000.0f, 2000.0f) == doctest::Approx(0.0f));
        CHECK(GetRadarLight(eyes, -1500.0f, 0.0f) == doctest::Approx(0.0f));
        const float edge = GetRadarLight(eyes, 1000.0f, 1800.0f);
        CHECK((edge > 0.0f && edge < 1.0f));
    }

    TEST_CASE("a ship sees a quarter as far behind itself")
    {
        const std::vector<RadarEye> eyes = { { 0.0f, 0.0f, 4000.0f, 1.0f, 0.0f } };    // it flies to the left
        CHECK((GetRadarLight(eyes, -3000.0f, 0.0f) > 0.9f));
        CHECK((GetRadarLight(eyes, 0.0f, 3000.0f) > 0.9f));
        CHECK((GetRadarLight(eyes, 900.0f, 0.0f) > 0.0f));
        CHECK(GetRadarLight(eyes, 1000.0f, 0.0f) == doctest::Approx(0.0f));
    }

    TEST_CASE("the lit ground")
    {
        CHECK((MakeRadarLight({}, 7500.0f, 50).corners.empty()));

        const RadarLightMesh one = MakeRadarLight({ { 0.0f, 0.0f, 2000.0f, 0.0f, 0.0f } }, 7500.0f, 50);
        CHECK_FALSE(one.corners.empty());
        CHECK(one.corners.size() % 3 == 0);
        for (const unsigned short corner : one.corners)
            CHECK((corner < one.points.size()));
        for (const LightPoint& point : one.points)
            CHECK((point.x * point.x + point.y * point.y < 2800.0f * 2800.0f));

        // not brighter where two overlap, and nothing outside the round ground
        const RadarLightMesh two = MakeRadarLight({ { 0.0f, 0.0f, 20000.0f, 0.0f, 0.0f }, { 500.0f, 0.0f, 20000.0f, 0.0f, 0.0f } }, 7500.0f, 50);
        CHECK(GetLargestLight(two) == doctest::Approx(1.0f));
        for (const LightPoint& point : two.points)
            CHECK((point.light == 0.0f || point.x * point.x + point.y * point.y < 7500.0f * 7500.0f));
        CHECK((two.points.size() <= 2601));
    }
}
