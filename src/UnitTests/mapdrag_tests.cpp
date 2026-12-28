// The right button on the F3 map (src/Inc/mapdrag.h).
#include "mapdrag.h"
#include "doctest/doctest.h"

TEST_SUITE("The right button on the F3 map")
{
  TEST_CASE("only another ship on our side that can take the order counts")
  {
    CHECK(IsMapRecipient(true, true, true, false, true));
    CHECK_FALSE(IsMapRecipient(false, true, true, false, true));
    CHECK_FALSE(IsMapRecipient(true, false, true, false, true));
    CHECK_FALSE(IsMapRecipient(true, true, false, false, true));
    CHECK_FALSE(IsMapRecipient(true, true, true, true, true));
    CHECK_FALSE(IsMapRecipient(true, true, true, false, false));
  }

  TEST_CASE("less than ten pixels still waits with or without a selection")
  {
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.1f, 9, 0, 10, false) == MapDrag::Wait);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.1f, 7, -7, 10, false) == MapDrag::Wait);
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.1f, 9, 0, 10, false) == MapDrag::Wait);
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.1f, 7, -7, 10, false) == MapDrag::Wait);
  }

  TEST_CASE("with a ship selected the first pull sets height even with Ctrl")
  {
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.01f, 10, 0, 10, false) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.01f, 0, -12, 10, false) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.01f, 10, 0, 10, true) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, true, 0.01f, 0, -12, 10, true) == MapDrag::Height);
  }

  TEST_CASE("without a selection a quick pull in any direction slides or turns with Ctrl")
  {
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.32f, 6, 8, 10, false) == MapDrag::Slide);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.32f, 6, 8, 10, true) == MapDrag::Turn);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.32f, -8, -6, 10, false) == MapDrag::Slide);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.32f, -8, -6, 10, true) == MapDrag::Turn);
  }

  TEST_CASE("after the wait it still takes a pull to set height")
  {
    CHECK(GetMapDrag(MapDrag::Wait, false, c_mapHeightWait, 0, 11, 10, false) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, false, c_mapHeightWait, 0, 11, 10, true) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.5f, 0, 11, 10, false) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, false, 0.5f, 0, 11, 10, true) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Wait, false, 2.0f, 0, 0, 10, false) == MapDrag::Wait);
  }

  TEST_CASE("Ctrl switches between slide and turn even if the selection changes")
  {
    CHECK(GetMapDrag(MapDrag::Slide, false, 1.0f, 0, 0, 10, true) == MapDrag::Turn);
    CHECK(GetMapDrag(MapDrag::Turn, false, 1.0f, 2, 0, 10, false) == MapDrag::Slide);
    CHECK(GetMapDrag(MapDrag::Turn, true, 1.0f, 2, 0, 10, false) == MapDrag::Slide);
  }

  TEST_CASE("Ctrl and going back to the start don't stop a height change")
  {
    CHECK(GetMapDrag(MapDrag::Height, false, 0.1f, 0, 0, 10, true) == MapDrag::Height);
    CHECK(GetMapDrag(MapDrag::Height, false, 0.1f, 30, 0, 10, true) == MapDrag::Height);
  }

  TEST_CASE("the ring fills from zero to 360 degrees during the wait")
  {
    CHECK(GetMapRing(MapDrag::Wait, -0.1f) == 0.0f);
    CHECK(GetMapRing(MapDrag::Wait, 0.0f) == 0.0f);
    CHECK(GetMapRing(MapDrag::Wait, c_mapHeightWait / 2.0f) == doctest::Approx(180.0f));
    CHECK(GetMapRing(MapDrag::Wait, 0.25f) == doctest::Approx(270.0f));
    CHECK(GetMapRing(MapDrag::Wait, c_mapHeightWait) == doctest::Approx(360.0f));
    CHECK(GetMapRing(MapDrag::Wait, 2.0f) == doctest::Approx(360.0f));
  }

  TEST_CASE("the right button defaults and hiding the ring once the pull starts")
  {
    CHECK(c_bMapRightDrag);
    CHECK(c_mapHeightWait == doctest::Approx(1.0f / 3.0f));
    CHECK(c_mapRingRadius == 30.0f);
    CHECK(c_mapRingWidth == 7.0f);
    CHECK(GetMapRing(MapDrag::Height, 0.25f) == -1.0f);
    CHECK(GetMapRing(MapDrag::Slide, 0.25f) == -1.0f);
    CHECK(GetMapRing(MapDrag::Turn, 0.25f) == -1.0f);
  }

  TEST_CASE("a quick right click shows no ring and a hold shows it from 0.12 seconds on")
  {
    CHECK(c_mapRingAfter == 0.12f);
    CHECK_FALSE(ShowMapRing(MapDrag::Wait, 0.0f));
    CHECK_FALSE(ShowMapRing(MapDrag::Wait, 0.119f));
    CHECK(ShowMapRing(MapDrag::Wait, c_mapRingAfter));
    CHECK(ShowMapRing(MapDrag::Wait, 0.25f));
    CHECK(ShowMapRing(MapDrag::Wait, 2.0f));
  }

  TEST_CASE("the ring stays hidden during a drag even after the delay")
  {
    CHECK_FALSE(ShowMapRing(MapDrag::Height, 0.25f));
    CHECK_FALSE(ShowMapRing(MapDrag::Slide, 0.25f));
    CHECK_FALSE(ShowMapRing(MapDrag::Turn, 0.25f));
  }
}
