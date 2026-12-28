// Large opens the live sector over the cockpit. Small puts it back.
#include "smallsize.h"
#include "doctest/doctest.h"

static void CheckSmallLayout(const ShipViewLayout& layout)
{
  const ShipViewLayout old = GetShipViewLayout(2, 1920, 1080);
  CHECK(layout.large == old.large);
  CHECK(layout.second == old.second);
  CHECK(layout.frame == old.frame);
  CHECK(layout.title == old.title);
  CHECK(layout.gauges == old.gauges);
}

static void CheckSectorButton(const FlightBox& button, int width, int height)
{
  CHECK(button.x == 0);
  CHECK(button.y == 0);
  CHECK(button.width == width);
  CHECK(button.height == height);
}

TEST_SUITE("Sector size")
{
  TEST_CASE("the sector stays large on Keep and on a second Open")
  {
    SectorSize state = {};
    CHECK(SizeSector(state, true, SizeRequest::Open));
    CHECK(state.large);
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Keep));
    CHECK(state.large);
    SizeSector(state, true, SizeRequest::Open);
    CHECK(state.large);
  }

  TEST_CASE("Shrink puts the sector back and Escape passes when small")
  {
    SectorSize state = { true, false };
    CHECK(SizeSector(state, true, SizeRequest::Shrink));
    CHECK_FALSE(state.large);
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Escape));
    CHECK_FALSE(state.ateEscape);
  }

  TEST_CASE("Escape shrinks the sector and eats repeats until key up")
  {
    SectorSize state = { true, false };
    CHECK(SizeSector(state, true, SizeRequest::Escape));
    CHECK_FALSE(state.large);
    CHECK(state.ateEscape);
    for (int i = 0; i < 2; ++i)
    {
      CHECK(SizeSector(state, true, SizeRequest::Escape));
      CHECK(state.ateEscape);
      CHECK_FALSE(state.large);
    }
    state.ateEscape = false;
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Escape));
  }

  TEST_CASE("held Escape closes the menu and only the next press shrinks the sector")
  {
    SectorSize state = { true, false };
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Menu));
    CHECK(state.large);
    CHECK(state.ateEscape);
    for (int i = 0; i < 2; ++i)
    {
      CHECK(SizeSector(state, true, SizeRequest::Escape));
      CHECK(state.large);
      CHECK(state.ateEscape);
    }
    state.ateEscape = false;
    CHECK(SizeSector(state, true, SizeRequest::Escape));
    CHECK_FALSE(state.large);
    CHECK(state.ateEscape);
  }

  TEST_CASE("closing a menu over the small sector eats Escape repeats")
  {
    SectorSize state = {};
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Menu));
    CHECK_FALSE(state.large);
    CHECK(state.ateEscape);
    CHECK(SizeSector(state, true, SizeRequest::Escape));
    CHECK_FALSE(state.large);
    CHECK(state.ateEscape);
  }

  TEST_CASE("both menus get Escape when one menu opens another")
  {
    SectorSize state = { true, false };
    for (int i = 0; i < 2; ++i)
    {
      CHECK_FALSE(SizeSector(state, true, SizeRequest::Menu));
      CHECK(state.large);
      CHECK(state.ateEscape);
    }
  }

  TEST_CASE("Menu makes a hidden sector small and leaves ateEscape alone")
  {
    for (bool ateEscape : { false, true })
    {
      CAPTURE(ateEscape);
      SectorSize state = { true, ateEscape };
      CHECK_FALSE(SizeSector(state, false, SizeRequest::Menu));
      CHECK_FALSE(state.large);
      CHECK(state.ateEscape == ateEscape);
    }
  }

  TEST_CASE("turning size changes off clears both bits and ignores Menu")
  {
    SectorSize state = { true, true };
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Menu, false));
    CHECK_FALSE(state.large);
    CHECK_FALSE(state.ateEscape);
  }

  TEST_CASE("a hidden sector goes small and cannot open")
  {
    SectorSize state = { true, false };
    SizeSector(state, false, SizeRequest::Keep);
    CHECK_FALSE(state.large);
    state = {};
    CHECK_FALSE(SizeSector(state, false, SizeRequest::Open));
    CHECK_FALSE(state.large);
  }

  TEST_CASE("turning size changes off clears both bits and ignores Open")
  {
    SectorSize state = { true, true };
    CHECK_FALSE(SizeSector(state, true, SizeRequest::Open, false));
    CHECK_FALSE(state.large);
    CHECK_FALSE(state.ateEscape);
  }

  TEST_CASE("small and both sizes when off keep the old layout")
  {
    CheckSmallLayout(SectorLayout(1920, 1080, false));
    CheckSmallLayout(SectorLayout(1920, 1080, false, false));
    CheckSmallLayout(SectorLayout(1920, 1080, true, false));
  }

  TEST_CASE("the large sector covers part of the full cockpit")
  {
    const ShipViewLayout layout = SectorLayout(1920, 1080, true);
    CHECK(layout.frame == (ViewArea{ 216, 86, 1704, 993 }));
    CHECK(layout.second == (ViewArea{ 219, 128, 1701, 990 }));
    CHECK(layout.title == 42);
    CHECK(layout.gauges == 0);
    CHECK(layout.large == (ViewArea{ 0, 0, 1920, 1080 }));
  }

  TEST_CASE("the large sector scales down and stays centered on a wide screen")
  {
    const ShipViewLayout half = SectorLayout(960, 540, true);
    CHECK(half.frame == (ViewArea{ 108, 43, 852, 497 }));
    CHECK(half.title == 21);
    CHECK(half.second == (ViewArea{ 110, 64, 850, 495 }));

    const ShipViewLayout wide = SectorLayout(2560, 1080, true);
    CHECK(wide.frame.left == 536);
    CHECK(wide.frame.top == 86);
  }

  TEST_CASE("the size buttons scale with the screen and disappear when off")
  {
    CheckSectorButton(SectorButton(1920, 1080, false), 118, 32);
    CheckSectorButton(SectorButton(1920, 1080, true), 160, 32);
    CheckSectorButton(SectorButton(960, 540, false), 59, 16);
    CheckSectorButton(SectorButton(960, 540, true), 80, 16);
    CHECK(SectorButton(1920, 1080, false, false).width == 0);
    CHECK(SectorButton(1920, 1080, true, false).width == 0);
  }

  TEST_CASE("no room for the large sector or its button")
  {
    for (FlightBox screen : { FlightBox{ 0, 0, 0, 1080 }, FlightBox{ 0, 0, 1920, 0 }, FlightBox{ 0, 0, 1, 1 } })
    {
      CAPTURE(screen.width);
      CAPTURE(screen.height);
      CHECK(SectorLayout(screen.width, screen.height, true).second.IsEmpty());
      CheckSectorButton(SectorButton(screen.width, screen.height, true), 0, 0);
    }
  }

  TEST_CASE("the large sector still blocks a click when the map owns it")
  {
    const ShipViewLayout layout = SectorLayout(1920, 1080, true);
    CHECK(GetViewHit(2, layout, 220, 129, true, true) == ViewHit::Block);
  }
}
