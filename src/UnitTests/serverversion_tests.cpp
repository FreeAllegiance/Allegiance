// Which servers let this version of the game in, and what everybody else is told. The rules are in src/Inc/serverversion.h. The server
// (FedSrv.CPP, fsmission.cpp) and both home screens (introscreen.cpp, gamescreen.cpp) use them.
#include "serverversion.h"
#include "doctest/doctest.h"

namespace {
  // Of the lobby's ServerCoreInfo, only what the rule reads
  struct ListedServer
  {
    char szName[25];
    char szLocation[13];
  };

  const size_t c_cbLocation = sizeof(ListedServer::szLocation); // c_cbFileName in the game

  bool Has(const char* szText, const char* szPart)
  {
    return szText && strstr(szText, szPart) != nullptr;
  }
}

TEST_SUITE("Server version") {
  TEST_CASE("The number stands behind the text, and can be read again") {
    CHECK(MarkMessageVersion("unknown", 234, c_cbLocation) == "unknown v234");
    CHECK(MarkMessageVersion("1.9.0.1040158", 234, 64) == "1.9.0.1040158 v234");
    CHECK(GetMarkedMessageVersion("unknown v234") == 234);
    CHECK(GetMarkedMessageVersion("1.9.0.1040158 v234") == 234);
  }

  TEST_CASE("A long location is cut, never the number") {
    // the lobby has room for 12 letters
    CHECK(MarkMessageVersion("Northern Virginia", 234, c_cbLocation) == "Norther v234");
    CHECK(MarkMessageVersion("US East 2 test", 234, c_cbLocation) == "US East v234");
    CHECK(MarkMessageVersion("Frankfurt", 1234, c_cbLocation) == "Frankf v1234");
    for (const char* szLocation : { "", " ", "a", "exactly", "exactly8", "123456789012", "1234567890123" }) {
      const std::string strMarked = MarkMessageVersion(szLocation, 234, c_cbLocation);
      CAPTURE(strMarked);
      CHECK(strMarked.size() < c_cbLocation);
      CHECK(GetMarkedMessageVersion(strMarked.c_str()) == 234);
    }
  }

  TEST_CASE("A server without a location only has the number") {
    CHECK(MarkMessageVersion("", 234, c_cbLocation) == "v234");
    CHECK(MarkMessageVersion(nullptr, 234, c_cbLocation) == "v234");
    CHECK(GetMarkedMessageVersion("v234") == 234);
  }

  TEST_CASE("What standard servers say isn't a number of ours") {
    for (const char* szText : { "", " ", "unknown", "Virginia", "1.9.0.1040158", "1.2.3.4", "234", " 234", "Rev234", "Tel Aviv234", "v", "v ",
        "v234 ", "v234b", "V234", "v1234567", "Texas v 234" }) {
      CAPTURE(szText);
      CHECK(GetMarkedMessageVersion(szText) == 0);
    }
    CHECK(GetMarkedMessageVersion(nullptr) == 0);
  }

  TEST_CASE("A game on a server with our version can be joined") {
    CHECK(GetOtherVersionText("1.9.0.1040158 v234", 234) == nullptr);
  }

  TEST_CASE("A game on a standard server says how to get there, and what works here") {
    for (const char* szServer : { "1.9.0.1040158", "", (const char*)nullptr }) {
      const char* const szText = GetOtherVersionText(szServer, 234);
      CHECK(Has(szText, "standard version"));
      CHECK(Has(szText, "Properties, then Betas"));
      CHECK(Has(szText, "Training"));
    }
  }

  TEST_CASE("A game on another one of our servers says who is behind") {
    CHECK(Has(GetOtherVersionText("1.9.0.1 v235", 234), "Restart Steam"));
    CHECK(Has(GetOtherVersionText("1.9.0.1 v233", 234), "older version"));
  }

  TEST_CASE("A new game only goes to servers with our version, in the lobby's order") {
    const ListedServer servers[] = {
      { "standard one", "Virginia" }, { "ours", "Texas v234" }, { "older", "Texas v233" }, { "standard two", "unknown" }, { "also ours", "v234" } };
    const auto usable = GetServersOfVersion(servers, 5, 234);
    REQUIRE(usable.size() == 2);
    CHECK(std::string(usable[0].szName) == "ours");
    CHECK(std::string(usable[1].szName) == "also ours");
  }

  TEST_CASE("without a lobby address the player reads that training still works")
  {
    const std::string strText = GetNoLobbyText();
    CHECK(strText.find("Training works") != std::string::npos);
    CHECK(strText != GetNoServerText());
  }

  TEST_CASE("With only standard servers in the lobby, or none, there is nowhere to create a game") {
    const ListedServer servers[] = { { "standard one", "Virginia" }, { "standard two", "unknown" } };
    CHECK(GetServersOfVersion(servers, 2, 234).empty());
    CHECK(GetServersOfVersion(servers, 0, 234).empty());
    CHECK(GetServersOfVersion((const ListedServer*)nullptr, 0, 234).empty());
    CHECK(Has(GetNoServerText(), "Training"));
  }

  TEST_CASE("A player with an older game is told where to get this one") {
    for (int versionPlayer : { 0, 216, 219, 233 }) {
      const char* const szText = GetVersionRefusal(versionPlayer, 234);
      CHECK(Has(szText, "Properties, then Betas"));
      CHECK(Has(szText, "experimental"));
      // our own game finds the reason by these words: WinTrekClient::GetServerRefusalMessage
      CHECK(Has(szText, "has a newer version than you"));
      CHECK_FALSE(Has(szText, "is out-of-date"));
    }
  }

  TEST_CASE("A player with a newer game isn't told to change theirs") {
    const char* const szText = GetVersionRefusal(235, 234);
    CHECK(Has(szText, "is out-of-date"));
    CHECK_FALSE(Has(szText, "has a newer version than you"));
    CHECK_FALSE(Has(szText, "Betas"));
  }

  TEST_CASE("What a server says fits in the 350 bytes that it always had") {
    CHECK(strlen(GetVersionRefusal(219, 234)) < 350);
    CHECK(strlen(GetVersionRefusal(235, 234)) < 350);
  }
}
