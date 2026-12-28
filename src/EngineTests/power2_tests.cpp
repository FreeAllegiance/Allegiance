// CVRAMManager::GetPower2 (src/engine/VRAMManager.cpp): the size a texture gets, a power of 2.
#include <VRAMManager.h>
#include "doctest/doctest.h"

TEST_SUITE("GetPower2")
{
  TEST_CASE("a power of 2 stays as it is")
  {
    for (uint32_t bit = 0; bit < 32; bit++)
      CHECK(CVRAMManager::Get()->GetPower2(1u << bit) == 1u << bit);
  }

  TEST_CASE("anything else goes up to the next power of 2")
  {
    CHECK(CVRAMManager::Get()->GetPower2(3) == 4);
    CHECK(CVRAMManager::Get()->GetPower2(5) == 8);
    CHECK(CVRAMManager::Get()->GetPower2(127) == 128);
    CHECK(CVRAMManager::Get()->GetPower2(129) == 256);
    CHECK(CVRAMManager::Get()->GetPower2(800) == 1024);
    CHECK(CVRAMManager::Get()->GetPower2(1025) == 2048);
  }

  TEST_CASE("0 gives 1")
  {
    CHECK(CVRAMManager::Get()->GetPower2(0) == 1);
  }
}
