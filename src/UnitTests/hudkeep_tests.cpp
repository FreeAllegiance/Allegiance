#include "hudkeep.h"
#include "doctest/doctest.h"

static void CheckBadWantedSize(const std::string& text)
{
  CAPTURE(text);
  WantedSize size = { 85, 120 };
  CHECK_FALSE(ReadWantedSize(text, size));
  CHECK(size.wide == 85);
  CHECK(size.high == 120);
}

TEST_SUITE("What Your screen and the gear card keep")
{
  TEST_CASE("with settings closed empty parts need both the pointer and a loose layout")
  {
    CHECK(ShowsEmptyParts(true, true, false));
    CHECK_FALSE(ShowsEmptyParts(true, false, false));
    CHECK_FALSE(ShowsEmptyParts(false, true, false));
    CHECK_FALSE(ShowsEmptyParts(false, false, false));
  }

  TEST_CASE("opening a card or Your screen always shows empty parts")
  {
    CHECK(ShowsEmptyParts(false, false, true));
    CHECK(ShowsEmptyParts(false, true, true));
    CHECK(ShowsEmptyParts(true, false, true));
    CHECK(ShowsEmptyParts(true, true, true));
  }

  TEST_CASE("Mine keeps the old width key and adds a height key on each screen")
  {
    for (int screen : { 0, 1, 2 }) {
      const std::string key = MineSizeKey(screen, "team list");
      CHECK(KeptSizeKey(KeptLook::Mine, screen, "team list", false) == key);
      CHECK(KeptSizeKey(KeptLook::Mine, screen, "team list", true) == key + "_high");
    }
  }

  TEST_CASE("Before changes only the start of the key")
  {
    CHECK(KeptSizeKey(KeptLook::Before, 0, "team list", false) == "HudBeforeFlight_team_list");
    CHECK(KeptSizeKey(KeptLook::Before, 1, "team list", true) == "HudBeforeCommand_team_list_high");
    CHECK(KeptSizeKey(KeptLook::Before, 2, "HudMine", true) == "HudBeforeHangar_HudMine_high");
  }

  TEST_CASE("a wrong screen or missing part has no key")
  {
    for (KeptLook look : { KeptLook::Mine, KeptLook::Before }) {
      for (bool high : { false, true }) {
        CHECK(KeptSizeKey(look, -1, "team list", high).empty());
        CHECK(KeptSizeKey(look, 3, "team list", high).empty());
        CHECK(KeptSizeKey(look, 0, "", high).empty());
      }
    }
  }

  TEST_CASE("with no parts only a matching Classic lights up")
  {
    for (HudStart look : { HudStart::Pilot, HudStart::Commander, HudStart::Classic }) {
      const HudStartValues start = GetHudStart(look);
      CHECK(LightsHudStart(start, start.style, {}, start.bars, start.grounds) == (look == HudStart::Classic));
    }
    const HudStartValues classic = GetHudStart(HudStart::Classic);
    CHECK_FALSE(LightsHudStart(classic, 6, {}, 100, classic.grounds));
    CHECK_FALSE(LightsHudStart(classic, 0, {}, 99, classic.grounds));
    CHECK_FALSE(LightsHudStart(classic, 0, {}, 100, {}));
  }

  TEST_CASE("with parts each starting look lights up when all values match")
  {
    for (HudStart look : { HudStart::Pilot, HudStart::Commander, HudStart::Classic }) {
      const HudStartValues start = GetHudStart(look);
      CHECK(LightsHudStart(start, start.style, { start.size, start.size }, start.bars, start.grounds));
    }
    const HudStartValues disabled = GetHudStart(HudStart::Pilot, false);
    CHECK_FALSE(LightsHudStart(disabled, -1, { 0 }, 0, {}));
  }

  TEST_CASE("one changed part, style, bar size or ground keeps Commander dark")
  {
    const HudStartValues start = GetHudStart(HudStart::Commander);
    CHECK_FALSE(LightsHudStart(start, 6, { 75, 76 }, 70, start.grounds));
    CHECK_FALSE(LightsHudStart(start, 0, { 75 }, 70, start.grounds));
    CHECK_FALSE(LightsHudStart(start, 6, { 75 }, 71, start.grounds));
    std::vector<int> grounds = start.grounds;
    grounds.back() = 11;
    CHECK_FALSE(LightsHudStart(start, 6, { 75 }, 70, grounds));
  }

  TEST_CASE("a width above or below 100 always counts as a change")
  {
    for (bool hasHigh : { false, true }) {
      CHECK_FALSE(PartDiffers(100, 100, hasHigh));
      CHECK(PartDiffers(99, 100, hasHigh));
      CHECK(PartDiffers(101, 100, hasHigh));
    }
  }

  TEST_CASE("height counts only for a part with its own height")
  {
    CHECK_FALSE(PartDiffers(100, 99, false));
    CHECK_FALSE(PartDiffers(100, 101, false));
    CHECK(PartDiffers(100, 99, true));
    CHECK(PartDiffers(100, 101, true));
  }

  TEST_CASE("the wanted width comes first and both limits can be saved")
  {
    CHECK(WriteWantedSize({ 60, 250 }) == "60 250");
    CHECK(WriteWantedSize({ 250, 60 }) == "250 60");
    CHECK(WriteWantedSize({ 103, 87 }) == "103 87");
  }

  TEST_CASE("reading a wanted size restores both numbers including the limits")
  {
    WantedSize size;
    CHECK(size.wide == 0);
    CHECK(size.high == 0);
    CHECK(ReadWantedSize("250 60", size));
    CHECK(size.wide == 250);
    CHECK(size.high == 60);
    CHECK(ReadWantedSize("60 250", size));
    CHECK(size.wide == 60);
    CHECK(size.high == 250);
    CHECK(ReadWantedSize("103 87", size));
    CHECK(size.wide == 103);
    CHECK(size.high == 87);
  }

  TEST_CASE("missing, extra or broken numbers leave the wanted size alone")
  {
    CheckBadWantedSize("");
    CheckBadWantedSize("100");
    CheckBadWantedSize("100 110 120");
    CheckBadWantedSize("abc 110");
    CheckBadWantedSize("100 110x");
    CheckBadWantedSize("100 110.5");
    CheckBadWantedSize("100,110");
    CheckBadWantedSize("100+110");
  }

  TEST_CASE("a width or height outside 60 through 250 cannot be saved or read")
  {
    CHECK(WriteWantedSize({ 59, 100 }).empty());
    CHECK(WriteWantedSize({ 251, 100 }).empty());
    CHECK(WriteWantedSize({ 100, 59 }).empty());
    CHECK(WriteWantedSize({ 100, 251 }).empty());
    CheckBadWantedSize("59 100");
    CheckBadWantedSize("251 100");
    CheckBadWantedSize("100 59");
    CheckBadWantedSize("100 251");
  }
}
