#include "playerclick.h"
#include "doctest/doctest.h"

TEST_SUITE("Player click")
{
  const PlayerFacts teammate = {true, true, false, true, true, true, true, false, false};

  static void CheckChoices(const PlayerFacts& facts, bool order, bool money, bool follow,
                           bool message, bool mute)
  {
    CHECK(CanChoosePlayer(PlayerChoice::order, facts) == order);
    CHECK(CanChoosePlayer(PlayerChoice::money, facts) == money);
    CHECK(CanChoosePlayer(PlayerChoice::follow, facts) == follow);
    CHECK(CanChoosePlayer(PlayerChoice::message, facts) == message);
    CHECK(CanChoosePlayer(PlayerChoice::mute, facts) == mute);
    CHECK_FALSE(CanChoosePlayer(PlayerChoice(0), facts));
    CHECK_FALSE(CanChoosePlayer(PlayerChoice(6), facts));
  }

  TEST_CASE("the player menu starts on")
  {
    CHECK(c_bPlayerClick);
  }

  TEST_CASE("the player menu fits the 1920 by 1080 cockpit")
  {
    const FlightBox box = GetPlayerBox(1920, 1080);
    CHECK(box.x == 1586);
    CHECK(box.y == 520);
    CHECK(box.width == 300);
    CHECK(box.height == 264);
  }

  TEST_CASE("the player menu fits the 960 by 540 cockpit")
  {
    const FlightBox box = GetPlayerBox(960, 540);
    CHECK(box.x == 793);
    CHECK(box.y == 260);
    CHECK(box.width == 150);
    CHECK(box.height == 132);
  }

  TEST_CASE("the player menu stays on the right at 2560 by 1080")
  {
    CHECK(GetPlayerBox(2560, 1080).x == 2226);
  }

  TEST_CASE("the player menu takes no room when off")
  {
    const FlightBox box = GetPlayerBox(1920, 1080, false);
    CHECK(box.x == 0);
    CHECK(box.y == 0);
    CHECK(box.width == 0);
    CHECK(box.height == 0);
  }

  TEST_CASE("all five choices work for a teammate")
  {
    CheckChoices(teammate, true, true, true, true, true);
  }

  TEST_CASE("no choice works when the menu is off")
  {
    for (int i = 0; i <= 6; ++i)
      CHECK_FALSE(CanChoosePlayer(PlayerChoice(i), teammate, false));
  }

  TEST_CASE("only another live human can be chosen")
  {
    PlayerFacts facts = teammate;
    SUBCASE("no longer live") { facts.live = false; }
    SUBCASE("not human") { facts.human = false; }
    SUBCASE("ourselves") { facts.self = true; }
    CheckChoices(facts, false, false, false, false, false);
  }

  TEST_CASE("another side rules out orders and donation controls money")
  {
    PlayerFacts facts = teammate;
    facts.ownSide = false;
    CheckChoices(facts, false, true, true, true, true);
    facts.donate = false;
    CheckChoices(facts, false, false, true, true, true);
  }

  TEST_CASE("only follow needs a player seen here and a map that can follow")
  {
    PlayerFacts facts = teammate;
    SUBCASE("not seen here") { facts.seenHere = false; }
    SUBCASE("map cannot follow") { facts.map = false; }
    CheckChoices(facts, true, true, false, true, true);
  }

  TEST_CASE("while busy only money and mute work")
  {
    PlayerFacts facts = teammate;
    facts.busy = true;
    CheckChoices(facts, false, true, false, false, true);
  }

  TEST_CASE("muting changes only the last label")
  {
    const char* labels[] = {"Give an order", "Give money", "Follow on the map", "Message", "Mute"};
    for (int i = 1; i <= 5; ++i)
    {
      CHECK(PlayerChoiceText(PlayerChoice(i), false) == labels[i - 1]);
      CHECK(PlayerChoiceText(PlayerChoice(i), true) == (i == 5 ? "Unmute" : labels[i - 1]));
    }
  }

  TEST_CASE("unknown choices have no label")
  {
    CHECK(PlayerChoiceText(PlayerChoice(0), false).empty());
    CHECK(PlayerChoiceText(PlayerChoice(6), false).empty());
    CHECK(PlayerChoiceText(PlayerChoice(0), true).empty());
    CHECK(PlayerChoiceText(PlayerChoice(6), true).empty());
  }
}
