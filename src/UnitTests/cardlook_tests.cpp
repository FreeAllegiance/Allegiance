#include "cardlook.h"
#include "doctest/doctest.h"

#include <string>

TEST_SUITE("Transparency and style on the card")
{
  TEST_CASE("map and chat in flight each have their own ground and style")
  {
    CardLook map = GetCardLook("map", false, false);
    CardLook chat = GetCardLook("chat", false, false);
    CHECK(map.ground == 0);
    CHECK(map.style == 1);
    CHECK(chat.ground == 6);
    CHECK(chat.style == 5);
  }

  TEST_CASE("weapons and cargo have separate grounds and share a style")
  {
    CardLook weapons = GetCardLook("weapons", false, false);
    CardLook cargo = GetCardLook("cargo", false, false);
    CHECK(weapons.ground == 1);
    CHECK(cargo.ground == 2);
    CHECK(weapons.style == 2);
    CHECK(cargo.style == 2);
  }

  TEST_CASE("news and tips have separate grounds and share a style")
  {
    CardLook news = GetCardLook("news", false, false);
    CardLook tips = GetCardLook("tips", false, false);
    CHECK(news.ground == 4);
    CHECK(tips.ground == 5);
    CHECK(news.style == 4);
    CHECK(tips.style == 4);
  }

  TEST_CASE("target keeps its ground in command but loses its style and cockpit setting")
  {
    CardLook target = GetCardLook("target", false, false);
    CHECK(target.ground == 3);
    CHECK(target.style == 3);
    CHECK(target.cockpit);
    CardLook command = GetCardLook("target", false, true);
    CHECK(command.ground == 3);
    CHECK(command.style == -1);
    CHECK_FALSE(command.cockpit);
  }

  TEST_CASE("only chat has a ground in the hangar and no part has a style")
  {
    for (std::string name : { "map", "chat", "weapons", "cargo", "news", "tips", "target", "unknown" }) {
      CAPTURE(name);
      CardLook look = GetCardLook(name, true, false);
      CHECK(look.ground == (name == "chat" ? 9 : -1));
      CHECK(look.style == -1);
      CHECK_FALSE(look.cockpit);
    }
  }

  TEST_CASE("unknown names and disabled cards have no settings")
  {
    for (std::string name : { "map", "chat", "weapons", "cargo", "news", "tips", "target", "unknown" }) {
      for (bool hangar : { false, true }) {
        for (bool command : { false, true }) {
          CAPTURE(name);
          CAPTURE(hangar);
          CAPTURE(command);
          CardLook look = GetCardLook(name, hangar, command, false);
          CHECK(look.ground == -1);
          CHECK(look.style == -1);
          CHECK_FALSE(look.cockpit);
        }
      }
    }
    CardLook unknown = GetCardLook("unknown", false, false);
    CHECK(unknown.ground == -1);
    CHECK(unknown.style == -1);
    CHECK_FALSE(unknown.cockpit);
  }

  TEST_CASE("no part other than target has a cockpit setting")
  {
    for (std::string name : { "map", "chat", "weapons", "cargo", "news", "tips" }) {
      CAPTURE(name);
      CHECK_FALSE(GetCardLook(name, false, false).cockpit);
      CHECK_FALSE(GetCardLook(name, false, true).cockpit);
    }
  }

  TEST_CASE("transparency rounds to the nearest percent and stays between 0 and 100")
  {
    CHECK(CardTransparency(-1.0f) == 0);
    CHECK(CardTransparency(0.0f) == 0);
    CHECK(CardTransparency(0.126f) == 13);
    CHECK(CardTransparency(0.995f) == 100);
    CHECK(CardTransparency(2.0f) == 100);
  }
}
