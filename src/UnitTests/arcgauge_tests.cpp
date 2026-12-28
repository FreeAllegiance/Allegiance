// Arc gauge: how far each segment of a round gauge is filled, and where the segments are (R5-06).
// The rules are in src/Inc/arcgauge.h and the client calls them to draw the gauges (src/ui/ns_gauge.hpp).
#include "arcgauge.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
  const int c_segmentCounts[] = { 8, 10 };

  // Angles are around 200 degrees, where a float is good to about 0.00002
  doctest::Approx Degrees(float angle)
  {
    return doctest::Approx(angle).epsilon(0.0001);
  }

  // Where a segment begins and ends clockwise, whichever way the gauge fills
  float GetLow(const ArcSegment& arc)
  {
    return std::min(arc.start, arc.start + arc.sweep);
  }

  float GetHigh(const ArcSegment& arc)
  {
    return std::max(arc.start, arc.start + arc.sweep);
  }

  void CheckAllSegments(float fraction, int cSegments, float expected)
  {
    CAPTURE(fraction);
    CAPTURE(cSegments);
    for (int i = 0; i < cSegments; ++i)
    {
      CAPTURE(i);
      CHECK(GetSegmentFill(fraction, i, cSegments) == expected);
    }
  }

  // The segments follow each other in the gauge's direction, with exactly the gap between them, from its start to its end
  void CheckCoversGauge(float start, float sweep, float gap, int cSegments)
  {
    CAPTURE(start);
    CAPTURE(sweep);
    CAPTURE(cSegments);
    const float direction = sweep < 0.0f ? -1.0f : 1.0f;

    float covered = gap * (cSegments - 1);
    for (int i = 0; i < cSegments; ++i)
    {
      CAPTURE(i);
      const ArcSegment arc = GetSegmentArc(start, sweep, gap, i, cSegments);
      CHECK(arc.sweep * direction > 0.0f);
      covered += std::fabs(arc.sweep);

      if (i > 0)
      {
        const ArcSegment previous = GetSegmentArc(start, sweep, gap, i - 1, cSegments);
        const float between = (arc.start - (previous.start + previous.sweep)) * direction;
        CHECK(between > 0.0f); // no overlap
        CHECK(between == Degrees(gap));
      }
    }
    CHECK(covered == Degrees(std::fabs(sweep)));

    const ArcSegment first = GetSegmentArc(start, sweep, gap, 0, cSegments);
    const ArcSegment last = GetSegmentArc(start, sweep, gap, cSegments - 1, cSegments);
    CHECK(first.start == Degrees(start));
    CHECK(last.start + last.sweep == Degrees(start + sweep));
  }
}

TEST_SUITE("Arc gauge")
{
  // GetSegmentFill(fraction, iSegment, cSegments)

  TEST_CASE("0 fills nothing and 1 fills every segment")
  {
    for (int cSegments : c_segmentCounts)
    {
      CheckAllSegments(0.0f, cSegments, 0.0f);
      CheckAllSegments(1.0f, cSegments, 1.0f);
    }
  }

  TEST_CASE("0.5 of 10 segments fills the first 5")
  {
    for (int i = 0; i < 10; ++i)
    {
      CAPTURE(i);
      CHECK(GetSegmentFill(0.5f, i, 10) == (i < 5 ? 1.0f : 0.0f));
    }
  }

  TEST_CASE("0.55 of 10 segments fills 5 and half of the sixth")
  {
    for (int i = 0; i < 10; ++i)
    {
      CAPTURE(i);
      if (i == 5)
        CHECK(GetSegmentFill(0.55f, i, 10) == doctest::Approx(0.5f));
      else
        CHECK(GetSegmentFill(0.55f, i, 10) == (i < 5 ? 1.0f : 0.0f));
    }
  }

  TEST_CASE("each fill is between 0 and 1")
  {
    for (int cSegments : c_segmentCounts)
    {
      for (int percent = -50; percent <= 150; ++percent)
      {
        for (int i = 0; i < cSegments; ++i)
        {
          CAPTURE(cSegments);
          CAPTURE(percent);
          CAPTURE(i);
          const float fill = GetSegmentFill(percent / 100.0f, i, cSegments);
          CHECK(fill >= 0.0f);
          CHECK(fill <= 1.0f);
        }
      }
    }
  }

  TEST_CASE("below 0 is 0 and above 1 is 1")
  {
    const float infinity = std::numeric_limits<float>::infinity();
    for (int cSegments : c_segmentCounts)
    {
      CheckAllSegments(-0.01f, cSegments, 0.0f);
      CheckAllSegments(-5.0f, cSegments, 0.0f);
      CheckAllSegments(-infinity, cSegments, 0.0f);
      CheckAllSegments(1.01f, cSegments, 1.0f);
      CheckAllSegments(5.0f, cSegments, 1.0f);
      CheckAllSegments(infinity, cSegments, 1.0f);
    }
  }

  TEST_CASE("a value that isn't a number is 0")
  {
    for (int cSegments : c_segmentCounts)
      CheckAllSegments(std::numeric_limits<float>::quiet_NaN(), cSegments, 0.0f);
  }

  // GetSegmentArc(start, sweep, gap, iSegment, cSegments). First and last are clockwise here: segment 0 always fills first, and a
  // gauge that fills counterclockwise has it at the clockwise end

  TEST_CASE("a gauge that fills the other way fills the last segments first")
  {
    // the same arc, from 100 to 180 degrees
    for (int cSegments : c_segmentCounts)
    {
      for (int i = 0; i < cSegments; ++i)
      {
        CAPTURE(cSegments);
        CAPTURE(i);
        const ArcSegment backward = GetSegmentArc(180.0f, -80.0f, 2.0f, i, cSegments);
        const ArcSegment forward = GetSegmentArc(100.0f, 80.0f, 2.0f, cSegments - 1 - i, cSegments);
        CHECK(GetLow(backward) == Degrees(GetLow(forward)));
        CHECK(GetHigh(backward) == Degrees(GetHigh(forward)));
        // and inside the segment it also fills from the clockwise end
        CHECK(backward.start == Degrees(GetHigh(forward)));
        CHECK(backward.sweep < 0.0f);
      }
    }
  }

  TEST_CASE("half of a gauge that fills the other way is its last half")
  {
    for (int i = 0; i < 10; ++i)
    {
      CAPTURE(i);
      const ArcSegment arc = GetSegmentArc(180.0f, -80.0f, 2.0f, i, 10);
      if (GetSegmentFill(0.5f, i, 10) > 0.0f)
        CHECK(GetLow(arc) > 140.0f);
      else
        CHECK(GetHigh(arc) < 140.0f);
    }
  }

  TEST_CASE("the segments and gaps together cover exactly the gauge's angle and never overlap")
  {
    for (int cSegments : c_segmentCounts)
    {
      CheckCoversGauge(100.0f, 80.0f, 2.0f, cSegments);
      CheckCoversGauge(180.0f, -80.0f, 2.0f, cSegments);
      // angles of the flying screen's gauges, one of them across 0
      CheckCoversGauge(189.5f, 69.0f, 1.5f, cSegments);
      CheckCoversGauge(53.5f, -107.0f, 1.5f, cSegments);
    }
  }
}

TEST_CASE("Arc gauge: the width of the bars is in percent, and never nothing")
{
  CHECK(GetBarWidth(100) == doctest::Approx(1.0f));
  CHECK(GetBarWidth(75) == doctest::Approx(0.75f));
  CHECK(GetBarWidth(55) == doctest::Approx(0.55f));
  CHECK(GetBarWidth(35) == doctest::Approx(0.35f));
  CHECK(GetBarWidth(0) == doctest::Approx(0.1f));     // from config.json
  CHECK(GetBarWidth(-5) == doctest::Approx(0.1f));
  CHECK(GetBarWidth(900) == doctest::Approx(1.0f));
  CHECK(GetBarWidth(c_barWidthPercent) < 1.0f);       // thinner than on December 24, 2026
}

TEST_CASE("Arc gauge: the box of a segment holds all of it, and no more")
{
  const ArcSegment arcs[] = { { 188, 7 }, { 172, -7 }, { 80, 20 }, { 10, -20 }, { -8, -70 }, { 126, 108 }, { 0, 90 }, { 350, 200 }, { 0, 360 } };
  for (const ArcSegment& arc : arcs)
  {
    CAPTURE(arc.start);
    CAPTURE(arc.sweep);
    const ArcBox box = GetArcBox(300, 200, 90, 100, arc);
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    for (int i = 0; i <= 3600; ++i)
    {
      const float angle = (arc.start + arc.sweep * i / 3600.0f) * 0.01745329252f;
      for (const float radius : { 90.0f, 95.0f, 100.0f })
      {
        left = std::min(left, 300 + radius * std::cos(angle));
        right = std::max(right, 300 + radius * std::cos(angle));
        top = std::min(top, 200 + radius * std::sin(angle));
        bottom = std::max(bottom, 200 + radius * std::sin(angle));
      }
    }
    CHECK(std::fabs(box.left - left) < 0.01f);
    CHECK(std::fabs(box.right - right) < 0.01f);
    CHECK(std::fabs(box.top - top) < 0.01f);
    CHECK(std::fabs(box.bottom - bottom) < 0.01f);
  }
}
