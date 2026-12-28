#include "baselook.h"
#include "doctest/doctest.h"

TEST_SUITE("The move key in base")
{
  TEST_CASE("the chase key opens the move window only in base without a move key and with looking on")
  {
    for (bool docked : {false, true})
      for (bool hasMoveKey : {false, true})
        for (bool enabled : {false, true})
        {
          CAPTURE(docked);
          CAPTURE(hasMoveKey);
          CAPTURE(enabled);
          CHECK(ChaseKeyMoves(docked, hasMoveKey, enabled) == (docked && !hasMoveKey && enabled));
        }
  }

  TEST_CASE("the hint names the player's move key")
  {
    for (const char* looking : {"", "Xuping"})
    {
      CAPTURE(looking);
      CHECK(BaseLookHint(false, looking, "Xuping", true, "F9") == "Click a sector to look. F9 to move.");
      CHECK(BaseLookHint(false, looking, "Xuping", true, "Ctrl+T") == "Click a sector to look. Ctrl+T to move.");
    }
  }

  TEST_CASE("without a key the hint ends after the first sentence")
  {
    for (const char* looking : {"", "Xuping"})
      CHECK(BaseLookHint(false, looking, "Xuping", true, "") == "Click a sector to look.");
  }

  TEST_CASE("the default hint still names F8 at home")
  {
    CHECK(BaseLookHint(false, "", "Xuping") == "Click a sector to look. F8 to move.");
    CHECK(BaseLookHint(false, "Xuping", "Xuping") == "Click a sector to look. F8 to move.");
    CHECK(BaseLookHint(false, "Wasp", "Xuping") == "Looking at Wasp. Still in Xuping.");
    for (const char* looking : {"", "Xuping", "Wasp"})
    {
      CHECK(BaseLookHint(true, looking, "Xuping").empty());
      CHECK(BaseLookHint(false, looking, "Xuping", false).empty());
      CHECK(BaseLookHint(true, looking, "Xuping", false).empty());
    }
  }

  TEST_CASE("the key changes nothing away from home, while locked or with looking off")
  {
    for (const char* key : {"F9", "Ctrl+T", ""})
    {
      CAPTURE(key);
      CHECK(BaseLookHint(false, "Wasp", "Xuping", true, key) == "Looking at Wasp. Still in Xuping.");
      for (const char* looking : {"", "Xuping", "Wasp"})
      {
        CAPTURE(looking);
        CHECK(BaseLookHint(true, looking, "Xuping", true, key).empty());
        CHECK(BaseLookHint(false, looking, "Xuping", false, key).empty());
        CHECK(BaseLookHint(true, looking, "Xuping", false, key).empty());
      }
    }
  }
}
