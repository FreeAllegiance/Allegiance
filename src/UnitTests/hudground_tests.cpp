// Transparency: how much of space the player sees through each part of the HUD. The rules are in src/Inc/hudground.h, and
// src/WinTrek/hudgrounds.cpp calls them.
#include "hudground.h"
#include "doctest/doctest.h"

#include <set>
#include <string>

TEST_SUITE("Transparency of the HUD")
{
  TEST_CASE("at 0 a part looks as it was drawn, to the last bit, and at 100 a little of it is left")
  {
    CHECK(GetHudGroundShare(0) == 1.0f);
    CHECK(GetHudGroundShare(100) == doctest::Approx(0.05f));
    CHECK(GetHudGroundShare(50) == doctest::Approx(0.525f));
    for (int percent = 1; percent <= 100; ++percent)
      CHECK(GetHudGroundShare(percent) < GetHudGroundShare(percent - 1));
  }

  TEST_CASE("a number in config.json that no slider gives does no harm")
  {
    CHECK(ReadHudTransparency(-1) == 0);
    CHECK(ReadHudTransparency(37) == 37);
    CHECK(ReadHudTransparency(101) == 100);
    CHECK(GetHudGroundShare(-2000000000) == 1.0f);
    CHECK(GetHudGroundShare(2000000000) == GetHudGroundShare(100));
  }

  TEST_CASE("the slider for all of them shows their average, and says when they differ")
  {
    CHECK(GetHudTransparencyOfAll({}).percent == 0);
    CHECK(GetHudTransparencyOfAll({}).bSame);
    CHECK(GetHudTransparencyOfAll({ 40, 40, 40 }).percent == 40);
    CHECK(GetHudTransparencyOfAll({ 40, 40, 40 }).bSame);
    CHECK(GetHudTransparencyOfAll({ 0, 0, 100 }).percent == 33);
    CHECK_FALSE(GetHudTransparencyOfAll({ 0, 0, 100 }).bSame);
    CHECK(GetHudTransparencyOfAll({ 0, 1 }).percent == 1);
  }

  TEST_CASE("a gray slider with an older number doesn't count for the slider for all of them")
  {
    CHECK(GetHudTransparencyOfAll({ 0, 50, 50 }, { false, true, true }).bSame);
    CHECK(GetHudTransparencyOfAll({ 0, 50, 50 }, { false, true, true }).percent == 50);
    CHECK(GetHudTransparencyOfAll({ 50, 0, 50 }, { true, false, true }).bSame);
    CHECK(GetHudTransparencyOfAll({ 50, 0, 50 }, { true, false, true }).percent == 50);
    CHECK_FALSE(GetHudTransparencyOfAll({ 0, 50, 60 }, { false, true, true }).bSame);
    CHECK(GetHudTransparencyOfAll({ 0, 50, 60 }, { false, true, true }).percent == 55);
    CHECK(GetHudTransparencyOfAll({ 30, 60 }, { false, false }).bSame);
    CHECK(GetHudTransparencyOfAll({ 30, 60 }, { false, false }).percent == 0);
  }

  TEST_CASE("each part has a name, a setting and a value of its own")
  {
    std::set<std::string> settings, names, values;
    for (const HudGroundInfo& info : c_hudGrounds) {
      REQUIRE(info.szSetting);
      REQUIRE(info.szName);
      REQUIRE(info.szValue);
      settings.insert(info.szSetting);
      names.insert(info.szName);
      values.insert(info.szValue);
    }
    CHECK(settings.size() == (size_t)HudGround::Count);
    CHECK(names.size() == (size_t)HudGround::Count);
    CHECK(values.size() == (size_t)HudGround::Count);
  }

  TEST_CASE("only the Modern look of a part can be seen through")
  {
    for (bool bLiveHangar : { false, true }) {
      CHECK(HasHudGround(HudGround::Chat, true, hudModern, bLiveHangar));
      CHECK_FALSE(HasHudGround(HudGround::Chat, true, 0, bLiveHangar));
      CHECK_FALSE(HasHudGround(HudGround::Chat, false, hudModern, bLiveHangar));
      // these have no older look of their own
      CHECK(HasHudGround(HudGround::Window, true, 0, bLiveHangar));
      CHECK(HasHudGround(HudGround::Others, true, 0, bLiveHangar));
      CHECK_FALSE(HasHudGround(HudGround::Others, false, hudModern, bLiveHangar));
    }
  }

  TEST_CASE("the live hangar can be seen through in every HUD style, and the other views of the hangar never")
  {
    for (bool bModernStyle : { false, true }) {
      CHECK(HasHudGround(HudGround::Hangar, bModernStyle, 0, true));
      CHECK_FALSE(HasHudGround(HudGround::Hangar, bModernStyle, hudModern, false));
    }
  }
}
