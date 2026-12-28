// Numbers on the doors in the hangar (item 12).
#include "doormarks.h"
#include "doctest/doctest.h"
#include <cmath>

TEST_SUITE("Hangar door marks")
{
  TEST_CASE("the middle of the image is the middle of the window")
  {
    DoorMark mark = PlaceDoorMark(true, 0, 0, 800, 600, 10, 50, 40, 700, 520);
    CHECK(mark.show);
    CHECK(mark.x == 400);
    CHECK(mark.y == 300);
  }

  TEST_CASE("right adds to x and up takes away from y")
  {
    DoorMark mark = PlaceDoorMark(true, 35, 20, 800, 600, 10, 50, 40, 700, 520);
    CHECK(mark.show);
    CHECK(mark.x == 435);
    CHECK(mark.y == 280);
  }

  TEST_CASE("a door behind the camera or with the switch off has no mark")
  {
    CHECK_FALSE(PlaceDoorMark(false, 0, 0, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK_FALSE(PlaceDoorMark(true, 0, 0, 800, 600, 10, 50, 40, 700, 520, false).show);
  }

  TEST_CASE("the whole circle must fit at each edge")
  {
    CHECK(PlaceDoorMark(true, -340, 0, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK_FALSE(PlaceDoorMark(true, -341, 0, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK(PlaceDoorMark(true, 290, 0, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK_FALSE(PlaceDoorMark(true, 291, 0, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK(PlaceDoorMark(true, 0, 250, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK_FALSE(PlaceDoorMark(true, 0, 251, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK(PlaceDoorMark(true, 0, -210, 800, 600, 10, 50, 40, 700, 520).show);
    CHECK_FALSE(PlaceDoorMark(true, 0, -211, 800, 600, 10, 50, 40, 700, 520).show);
  }

  TEST_CASE("an empty rectangle shows nothing")
  {
    CHECK_FALSE(PlaceDoorMark(true, 0, 0, 800, 600, 10, 400, 300, 400, 300).show);
  }

  TEST_CASE("overlapping marks move equally along the line until they touch")
  {
    std::vector<DoorMark> marks = {{true, 100, 100}, {true, 106, 108}};
    SpreadDoorMarks(marks, 10);
    REQUIRE(marks.size() == 2);
    CHECK(marks[0].show);
    CHECK(marks[1].show);
    CHECK(marks[0].x == doctest::Approx(97));
    CHECK(marks[0].y == doctest::Approx(96));
    CHECK(marks[1].x == doctest::Approx(109));
    CHECK(marks[1].y == doctest::Approx(112));
  }

  TEST_CASE("marks that just touch or are far apart stay put")
  {
    for (float x : {120.f, 500.f})
    {
      CAPTURE(x);
      std::vector<DoorMark> marks = {{true, 100, 80}, {true, x, 80}};
      SpreadDoorMarks(marks, 10);
      REQUIRE(marks.size() == 2);
      CHECK(marks[0].show);
      CHECK(marks[1].show);
      CHECK(marks[0].x == 100);
      CHECK(marks[0].y == 80);
      CHECK(marks[1].x == x);
      CHECK(marks[1].y == 80);
    }
  }

  TEST_CASE("at the same spot the lower number goes left")
  {
    std::vector<DoorMark> marks = {{true, 100, 80}, {true, 100, 80}};
    SpreadDoorMarks(marks, 10);
    REQUIRE(marks.size() == 2);
    CHECK(marks[0].show);
    CHECK(marks[1].show);
    CHECK(marks[0].x == 90);
    CHECK(marks[1].x == 110);
    for (const DoorMark& mark : marks)
    {
      CHECK(std::isfinite(mark.x));
      CHECK(std::isfinite(mark.y));
      CHECK(mark.y == 80);
    }
  }

  TEST_CASE("a hidden mark and a shown mark leave each other alone")
  {
    std::vector<DoorMark> marks = {{false, 100, 80}, {true, 105, 80}};
    SpreadDoorMarks(marks, 10);
    REQUIRE(marks.size() == 2);
    CHECK_FALSE(marks[0].show);
    CHECK(marks[1].show);
    CHECK(marks[0].x == 100);
    CHECK(marks[0].y == 80);
    CHECK(marks[1].x == 105);
    CHECK(marks[1].y == 80);
  }

  TEST_CASE("six crowded marks in a row spread the same way each time")
  {
    std::vector<DoorMark> marks;
    for (int i = 0; i < 6; ++i)
      marks.push_back({true, 100.f + 18 * i, 80});
    auto again = marks;
    SpreadDoorMarks(marks, 10);
    SpreadDoorMarks(again, 10);
    REQUIRE(marks.size() == 6);
    REQUIRE(again.size() == 6);
    CHECK(marks.front().x < 100);
    CHECK(marks.back().x > 190);
    float sum = 0;
    for (int i = 0; i < 6; ++i)
    {
      CAPTURE(i);
      CHECK(marks[i].show);
      CHECK(std::isfinite(marks[i].x));
      CHECK(std::isfinite(marks[i].y));
      CHECK(marks[i].y == 80);
      CHECK(marks[i].show == again[i].show);
      CHECK(marks[i].x == again[i].x);
      CHECK(marks[i].y == again[i].y);
      if (i > 0)
        CHECK(marks[i].x > marks[i - 1].x);
      sum += marks[i].x;
    }
    CHECK(sum == doctest::Approx(870));
  }

  TEST_CASE("the numbers wait until the doors are apart on the screen, so that they never cover a small base and its ships")
  {
    CHECK(DoorMarksApart({ {true, 100, 80}, {true, 110, 80} }, 10));
    CHECK_FALSE(DoorMarksApart({ {true, 100, 80}, {true, 109, 80} }, 10));
    CHECK_FALSE(DoorMarksApart({ {true, 100, 80}, {true, 100, 80} }, 10));
    CHECK_FALSE(DoorMarksApart({ {true, 0, 0}, {true, 100, 0}, {true, 104, 3} }, 10));
    CHECK(DoorMarksApart({ {true, 100, 80}, {false, 101, 80}, {true, 130, 80} }, 10));    // a hidden one doesn't count
    CHECK(DoorMarksApart({ {true, 100, 80} }, 10));
    CHECK(DoorMarksApart({}, 10));
  }
}
