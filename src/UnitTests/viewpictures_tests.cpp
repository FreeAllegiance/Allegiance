#include "viewpictures.h"
#include "doctest/doctest.h"

static void CheckPictureBox(FlightBox box, int x, int y, int width, int height)
{
  CHECK(box.x == x);
  CHECK(box.y == y);
  CHECK(box.width == width);
  CHECK(box.height == height);
}

TEST_SUITE("View pictures")
{
  TEST_CASE("the first map has the ship in its bottom right corner")
  {
    const ViewTile tile = GetViewTile(0, 1920, 1080);
    CHECK_FALSE(tile.firstShip);
    CheckPictureBox(tile.first, 280, 124, 660, 332);
    CheckPictureBox(tile.inset, 710, 324, 230, 132);
  }

  TEST_CASE("side by side the ship takes the left half and the map the right")
  {
    const ViewTile tile = GetViewTile(1, 1920, 1080);
    CHECK(tile.firstShip);
    CheckPictureBox(tile.first, 980, 124, 330, 332);
    CheckPictureBox(tile.inset, 1310, 124, 330, 332);
  }

  TEST_CASE("the large ship has the map at the top right")
  {
    const ViewTile tile = GetViewTile(2, 1920, 1080);
    CHECK(tile.firstShip);
    CheckPictureBox(tile.first, 280, 540, 660, 332);
    CheckPictureBox(tile.inset, 710, 540, 230, 132);
  }

  TEST_CASE("the last picture has only a map")
  {
    const ViewTile tile = GetViewTile(3, 1920, 1080);
    CHECK_FALSE(tile.firstShip);
    CheckPictureBox(tile.first, 980, 540, 660, 332);
    CheckPictureBox(tile.inset, 0, 0, 0, 0);
  }

  TEST_CASE("at half size the first picture moves and shrinks by half")
  {
    CheckPictureBox(GetViewTile(0, 960, 540).first, 140, 62, 330, 166);
  }

  TEST_CASE("a missing slot, zero width or pictures switched off gives an empty tile")
  {
    for (const ViewTile& tile : { GetViewTile(4, 1920, 1080), GetViewTile(0, 0, 1080), GetViewTile(1, 1920, 1080, false) })
    {
      CheckPictureBox(tile.first, 0, 0, 0, 0);
      CheckPictureBox(tile.inset, 0, 0, 0, 0);
      CHECK_FALSE(tile.firstShip);
    }
  }

  TEST_CASE("pointing at either part of a picture picks its view")
  {
    CHECK(PointedView(280, 124, 1920, 1080) == 0);
    CHECK(PointedView(939, 455, 1920, 1080) == 0);
    CHECK(PointedView(980, 124, 1920, 1080) == 3);
    CHECK(PointedView(1310, 124, 1920, 1080) == 3);
    CHECK(PointedView(280, 540, 1920, 1080) == 2);
    CHECK(PointedView(710, 540, 1920, 1080) == 2);
    CHECK(PointedView(980, 540, 1920, 1080) == 1);
  }

  TEST_CASE("the right and bottom edges and pictures switched off pick nothing")
  {
    CHECK(PointedView(940, 124, 1920, 1080) == -1);
    CHECK(PointedView(500, 456, 1920, 1080) == -1);
    CHECK(PointedView(280, 124, 1920, 1080, false) == -1);
  }

  TEST_CASE("letting go picks the last view pointed at just once")
  {
    PictureHold state = {};
    CHECK(ChoosePicture(state, true, true, 3) == -1);
    CHECK(state.showing);
    CHECK(ChoosePicture(state, true, true, 2) == -1);
    CHECK(state.showing);
    CHECK(ChoosePicture(state, true, false, 2) == 2);
    CHECK_FALSE(state.showing);
    CHECK(ChoosePicture(state, true, false, 2) == -1);
    CHECK_FALSE(state.showing);
  }

  TEST_CASE("letting go outside or on a wrong view cancels")
  {
    for (int pointed : { -1, 4 })
    {
      CAPTURE(pointed);
      PictureHold state = {};
      CHECK(ChoosePicture(state, true, true, 3) == -1);
      CHECK(state.showing);
      CHECK(ChoosePicture(state, true, false, pointed) == -1);
      CHECK_FALSE(state.showing);
    }
  }

  TEST_CASE("being blocked at the start or during a hold waits for the key to come up")
  {
    for (bool alreadyShowing : { false, true })
    {
      CAPTURE(alreadyShowing);
      PictureHold state = {};
      if (alreadyShowing)
      {
        CHECK(ChoosePicture(state, true, true, 3) == -1);
        CHECK(state.showing);
      }
      CHECK(ChoosePicture(state, false, true, 3) == -1);
      CHECK_FALSE(state.showing);
      CHECK(state.waitUp);
      CHECK(ChoosePicture(state, true, true, 2) == -1);
      CHECK_FALSE(state.showing);
      CHECK(state.waitUp);
      CHECK(ChoosePicture(state, true, false, 2) == -1);
      CHECK_FALSE(state.showing);
      CHECK_FALSE(state.waitUp);
      CHECK(ChoosePicture(state, true, true, 2) == -1);
      CHECK(state.showing);
    }
  }

  TEST_CASE("with pictures off the key shows and picks nothing")
  {
    PictureHold state = {};
    CHECK(ChoosePicture(state, true, true, 3, false) == -1);
    CHECK_FALSE(state.showing);
    CHECK(ChoosePicture(state, true, false, 3, false) == -1);
    CHECK_FALSE(state.showing);
  }
}
