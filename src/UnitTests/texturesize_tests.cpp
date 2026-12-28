// The texture size the game starts with (TEX-02). The rule is in src/Inc/texturesize.h and the video settings call it.
// Levels: 0 is 256 pixels, 1 is 512, 2 is 1,024 and 3 is 2,048. The game's default is 3; the converter and model editor use 0.
#include "texturesize.h"
#include "doctest/doctest.h"

TEST_SUITE("Texture size")
{
  static const int c_defaults[] = { 0, 3 };
  static const int c_saved[] = { -1, 0, 1, 2, 3, 4, 7, 1000 };

  TEST_CASE("a player who picked a size keeps it")
  {
    for (int levelDefault : c_defaults)
    {
      CAPTURE(levelDefault);
      CHECK(GetTextureSizeLevel(0, levelDefault) == 0); // 256
      CHECK(GetTextureSizeLevel(1, levelDefault) == 1); // 512
      CHECK(GetTextureSizeLevel(2, levelDefault) == 2); // 1,024
      CHECK(GetTextureSizeLevel(3, levelDefault) == 3); // 2,048
    }
  }

  TEST_CASE("a saved level that is too large becomes 2,048 pixels")
  {
    for (int levelDefault : c_defaults)
    {
      CAPTURE(levelDefault);
      CHECK(GetTextureSizeLevel(4, levelDefault) == 3);
      CHECK(GetTextureSizeLevel(7, levelDefault) == 3);
      CHECK(GetTextureSizeLevel(1000, levelDefault) == 3);
    }
  }

  TEST_CASE("a negative saved level becomes the default")
  {
    CHECK(GetTextureSizeLevel(-1, 0) == 0);
    CHECK(GetTextureSizeLevel(-1, 3) == 3);
  }

  TEST_CASE("no saved level asks for more than 2,048 pixels")
  {
    for (int levelDefault : c_defaults)
      for (int levelSaved : c_saved)
      {
        CAPTURE(levelDefault);
        CAPTURE(levelSaved);
        CHECK((256 << GetTextureSizeLevel(levelSaved, levelDefault)) <= 2048);
      }
  }
}
