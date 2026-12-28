// A name and its bars move together to leave room for the aleph plate.
#include "alephroom.h"
#include "doctest/doctest.h"

namespace
{
  const NameArea c_window = { 0, 0, 300, 200 };
  const NameArea c_plate = { 100, 80, 200, 120 };
  const NameArea c_below = { 100, 50, 200, 80 };
  const MarkerNameBox c_miner = { 120, 90, 180, 110, nameOfOurs, 500, 9, 150, 70 };

  bool IsAt(const MarkerNameBox& box, const NameArea& area)
  {
    return box.xMin == area.xMin && box.yMin == area.yMin && box.xMax == area.xMax && box.yMax == area.yMax;
  }
}

TEST_SUITE("Room for aleph plates")
{
  TEST_CASE("Miner9 and its bars move down 30 pixels and the marker stays put")
  {
    MarkerNameBox box = c_miner;
    CHECK(c_bAlephRoom);
    CHECK(MakeAlephRoom(box, { c_plate }, {}, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 60, 180, 80 }));
    CHECK(box.xMax - box.xMin == 60);
    CHECK(box.yMax - box.yMin == 20);
    CHECK(box.id == 9u);
    CHECK(box.rank == c_miner.rank);
    CHECK(box.distance == c_miner.distance);
    CHECK(box.xMarker == c_miner.xMarker);
    CHECK(box.yMarker == c_miner.yMarker);
  }

  TEST_CASE("a name touching the plate moves only by the gap")
  {
    MarkerNameBox box = { 120, 60, 180, 80, nameOfOurs, 500, 9, 150, 70 };
    CHECK_FALSE(MakeAlephRoom(box, { c_plate }, {}, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 60, 180, 80 }));
    CHECK(MakeAlephRoom(box, { c_plate }, {}, c_window, 4, 0, 0));
    CHECK(IsAt(box, { 120, 56, 180, 76 }));
  }

  TEST_CASE("a panel below the plate sends the name above it")
  {
    MarkerNameBox box = c_miner;
    CHECK(MakeAlephRoom(box, { c_plate }, { c_below }, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 120, 180, 140 }));
  }

  TEST_CASE("the name goes above both plates in either order")
  {
    MarkerNameBox box = c_miner;
    CHECK(MakeAlephRoom(box, { c_plate, c_below }, {}, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 120, 180, 140 }));
    box = c_miner;
    CHECK(MakeAlephRoom(box, { c_below, c_plate }, {}, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 120, 180, 140 }));
  }

  TEST_CASE("when both ways are equally short the name keeps its place above the plate")
  {
    MarkerNameBox box = c_miner;
    CHECK(MakeAlephRoom(box, { c_plate }, {}, c_window, 4, 0, 34));
    CHECK(IsAt(box, { 120, 124, 180, 144 }));
  }

  TEST_CASE("the name stays put when the plate fills the window")
  {
    MarkerNameBox box = c_miner;
    CHECK_FALSE(MakeAlephRoom(box, { c_plate }, {}, c_plate, 0, 0, 0));
    CHECK(IsAt(box, { 120, 90, 180, 110 }));
  }

  TEST_CASE("the name stays put without plates or with the feature off")
  {
    MarkerNameBox box = c_miner;
    CHECK_FALSE(MakeAlephRoom(box, {}, {}, c_window, 0, 0, 0));
    CHECK(IsAt(box, { 120, 90, 180, 110 }));
    box = c_miner;
    CHECK_FALSE(MakeAlephRoom(box, { c_plate }, {}, c_window, 0, 0, 0, false));
    CHECK(IsAt(box, { 120, 90, 180, 110 }));
  }

  TEST_CASE("the names of a target and a rock both move ten pixels left")
  {
    for (const int rank : { nameOfTarget, nameOfRock })
    {
      MarkerNameBox box = { 90, 85, 110, 115, rank, 500, 9, 100, 65 };
      CHECK(MakeAlephRoom(box, { c_plate }, {}, c_window, 0, 0, 0));
      CHECK(IsAt(box, { 80, 85, 100, 115 }));
    }
  }

  TEST_CASE("the line has the strength of the name only when it moved")
  {
    CHECK(c_alephLine == 2.5f);
    CHECK(AlephLineAlpha(0, 0, 0.6f) == 0.0f);
    CHECK(AlephLineAlpha(1, 0, 0.6f) == 0.6f);
    CHECK(AlephLineAlpha(0, -30, 0.6f) == 0.6f);
    CHECK(AlephLineAlpha(0, -30, 0.0f) == 0.0f);
  }
}
