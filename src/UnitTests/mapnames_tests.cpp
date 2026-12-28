// The names of the sectors on the new maps: that they keep their places, lie on no other name and on no mark, and fade instead of popping.
// The rules are in src/Inc/mapnames.h and the client calls them for its maps (src/WinTrek/sectormappanel.cpp).
#include "mapnames.h"
#include "doctest/doctest.h"

#include <algorithm>
#include <random>
#include <utility>
#include <vector>

namespace
{
  typedef std::vector<MapNameSector> Sectors;
  typedef std::vector<std::pair<int, int>> Links;

  // A map of 400 x 300 pixels with names that are 16 high
  const MapNameRoom c_room = { 400, 300, 16, 15, 3 };

  NameArea Around(float x, float y, float reach)
  {
    return { x - reach, y - reach, x + reach, y + reach };
  }

  // A sector with a name of 60 pixels. reach is how far its marks go from its middle, and reachShown the same if the player looks at it.
  MapNameSector Sector(int id, float x, float y, float reach = 10, float reachShown = 0)
  {
    return { id, x, y, true, 60, Around(x, y, 10), Around(x, y, reach), Around(x, y, std::max(reach, reachShown)), { x + 18, y, x + 18, y } };
  }

  // The first frame is at once, and later ones fade.
  void Place(MapNameArranger& arranger, const Sectors& sectors, bool bAtOnce = false)
  {
    arranger.Place(sectors, {}, 0, -1, false, c_room, bAtOnce);
  }

  bool HasPlace(const MapNameLook& look) { return look.place.xMax > look.place.xMin; }

  bool IsAt(const MapNameLook& look, float x, float y)
  {
    return HasPlace(look) && look.place.xMin == x && look.place.yMin == y;
  }

  bool Touch(const NameArea& a, const NameArea& b)
  {
    return a.xMin < b.xMax && b.xMin < a.xMax && a.yMin < b.yMax && b.yMin < a.yMax;
  }
}

TEST_SUITE("The names on the sector maps")
{
  TEST_CASE("a name is under its sector, and over it where another one is in the way")
  {
    MapNameArranger arranger;
    Place(arranger, { Sector(1, 200, 100) }, true);
    CHECK(IsAt(arranger.GetLooks()[0], 170, 115));
    CHECK(arranger.GetLooks()[0].strength == 1.0f);
    CHECK(!arranger.IsMoving());

    MapNameArranger other;
    Place(other, { Sector(1, 200, 100), Sector(2, 200, 130) }, true);
    CHECK(IsAt(other.GetLooks()[0], 170, 69));
  }

  TEST_CASE("it keeps its place while that is free, also when a better one gets free")
  {
    MapNameArranger arranger;
    Place(arranger, { Sector(1, 200, 100), Sector(2, 200, 130) }, true);
    Place(arranger, { Sector(1, 200, 100), Sector(2, 200, 250) });
    CHECK(IsAt(arranger.GetLooks()[0], 170, 69));
    // and it goes along when the map moves
    Place(arranger, { Sector(1, 230, 110), Sector(2, 230, 260) });
    CHECK(IsAt(arranger.GetLooks()[0], 200, 79));
  }

  TEST_CASE("it moves away from ships, and stays there when they are gone")
  {
    MapNameArranger arranger;
    Sectors sectors = { Sector(1, 200, 100), Sector(2, 150, 123) };
    Place(arranger, sectors, true);
    CHECK(IsAt(arranger.GetLooks()[0], 170, 115));
    sectors[1].ships = { 168, 120, 190, 126 };
    Place(arranger, sectors);
    const NameArea place = arranger.GetLooks()[0].place;
    CHECK(HasPlace(arranger.GetLooks()[0]));
    CHECK(!Touch(place, sectors[1].ships));
    sectors[1].ships = { 168, 123, 168, 123 };
    Place(arranger, sectors);
    CHECK(IsAt(arranger.GetLooks()[0], place.xMin, place.yMin));
  }

  TEST_CASE("where ships are all around, it stays where it is and lies on them")
  {
    MapNameArranger arranger;
    Sectors sectors = { Sector(1, 200, 100), Sector(2, 20, 280) };
    Place(arranger, sectors, true);
    sectors[1].ships = { 0, 0, 400, 300 };
    Place(arranger, sectors);
    CHECK(IsAt(arranger.GetLooks()[0], 170, 115));
    CHECK(!arranger.IsMoving());
    // a new one too
    MapNameArranger other;
    Place(other, sectors, true);
    CHECK(IsAt(other.GetLooks()[0], 170, 115));
  }

  TEST_CASE("the ring around its own sector moves it, and it glides there")
  {
    MapNameArranger arranger;
    Place(arranger, { Sector(1, 200, 100) }, true);
    Place(arranger, { Sector(1, 200, 100, 21.5f) });
    CHECK(IsAt(arranger.GetLooks()[0], 170, 122));
    CHECK(arranger.GetLooks()[0].y == 115);
    CHECK(arranger.IsMoving());
    arranger.Step(0.075f);
    CHECK(arranger.GetLooks()[0].y > 115);
    CHECK(arranger.GetLooks()[0].y < 122);
    arranger.Step(0.1f);
    CHECK(arranger.GetLooks()[0].y == 122);
    CHECK(arranger.GetLooks()[0].strength == 1.0f);
    CHECK(!arranger.IsMoving());
  }

  TEST_CASE("a new name leaves room for the ring that its sector and the next one can get, so that a click moves none")
  {
    MapNameArranger arranger;
    const float shown = 21.5f;
    const Sectors sectors = { Sector(1, 200, 100, 10, shown), Sector(2, 200, 155, 10, shown) };
    Place(arranger, sectors, true);
    const std::vector<MapNameLook> before = arranger.GetLooks();
    CHECK(IsAt(before[0], 170, 62));    // under it, the next one's ring would be in the way
    CHECK(IsAt(before[1], 170, 177));
    for (const int clicked : { 0, 1, 0, 1 })
    {
      Sectors looking = sectors;
      looking[clicked].marks = looking[clicked].shown;
      Place(arranger, looking);
      CHECK(!arranger.IsMoving());
    }

    // Without that room it's nearer, and it stays there if there is room later.
    Sectors narrow = { Sector(1, 200, 100, 10, shown) };
    for (const NameArea& wall : { NameArea{ 0, 0, 170, 300 }, { 230, 0, 400, 300 }, { 170, 0, 230, 84 }, { 170, 131, 230, 300 } })
    {
      narrow.push_back(Sector(1 + (int)narrow.size(), 20, 20));
      narrow.back().marks = narrow.back().shown = wall;
    }
    MapNameArranger other;
    Place(other, narrow, true);
    CHECK(IsAt(other.GetLooks()[0], 170, 115));
    Place(other, { narrow[0] });
    CHECK(IsAt(other.GetLooks()[0], 170, 115));
  }

  TEST_CASE("a name that was moved in from the edge of the map glides from where it is")
  {
    MapNameArranger arranger;
    Sectors sectors = { Sector(1, 15, 100), Sector(2, 200, 280) };
    Place(arranger, sectors, true);
    CHECK(IsAt(arranger.GetLooks()[0], 0, 115));
    sectors[1].marks = sectors[1].shown = { 0, 60, 20, 140 };
    Place(arranger, sectors);
    CHECK(IsAt(arranger.GetLooks()[0], 28, 92));
    CHECK(arranger.GetLooks()[0].x == 0);
    CHECK(arranger.GetLooks()[0].y == 115);
    arranger.Step(0.2f);
    CHECK(arranger.GetLooks()[0].x == 28);
    CHECK(arranger.GetLooks()[0].y == 92);
  }

  TEST_CASE("without a place it fades where it was, and it comes back the same way")
  {
    MapNameArranger arranger;
    const Sectors sectors = { Sector(1, 200, 100), Sector(2, 380, 280) };
    const Sectors covered = { sectors[0], Sector(2, 380, 280, 500) };
    Place(arranger, sectors, true);
    Place(arranger, covered);
    const MapNameLook& look = arranger.GetLooks()[0];
    CHECK(!HasPlace(look));
    CHECK(look.strength == 1.0f);
    arranger.Step(0.1f);
    CHECK(look.strength == doctest::Approx(0.5f));
    CHECK(look.x == 170);
    CHECK(look.y == 115);
    arranger.Step(0.11f);
    CHECK(look.strength == 0.0f);
    CHECK(!arranger.IsMoving());

    Place(arranger, sectors);
    CHECK(IsAt(arranger.GetLooks()[0], 170, 115));
    CHECK(arranger.GetLooks()[0].strength == 0.0f);
    arranger.Step(0.1f);
    CHECK(arranger.GetLooks()[0].strength == doctest::Approx(0.5f));
    arranger.Step(0.11f);
    CHECK(arranger.GetLooks()[0].strength == 1.0f);
    CHECK(!arranger.IsMoving());
  }

  TEST_CASE("on a map that was closed, nothing glides or fades")
  {
    MapNameArranger arranger;
    Place(arranger, { Sector(1, 200, 100), Sector(2, 100, 200) }, true);
    Place(arranger, { Sector(1, 200, 100, 21.5f), Sector(2, 100, 200, 500) }, true);
    CHECK(!arranger.IsMoving());
    CHECK(arranger.GetLooks()[0].strength == 0.0f);
    Place(arranger, { Sector(1, 200, 100, 21.5f), Sector(2, 100, 200) }, true);
    CHECK(!arranger.IsMoving());
    CHECK(arranger.GetLooks()[0].strength == 1.0f);
    CHECK(arranger.GetLooks()[0].y == 122);
  }

  TEST_CASE("if not all fit, far sectors have no name, and the one under the mouse gets its name without moving another")
  {
    // Ours is the first one, and the second is next to it. The others are far, and too close together for all their names.
    Sectors sectors = { Sector(1, 60, 60), Sector(2, 200, 60) };
    for (int i = 0; i < 12; i++)
      sectors.push_back(Sector(3 + i, 300.0f + 22 * (i % 4), 200.0f + 22 * (i / 4)));
    const Links links = { { 0, 1 }, { 1, 2 } };
    MapNameArranger arranger;
    arranger.Place(sectors, links, 0, -1, true, c_room, true);
    const std::vector<MapNameLook> before = arranger.GetLooks();
    for (size_t i = 0; i < sectors.size(); i++)
      CHECK(HasPlace(before[i]) == (i < 2));

    arranger.Place(sectors, links, 0, 2, true, c_room, false);
    const std::vector<MapNameLook> pointed = arranger.GetLooks();
    CHECK(HasPlace(pointed[2]));
    CHECK(IsAt(pointed[0], before[0].place.xMin, before[0].place.yMin));
    CHECK(IsAt(pointed[1], before[1].place.xMin, before[1].place.yMin));

    // the large map shows all that fit
    arranger.Place(sectors, links, 0, -1, false, c_room, true);
    int cShown = 0;
    for (const MapNameLook& look : arranger.GetLooks())
      cShown += HasPlace(look);
    CHECK(cShown > 3);
  }

  TEST_CASE("names never lie on each other or on a mark, and one that can stay only moves to make room for another")
  {
    std::mt19937 random(1226);
    const auto pick = [&random](int count) { return (int)(random() % count); };
    int cWrong = 0, cMadeRoom = 0;
    for (int map = 0; map < 100; map++)
    {
      Sectors sectors;
      for (int i = 0; i < 12; i++)
        sectors.push_back(Sector(i, 25.0f + 50 * pick(8), 25.0f + 50 * (i / 2), 10, 21.5f));
      MapNameArranger arranger;
      Place(arranger, sectors, true);
      for (int step = 0; step < 20; step++)
      {
        const std::vector<MapNameLook> before = arranger.GetLooks();
        MapNameSector& changed = sectors[pick(12)];
        const float reaches[] = { 10, 15.5f, 21.5f, 26.5f };
        const float reach = reaches[pick(4)];
        changed.marks = Around(changed.x, changed.y, reach);
        changed.shown = Around(changed.x, changed.y, std::max(reach, 21.5f));
        changed.ships = { changed.x + 18, changed.y - 3, changed.x + 18 + 5.6f * pick(8), changed.y + 3 };
        Place(arranger, sectors);

        const std::vector<MapNameLook>& looks = arranger.GetLooks();
        bool bMadeRoom = false;
        for (size_t i = 0; i < looks.size(); i++)
        {
          if (!HasPlace(looks[i]))
            continue;
          const NameArea& place = looks[i].place;
          cWrong += place.xMin < 0 || place.yMin < 0 || place.xMax > c_room.width || place.yMax > c_room.height;
          bool bCanStay = HasPlace(before[i]);
          for (size_t j = 0; j < looks.size(); j++)
          {
            cWrong += (i != j && HasPlace(looks[j]) && Touch(place, looks[j].place)) || Touch(place, sectors[j].marks);
            bCanStay = bCanStay && !Touch(before[i].place, sectors[j].marks) && !Touch(before[i].place, sectors[j].ships);
          }
          bMadeRoom = bMadeRoom || (bCanStay && !IsAt(looks[i], before[i].place.xMin, before[i].place.yMin));
        }
        cMadeRoom += bMadeRoom;
      }
    }
    CHECK(cWrong == 0);
    CHECK(cMadeRoom < 20);  // of 2000 changes
  }
}
