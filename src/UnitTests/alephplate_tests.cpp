// The plate behind the name of an aleph stays in place even behind a miner.
#include "alephplate.h"
#include "doctest/doctest.h"

#include <vector>

namespace
{
  const NameArea c_window = { 0, 0, 800, 500 };
  const PlateSize c_size = { 104, 38, 8, 2, 27 };
}

TEST_SUITE("Aleph plate")
{
  TEST_CASE("an aleph has a plate at radar levels 0 through 3")
  {
    CHECK(c_bAlephPlate);
    CHECK_FALSE(HasAlephPlate(-1, true));
    CHECK(HasAlephPlate(0, true));
    CHECK(HasAlephPlate(1, true));
    CHECK(HasAlephPlate(2, true));
    CHECK(HasAlephPlate(3, true));
    CHECK_FALSE(HasAlephPlate(4, true));
  }

  TEST_CASE("a ship has no plate and the plate can be turned off for an aleph")
  {
    CHECK_FALSE(HasAlephPlate(0, false));
    CHECK_FALSE(HasAlephPlate(3, true, false));
  }

  TEST_CASE("a short name gets the full plate")
  {
    const PlateSize size = GetPlateSize(70, 27, 1);
    CHECK(size.width == doctest::Approx(104));
    CHECK(size.height == doctest::Approx(38));
    CHECK(size.corner == doctest::Approx(8));
    CHECK(size.stroke == doctest::Approx(2));
    CHECK(size.font == doctest::Approx(27));
  }

  TEST_CASE("at half scale the plate and its letters are half as large")
  {
    const PlateSize size = GetPlateSize(30, 12, 0.5f);
    CHECK(size.width == doctest::Approx(52));
    CHECK(size.height == doctest::Approx(19));
    CHECK(size.corner == doctest::Approx(4));
    CHECK(size.stroke == doctest::Approx(1));
    CHECK(size.font == doctest::Approx(13.5f));
  }

  TEST_CASE("the plate grows to fit the text or the scale")
  {
    const PlateSize wide = GetPlateSize(150, 42, 1);
    CHECK(wide.width == doctest::Approx(170));
    CHECK(wide.height == doctest::Approx(52));
    const PlateSize large = GetPlateSize(100, 50, 2);
    CHECK(large.width == doctest::Approx(208));
    CHECK(large.height == doctest::Approx(76));
  }

  TEST_CASE("one other name or a hundred at the same place cannot move the plate")
  {
    for (int count : { 1, 100 })
    {
      CAPTURE(count);
      std::vector<MarkerNameBox> names;
      for (int i = 0; i < count; i++)
        names.push_back({ 500, 158, 600, 185, nameOfOurs, 100.0f + i, size_t(i + 1), 550, 138 });
      MarkerNameArranger arranger;
      arranger.Arrange(names, {}, c_window, { 5, 27, 16, 1.0f, true });

      const NameArea plate = PlacePlate(500, 158, c_size, c_window);
      CHECK(plate.xMin == doctest::Approx(500));
      CHECK(plate.yMin == doctest::Approx(158));
      CHECK(plate.xMax == doctest::Approx(604));
      CHECK(plate.yMax == doctest::Approx(196));
      CHECK(IsOnArea(names.front(), { plate }));
    }
  }

  TEST_CASE("the whole plate stays inside the window at either corner")
  {
    const NameArea upper = PlacePlate(750, 490, c_size, c_window);
    CHECK(upper.xMin == doctest::Approx(696));
    CHECK(upper.yMin == doctest::Approx(462));
    CHECK(upper.xMax == doctest::Approx(KeepBetween(750, c_size.width, c_window.xMin, c_window.xMax) + c_size.width));
    CHECK(upper.yMax == doctest::Approx(KeepBetween(490, c_size.height, c_window.yMin, c_window.yMax) + c_size.height));

    const NameArea lower = PlacePlate(-1, -2, c_size, c_window);
    CHECK(lower.xMin == doctest::Approx(0));
    CHECK(lower.yMin == doctest::Approx(0));
    CHECK(lower.xMax == doctest::Approx(104));
    CHECK(lower.yMax == doctest::Approx(38));
  }

  TEST_CASE("the plate has a dark fill that fades with the name and a light edge")
  {
    CHECK(c_plateFill == 0x0b0608u);
    CHECK(c_plateAlpha == doctest::Approx(0.85f));
    CHECK(c_plateEdge == 0x8fa6f0u);
    CHECK(c_plateAlpha * 0.5f == doctest::Approx(0.425f));
  }
}
