// The mouse pointers of the newer screens (src/Inc/pointershapes.h): that each points with its tip, and that each name has its own sign.
#include "pointershapes.h"
#include "doctest/doctest.h"

#include <cmath>
#include <set>
#include <string>

namespace {
    const PointerColors c_colors{ { 1, 1, 1, 1 }, { 1, 0.8f, 0.2f, 1 }, { 1, 0.4f, 0.4f, 1 }, { 0, 0, 0, 1 } };

    // all in cursor.mdl except "default"
    const char* const c_names[] = { "drop", "drag", "select", "illegal", "attack", "capture", "defend", "pickup", "goto", "repair", "join", "mine", "build", "wait" };
}

TEST_SUITE("Mouse pointers")
{
    TEST_CASE("The tip is at the point, and the rest is below and to the right")
    {
        float left = 0.0f, top = 0.0f;
        const AimShape shape = GetPointerShape("default", c_colors);
        for (const ShapePoint& point : shape.GetPoints())
        {
            left = std::fmin(left, point.x);
            top = std::fmax(top, point.y);
        }
        // only the dark edge is on the other side
        CHECK(left >= -2.0f);
        CHECK(top <= 2.0f);
    }

    TEST_CASE("Every other pointer is the arrow with a sign")
    {
        const size_t cArrow = GetPointerShape("default", c_colors).GetPoints().size();
        CHECK(cArrow > 0);
        for (const char* szName : c_names)
        {
            CAPTURE(szName);
            CHECK(GetPointerShape(szName, c_colors).GetPoints().size() > cArrow);
            CHECK(!(GetPointerSign(szName).strokes.empty() && GetPointerSign(szName).rings.empty()));
        }
        // a name that isn't known is still a pointer
        CHECK(GetPointerShape("something", c_colors).GetPoints().size() == cArrow);
    }

    TEST_CASE("The arrow is as high as the old picture, which has 16 pixels")
    {
        float low = 0.0f, high = 0.0f;
        const AimShape shape = GetPointerShape("default", c_colors);
        for (const ShapePoint& point : shape.GetPoints())
        {
            low = std::fmin(low, point.y);
            high = std::fmax(high, point.y);
        }
        // the edges fade out over one pixel more
        CHECK(high - low >= 15.5f);
        CHECK(high - low <= 17.5f);
    }

    TEST_CASE("No sign is larger than the old pictures, and none lies over the arrow's tip")
    {
        const size_t cArrow = GetPointerShape("default", c_colors).GetPoints().size();
        for (const char* szName : c_names)
        {
            CAPTURE(szName);
            float left = 100.0f, right = -100.0f, low = 100.0f, high = -100.0f;
            const AimShape shape = GetPointerShape(szName, c_colors);
            for (size_t i = cArrow; i < shape.GetPoints().size(); ++i)
            {
                const ShapePoint& point = shape.GetPoints()[i];
                left = std::fmin(left, point.x);
                right = std::fmax(right, point.x);
                low = std::fmin(low, point.y);
                high = std::fmax(high, point.y);
            }
            CHECK(right - left <= 18.0f);
            CHECK(high - low <= 18.0f);
            CHECK(left > 7.0f);
            CHECK(high < -7.0f);
        }
    }
}
