// The words for a ripcord that is refused or ends early (src/Inc/ripcordanswer.h)
#include "doctest/doctest.h"
#include "ripcordanswer.h"

#include <cstring>
#include <set>
#include <string>

TEST_SUITE("What the game says about a ripcord")
{
  TEST_CASE("a ship that can ripcord is asked for at the server")
  {
    CHECK(GetRipcordRefusal(RipcordFacts()) == nullptr);
  }

  TEST_CASE("each reason to refuse has words of its own")
  {
    std::set<std::string> texts;
    const auto add = [&texts](void (*set)(RipcordFacts&)) {
      RipcordFacts facts;
      set(facts);
      const char* sz = GetRipcordRefusal(facts);
      REQUIRE(sz != nullptr);
      CHECK(strlen(sz) <= 64);
      texts.insert(sz);
    };
    add([](RipcordFacts& facts) { facts.bAboard = true; });
    add([](RipcordFacts& facts) { facts.bGhost = true; });
    add([](RipcordFacts& facts) { facts.bDocked = true; });
    add([](RipcordFacts& facts) { facts.bFlag = true; });
    add([](RipcordFacts& facts) { facts.bArtifact = true; });
    add([](RipcordFacts& facts) { facts.bShipCant = true; });
    add([](RipcordFacts& facts) { facts.bShipCant = facts.bLifepod = true; });
    CHECK(texts.size() == 7);
  }

  TEST_CASE("a pod that can ripcord isn't refused")
  {
    RipcordFacts facts;
    facts.bLifepod = true;
    CHECK(GetRipcordRefusal(facts) == nullptr);
  }

  TEST_CASE("who rides in another ship isn't told to launch")
  {
    RipcordFacts facts;
    facts.bAboard = facts.bDocked = true;
    CHECK(std::string(GetRipcordRefusal(facts)).find("ride in another ship") != std::string::npos);
  }

  TEST_CASE("the end of a ripcord always has words, and a call of the player's own comes first")
  {
    for (int bits = 0; bits < 256; ++bits) {
      CAPTURE(bits);
      RipcordEndFacts facts;
      facts.bCalledOff = (bits & 1) != 0;
      facts.bCarries = (bits & 2) != 0;
      facts.bTargetKnown = (bits & 4) != 0;
      facts.bTargetChangedSides = (bits & 8) != 0;
      facts.bTargetGone = (bits & 16) != 0;
      facts.bTargetIsShip = (bits & 32) != 0;
      facts.bLeftSector = (bits & 64) != 0;
      facts.bAboard = (bits & 128) != 0;
      const std::string text = GetRipcordEndText(facts);
      CHECK(!text.empty());
      CHECK(text.size() <= 64);
      // who rides along can't know that the pilot called it off, but does see that the ship is in another sector
      CHECK((text == "Ripcord called off.") == (facts.bCalledOff && !facts.bAboard));
      CHECK((text == "Your pilot's ripcord ended early.") == (facts.bAboard && !facts.bLeftSector));
      CHECK((text.find("another sector") != std::string::npos) == (facts.bLeftSector && (facts.bAboard || !facts.bCalledOff)));
      if (!facts.bTargetKnown && !facts.bCalledOff && !facts.bCarries && !facts.bLeftSector && !facts.bAboard)
        CHECK(text.find("can't take you") != std::string::npos);
    }
  }

  TEST_CASE("nothing to go to, and a ship without the energy, are told apart")
  {
    CHECK(std::string(GetRipcordDeniedText(true)) != GetRipcordDeniedText(false));
    CHECK(strlen(GetRipcordDeniedText(true)) <= 64);
    CHECK(strlen(GetRipcordDeniedText(false)) <= 64);
  }
}
