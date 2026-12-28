// The windows that open from the newer home screen: which servers on the local network show, and what can be typed to sign in.
// The rules are in src/Inc/homerules.h, and src/WinTrek/homewindows.cpp uses them.
#include "homerules.h"
#include "doctest/doctest.h"

static LanServer MakeServer(unsigned char id, const char* szName, int cPlayers, int cMaxPlayers)
{
  LanServer server{};
  server.id[15] = id;
  server.strName = szName;
  server.cPlayers = cPlayers;
  server.cMaxPlayers = cMaxPlayers;
  return server;
}

TEST_SUITE("Home windows") {
  TEST_CASE("The servers show by name, and capitals don't matter") {
    const auto shown = GetShownLanServers({ MakeServer(1, "test range", 1, 4), MakeServer(2, "Office lunch", 7, 20), MakeServer(3, "garage game", 4, 10) });
    REQUIRE(shown.size() == 3);
    CHECK(shown[0].strName == "garage game");
    CHECK(shown[1].strName == "Office lunch");
    CHECK(shown[2].strName == "test range");
  }

  TEST_CASE("A server that answers more than once shows once") {
    const auto shown = GetShownLanServers({ MakeServer(1, "Garage game", 4, 10), MakeServer(1, "Garage game", 4, 10), MakeServer(2, "Garage game", 0, 10) });
    CHECK(shown.size() == 2);
  }

  TEST_CASE("Games for one player and servers of the lobby don't show") {
    CHECK(GetShownLanServers({ MakeServer(1, "Alone", 1, 1), MakeServer(2, "Lobby", 0, 1000), MakeServer(3, "None", 0, 0) }).empty());
    CHECK(GetShownLanServers({ MakeServer(1, "Two", 0, 2), MakeServer(2, "Many", 0, 999) }).size() == 2);
    CHECK(GetShownLanServers({}).empty());
  }

  TEST_CASE("A new search keeps the chosen server, or chooses the first") {
    const auto shown = GetShownLanServers({ MakeServer(1, "A", 0, 10), MakeServer(2, "B", 0, 10) });
    const LanServer before = MakeServer(2, "the old name", 0, 10);
    const LanServer gone = MakeServer(9, "A", 0, 10);
    CHECK(GetChosenLanServer(shown, nullptr) == 0);
    CHECK(GetChosenLanServer(shown, &before) == 1);
    CHECK(GetChosenLanServer(shown, &gone) == 0);
    CHECK(GetChosenLanServer({}, &before) == -1);
  }

  TEST_CASE("Letters go to the end, up to the longest length") {
    CHECK(GetTypedText("Halcyo", 'n', 24) == "Halcyon");
    CHECK(GetTypedText("Halcyon", 'x', 7) == "Halcyon");
    CHECK(GetTypedText("", 0xe9, 24) == "\xe9");
  }

  TEST_CASE("Backspace takes one letter away, and other keys do nothing") {
    CHECK(GetTypedText("Halcyon", 8, 7) == "Halcyo");
    CHECK(GetTypedText("", 8, 24) == "");
    for (int key : { 0, 9, 13, 27, 31, 127, 256 })
      CHECK(GetTypedText("Halcyon", key, 24) == "Halcyon");
  }

  TEST_CASE("Nobody signs in without a name, or with a space in front of it") {
    CHECK(CanSignInAs("Halcyon"));
    CHECK(CanSignInAs("A b"));
    CHECK_FALSE(CanSignInAs(""));
    CHECK_FALSE(CanSignInAs(" Halcyon"));
  }

  TEST_CASE("A CD key is in capitals and has no spaces") {
    CHECK(GetCDKeyText("abcd-12 ef ") == "ABCD-12EF");
    CHECK(GetCDKeyText("   ") == "");
  }

  TEST_CASE("An update says which file it is at, and never one after the last") {
    CHECK(GetUpdateFileText("hull.mdl", 3, 12) == "File 3 of 12: hull.mdl");
    CHECK(GetUpdateFileText("hull.mdl", 13, 12) == "File 13 of 13: hull.mdl");
  }

  TEST_CASE("The time left is in whole minutes, rounded up") {
    CHECK(GetUpdateTimeText(0) == "About a minute left");
    CHECK(GetUpdateTimeText(60) == "About a minute left");
    CHECK(GetUpdateTimeText(61) == "About 2 minutes left");
    CHECK(GetUpdateTimeText(600) == "About 10 minutes left");
  }
}
