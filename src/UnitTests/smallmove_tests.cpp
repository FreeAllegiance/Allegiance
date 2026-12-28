// Pull, turn and zoom the live sector in Ship.
#include "smallmove.h"
#include "doctest/doctest.h"

TEST_SUITE("Move the small sector")
{
  const ViewArea picture = { 100, 50, 500, 350 };

  TEST_CASE("the top left corner takes both drags and the wheel")
  {
    CHECK(SectorDown(2, picture, 100, 50, 0, true, true, false) == SectorPress::Slide);
    CHECK(SectorDown(2, picture, 100, 50, 1, true, true, false) == SectorPress::Turn);
    CHECK(SectorDown(2, picture, 100, 50, 8, true, true, false) == SectorPress::Zoom);
    CHECK(SectorDown(2, picture, 100, 50, 9, true, true, false) == SectorPress::Zoom);
  }

  TEST_CASE("the last pixel takes both drags but the right and bottom edges pass")
  {
    CHECK(SectorDown(2, picture, 499, 349, 0, true, true, false) == SectorPress::Slide);
    CHECK(SectorDown(2, picture, 499, 349, 1, true, true, false) == SectorPress::Turn);
    for (int button : { 0, 1, 8, 9 })
    {
      CAPTURE(button);
      CHECK(SectorDown(2, picture, 500, 349, button, true, true, false) == SectorPress::Pass);
      CHECK(SectorDown(2, picture, 100, 350, button, true, true, false) == SectorPress::Pass);
      CHECK(SectorDown(2, {}, 0, 0, button, true, true, false) == SectorPress::Pass);
    }
  }

  TEST_CASE("only Ship with a pointer handles these buttons and blocks them when busy")
  {
    CHECK(SectorDown(2, picture, 200, 100, 4, true, true, false) == SectorPress::Pass);
    for (int button : { 0, 1, 8, 9 })
    {
      CAPTURE(button);
      for (int view : { 0, 1, 3, 4 })
      {
        CAPTURE(view);
        CHECK(SectorDown(view, picture, 200, 100, button, true, true, false) == SectorPress::Pass);
      }
      CHECK(SectorDown(2, picture, 200, 100, button, false, true, false) == SectorPress::Pass);
      CHECK(SectorDown(2, picture, 200, 100, button, true, true, false, false) == SectorPress::Pass);
      CHECK(SectorDown(2, picture, 200, 100, button, true, true, true) == SectorPress::Block);
    }
  }

  TEST_CASE("with a borrowed pointer left takes the sector, right blocks and the wheel zooms")
  {
    CHECK(SectorDown(2, picture, 200, 100, 0, true, false, false) == SectorPress::Take);
    CHECK(SectorDown(2, picture, 200, 100, 1, true, false, false) == SectorPress::Block);
    CHECK(SectorDown(2, picture, 200, 100, 8, true, false, false) == SectorPress::Zoom);
    CHECK(SectorDown(2, picture, 200, 100, 9, true, false, false) == SectorPress::Zoom);
  }

  TEST_CASE("a click releases the same left or right button inside the same sector without a drag")
  {
    for (int button : { 0, 1 })
    {
      CAPTURE(button);
      CHECK(SectorClick(button, button, false, true, true));
      CHECK_FALSE(SectorClick(button, 1 - button, false, true, true));
      CHECK_FALSE(SectorClick(button, button, true, true, true));
      CHECK_FALSE(SectorClick(button, button, false, false, true));
      CHECK_FALSE(SectorClick(button, button, false, true, false));
      CHECK_FALSE(SectorClick(button, button, false, true, true, false));
    }
    CHECK_FALSE(SectorClick(8, 8, false, true, true));
    CHECK_FALSE(SectorClick(9, 9, false, true, true));
    CHECK_FALSE(SectorClick(4, 4, false, true, true));
  }

  TEST_CASE("nine pixels leave a click but a ten pixel pull stays a drag even back at the start")
  {
    MapPull pull;
    float xFrom = 0, yFrom = 0;
    pull.Start(100, 100);
    CHECK_FALSE(pull.Move(109, 100, xFrom, yFrom));
    const bool shortPull = pull.Stop();
    CHECK_FALSE(shortPull);
    CHECK(SectorClick(0, 0, shortPull, true, true));

    pull.Start(100, 100);
    CHECK(pull.Move(106, 108, xFrom, yFrom));
    CHECK(xFrom == 100);
    CHECK(yFrom == 100);
    CHECK(pull.Move(100, 100, xFrom, yFrom));
    const bool dragged = pull.Stop();
    CHECK(dragged);
    CHECK_FALSE(SectorClick(0, 0, dragged, true, true));
  }

  TEST_CASE("turns scale by picture height unless off or a height is missing")
  {
    CHECK(SectorTurnScale(1080, 360) == 3);
    CHECK(SectorTurnScale(1080, 1080) == 1);
    CHECK(SectorTurnScale(0, 360) == 1);
    CHECK(SectorTurnScale(1080, 0) == 1);
    CHECK(SectorTurnScale(1080, 360, false) == 1);
  }
}
