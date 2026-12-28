// The view of each sector that stays as the player left it, and pulling the map with the right mouse button (src/Inc/sectorviews.h).
#include "sectorviews.h"
#include "doctest/doctest.h"

TEST_SUITE("The views of the sectors")
{
  TEST_CASE("a sector stays as it was left, and the others don't change")
  {
    SectorViews views;
    CHECK(views.Find(3) == nullptr);

    SectorView view;
    view.distance = 1200.0f;
    view.bPlaced = true;
    view.x = 50.0f;
    view.turn.Move(0.0f, 0.25f, 0.0f);
    views.Keep(3, view);
    view.distance = 900.0f;
    views.Keep(7, view);

    REQUIRE(views.Find(3) != nullptr);
    CHECK(views.Find(3)->distance == 1200.0f);
    CHECK(views.Find(3)->x == 50.0f);
    CHECK(views.Find(3)->turn.GetUp(0.0f).x == view.turn.GetUp(0.0f).x);
    CHECK(views.Find(7)->distance == 900.0f);
    CHECK(views.Find(4) == nullptr);
  }

  TEST_CASE("\"Whole sector\" forgets one, and a new match forgets all")
  {
    SectorViews views;
    views.Keep(1, SectorView());
    views.Keep(2, SectorView());
    views.Forget(1);
    CHECK(views.Find(1) == nullptr);
    CHECK(views.Find(2) != nullptr);
    views.Clear();
    CHECK(views.Find(2) == nullptr);
  }
}

TEST_SUITE("The wheel of the free camera")
{
  TEST_CASE("far out a notch is a large step, and close to the plane a small one")
  {
    CHECK(GetFreeCameraNotch(6000.0f, -1.0f) == doctest::Approx(1200.0f));
    CHECK(GetFreeCameraNotch(6000.0f, -0.8f) == doctest::Approx(1500.0f));
    CHECK(GetFreeCameraNotch(30000.0f, -1.0f) == 3000.0f);
    CHECK(GetFreeCameraNotch(100.0f, -1.0f) == 400.0f);
  }

  TEST_CASE("the same under the plane, and it works along it")
  {
    CHECK(GetFreeCameraNotch(-6000.0f, -1.0f) == GetFreeCameraNotch(6000.0f, -1.0f));
    CHECK(GetFreeCameraNotch(3000.0f, 0.0f) == 3000.0f);
    CHECK(GetFreeCameraNotch(0.0f, 0.0f) == 400.0f);
  }
}

TEST_SUITE("Pulling the map")
{
  TEST_CASE("a click that shakes a little is still a click")
  {
    MapPull pull;
    float x = 0.0f, y = 0.0f;
    pull.Start(100.0f, 100.0f);
    CHECK(pull.IsReady());
    CHECK_FALSE(pull.Move(104.0f, 97.0f, x, y));
    CHECK_FALSE(pull.Move(100.0f + c_pullStart - 1.0f, 100.0f, x, y));
    CHECK_FALSE(pull.Stop());
    CHECK_FALSE(pull.IsReady());
  }

  TEST_CASE("the way is measured in a straight line, so 8 pixels across and 8 up are a pull and no order")
  {
    MapPull pull;
    float x = 0.0f, y = 0.0f;
    pull.Start(100.0f, 100.0f);
    CHECK_FALSE(pull.Move(107.0f, 93.0f, x, y));
    CHECK(pull.Move(108.0f, 92.0f, x, y));
    CHECK(x == 100.0f);
    CHECK(y == 100.0f);
    CHECK(pull.Stop());
  }

  TEST_CASE("the first step starts where the button went down, and every other one where the last ended")
  {
    MapPull pull;
    float x = 0.0f, y = 0.0f;
    pull.Start(100.0f, 100.0f);
    CHECK(pull.Move(100.0f, 130.0f, x, y));
    CHECK(x == 100.0f);
    CHECK(y == 100.0f);
    CHECK(pull.Move(101.0f, 130.0f, x, y));
    CHECK(y == 130.0f);
    CHECK_FALSE(pull.Move(101.0f, 130.0f, x, y));
    CHECK(pull.Pulls());
    CHECK(pull.Stop());
  }

  TEST_CASE("back at the start it was still a pull, so it gives no order")
  {
    MapPull pull;
    float x = 0.0f, y = 0.0f;
    pull.Start(100.0f, 100.0f);
    CHECK(pull.Move(150.0f, 100.0f, x, y));
    CHECK(pull.Move(100.0f, 100.0f, x, y));
    CHECK(pull.Stop());
    CHECK_FALSE(pull.Move(300.0f, 100.0f, x, y));   // the button is up
    CHECK_FALSE(pull.Stop());
  }
}
