// Keep plain keys working while left Alt frees the pointer.
#include "holdalt.h"
#include "doctest/doctest.h"

#include <initializer_list>

TEST_SUITE("Hold Alt")
{
  const auto windowsKeys = { 0x73, 0x0D, 0x09, 0x1B, 0x20 }; // F4, Enter, Tab, Esc, Space
  const auto plainKeys = { 0x44, 0x72, 0x31, 0x79 }; // D, F3, 1, F10

  TEST_CASE("Windows keeps Alt for F4, Enter, Tab, Esc and Space")
  {
    for (int vk : windowsKeys)
      CHECK(KeepsAltForWindows(vk));
    for (int vk : plainKeys)
      CHECK_FALSE(KeepsAltForWindows(vk));
  }

  TEST_CASE("plain keys work while Alt frees the pointer")
  {
    for (int vk : plainKeys)
      CHECK(KeyWithHeldAlt(vk, -1, 7, true) == 7);
  }

  TEST_CASE("a key with its own Alt command keeps it")
  {
    CHECK(KeyWithHeldAlt(0x44, 9, 7, true) == 9);
  }

  TEST_CASE("Alt used without freeing the pointer keeps its usual meaning")
  {
    CHECK(KeyWithHeldAlt(0x44, -1, 7, false) == -1);
  }

  TEST_CASE("Windows shortcuts keep their Alt command either way")
  {
    for (int vk : windowsKeys)
      for (bool held : { false, true })
        for (int withAlt : { -1, 9 })
          CHECK(KeyWithHeldAlt(vk, withAlt, 7, held) == withAlt);
  }

  TEST_CASE("off, every key keeps its Alt command")
  {
    for (auto keys : { windowsKeys, plainKeys })
      for (int vk : keys)
        for (bool held : { false, true })
          for (int withAlt : { -1, 9 })
            for (int withoutAlt : { -1, 7 })
              CHECK(KeyWithHeldAlt(vk, withAlt, withoutAlt, held, false) == withAlt);
  }

  TEST_CASE("only keys free of Windows shortcuts and Alt commands work when enabled")
  {
    for (bool altHasOwn : { false, true })
      for (bool enabled : { false, true })
      {
        for (int vk : windowsKeys)
          CHECK_FALSE(WorksWithHeldAlt(vk, altHasOwn, enabled));
        for (int vk : plainKeys)
          CHECK(WorksWithHeldAlt(vk, altHasOwn, enabled) == (enabled && !altHasOwn));
      }
    CHECK(WorksWithHeldAlt(0x44, false));
  }
}
