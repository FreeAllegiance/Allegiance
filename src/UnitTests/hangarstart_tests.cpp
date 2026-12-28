// Hangar start: players reach the hangar before they fly. These are its two rules
// in src/Inc/hangarrules.h: which ship a player starts in, and when "Match starting" goes away. The client calls both.
#include "hangarrules.h"
#include "doctest/doctest.h"

TEST_SUITE("Hangar start")
{
  // CanStartInShip(bHasShip, bSoldHere, price, budget)

  TEST_CASE("the last-used ship is used when this base sells it and the money covers it")
  {
    CHECK(CanStartInShip(true, true, 300, 1000));
    CHECK(CanStartInShip(true, true, 0, 0));
  }

  TEST_CASE("a price of exactly the money is covered, a dollar more is not")
  {
    CHECK(CanStartInShip(true, true, 1000, 1000));
    CHECK_FALSE(CanStartInShip(true, true, 1001, 1000));
  }

  TEST_CASE("with no last-used ship the answer is no")
  {
    CHECK_FALSE(CanStartInShip(false, true, 0, 1000));
    CHECK_FALSE(CanStartInShip(false, false, 0, 1000)); // what the client passes then
  }

  TEST_CASE("a ship this base doesn't sell is not used, whatever the money")
  {
    CHECK_FALSE(CanStartInShip(true, false, 300, 1000));
    CHECK_FALSE(CanStartInShip(true, false, 0, 1000));
  }

  TEST_CASE("the default ship is the first that fits, and none if the list has no such ship")
  {
    // a list as the game's own: data() and next(), which is null after the last one
    struct Link
    {
      int   price;
      Link* pnext;
      int   data() { return price; }
      Link* next() { return pnext; }
    };
    Link last = { 500, nullptr };
    Link middle = { 200, &last };
    Link first = { 900, &middle };
    auto Costs = [](int budget) { return [budget](int price) { return price <= budget; }; };

    CHECK(FindFirstShip(&first, Costs(1000)) == &first);
    CHECK(FindFirstShip(&first, Costs(600)) == &middle);
    CHECK(FindFirstShip(&middle, Costs(200)) == &middle);
    CHECK(FindFirstShip(&last, Costs(500)) == &last);
    CHECK(FindFirstShip(&first, Costs(100)) == nullptr); // this ran past the end before
    CHECK(FindFirstShip((Link*)nullptr, Costs(1000)) == nullptr);
  }

  TEST_CASE("Launch ignores a click in the hangar's first half second")
  {
    CHECK_FALSE(TakesLaunchClick(0.0f));
    CHECK_FALSE(TakesLaunchClick(0.49f));
    CHECK(TakesLaunchClick(0.5f));
    CHECK(TakesLaunchClick(20.0f));
  }

  // StartCoverLifts(bBriefingOpen, bFlying, bHangarReady, bTimeUp)

  TEST_CASE("\"Match starting\" never lifts while the briefing is open")
  {
    CHECK_FALSE(StartCoverLifts(true, false, false, false));
    CHECK_FALSE(StartCoverLifts(true, false, true, false)); // the hangar is ready
    CHECK_FALSE(StartCoverLifts(true, false, false, true)); // the time is up
    CHECK_FALSE(StartCoverLifts(true, false, true, true));
    CHECK_FALSE(StartCoverLifts(true, true, false, false)); // the ship is flying
    CHECK_FALSE(StartCoverLifts(true, true, true, true));
  }

  TEST_CASE("with the briefing closed it lifts once the hangar is ready, the ship is flying or the time is up")
  {
    CHECK(StartCoverLifts(false, false, true, false)); // the hangar is ready
    CHECK(StartCoverLifts(false, true, false, false)); // the ship is flying
    CHECK(StartCoverLifts(false, false, false, true)); // the time is up
    CHECK(StartCoverLifts(false, true, true, true));
  }

  TEST_CASE("with the briefing closed and none of those, it stays")
  {
    CHECK_FALSE(StartCoverLifts(false, false, false, false));
  }
}
