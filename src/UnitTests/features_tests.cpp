// The rules the host picks for everyone in Game setup.
#include "features.h"
#include "doctest/doctest.h"

#include <string>

static const FeatureInfo c_vFeatures[] =
{
  { Feature::Radar3D, FeatureGroup::WhatYouKnow, "Radar in 3D", "Every radar shown as a real shape", true, false },
  { Feature::RadarShadows, FeatureGroup::WhatYouKnow, "Asteroids cast radar shadows", "What hides behind a rock stays hidden", true, false },
  { Feature::ShadowsByResearch, FeatureGroup::WhatYouKnow, "as something you research", "Off: everyone has it from the start", false, true },
  { Feature::TargetSignature, FeatureGroup::WhatYouKnow, "Signature of your target", "Shown when you can see the ship", true, false },
  { Feature::FogOnGround, FeatureGroup::WhatYouKnow, "Fog on the ground", "What your side can't see is dark", true, false },
  { Feature::LaunchDoor, FeatureGroup::WhatYouCanDo, "Pick your launch door", "Click a door before you launch", true, false },
  { Feature::HangarCount, FeatureGroup::WhatYouCanDo, "Three, two, one", "Everyone in the hangar first", true, false },
  { Feature::RideWithDrone, FeatureGroup::WhatYouCanDo, "Ride out of base with a drone", "Watch your ship from the map", true, false },
  { Feature::FlyFromSmallWindow, FeatureGroup::WhatYouCanDo, "Fly from the small window", "Keep flying while you're on the map", true, false }
};

static const unsigned int c_known = (1u << 9) - 1;
static const unsigned int c_shadows = 1u << 1;
static const unsigned int c_research = 1u << 2;
static const unsigned int c_classic = c_known ^ c_research;

static void CheckEntry(int number, int expected)
{
  CAPTURE(number);
  const FeatureInfo& info = GetFeatureInfo(number);
  const FeatureInfo& entry = c_vFeatures[expected];
  CHECK(int(info.feature) == expected);
  CHECK(info.feature == entry.feature);
  CHECK(info.group == entry.group);
  CHECK(info.bHeliumRun == entry.bHeliumRun);
  CHECK(info.bOfTheOneAbove == entry.bOfTheOneAbove);
  CHECK(std::string(info.szName ? info.szName : "") == entry.szName);
  CHECK(std::string(info.szText ? info.szText : "") == entry.szText);
}

TEST_SUITE("Game features")
{
  TEST_CASE("the nine entries in Game setup, in order")
  {
    CHECK(c_cFeatures == 9);
    for (int i = 0; i < 9; ++i)
      CheckEntry(i, i);
    CheckEntry(-100, 0);
    CheckEntry(-1, 0);
    CheckEntry(9, 8);
    CheckEntry(100, 8);
  }

  TEST_CASE("zero is Helium Run, with everything but research on")
  {
    CHECK(GetFeaturesOf(FeatureChoice::HeliumRun) == 0u);
    CHECK(GetFeaturesOf(FeatureChoice::Own) == 0u);
    CHECK(GetFeatureChoice(0) == FeatureChoice::HeliumRun);
    CHECK(GetFeaturesText(0) == "Helium Run");
    for (const FeatureInfo& entry : c_vFeatures)
      CHECK(IsFeatureOn(0, entry.feature) == entry.bHeliumRun);
  }

  TEST_CASE("Classic has every rule off, even with research still picked")
  {
    CHECK(GetFeaturesOf(FeatureChoice::Classic) == c_classic);
    for (unsigned int changed : { c_classic, c_known, ~0u })
    {
      CAPTURE(changed);
      for (const FeatureInfo& entry : c_vFeatures)
        CHECK_FALSE(IsFeatureOn(changed, entry.feature));
      CHECK(GetFeatureChoice(changed) == FeatureChoice::Classic);
      CHECK(GetFeaturesText(changed) == "Classic");
    }
  }

  TEST_CASE("every rule on")
  {
    for (const FeatureInfo& entry : c_vFeatures)
      CHECK(IsFeatureOn(c_research, entry.feature));
    CHECK(GetFeatureChoice(c_research) == FeatureChoice::Own);
    CHECK(GetFeaturesText(c_research) == "with radar shadows as something you research");
  }

  TEST_CASE("turning shadows off keeps the research switch where it was")
  {
    unsigned int changed = SetFeature(0, Feature::ShadowsByResearch, true);
    CHECK(IsFeatureOn(changed, Feature::ShadowsByResearch));
    changed = SetFeature(changed, Feature::RadarShadows, false);
    CHECK(changed == (c_research | c_shadows));
    CHECK_FALSE(IsFeatureOn(changed, Feature::ShadowsByResearch));
    CHECK(GetFeaturesText(changed) == "without Asteroids cast radar shadows");
    changed = SetFeature(changed, Feature::RadarShadows, true);
    CHECK(IsFeatureOn(changed, Feature::ShadowsByResearch));
  }

  TEST_CASE("each switch changes just its own bit, and only once")
  {
    for (unsigned int changed : { 0u, c_known, 0x155u, ~0u })
    {
      for (int i = 0; i < 9; ++i)
      {
        CAPTURE(changed);
        CAPTURE(i);
        const FeatureInfo& entry = c_vFeatures[i];
        const unsigned int bit = 1u << i;
        for (bool on : { false, true })
        {
          unsigned int result = SetFeature(changed, entry.feature, on);
          unsigned int expected = on == entry.bHeliumRun ? changed & ~bit : changed | bit;
          CHECK(result == expected);
          CHECK(SetFeature(result, entry.feature, on) == result);
        }
      }
    }
  }

  TEST_CASE("the log lists missing rules in screen order, then research")
  {
    const unsigned int changed = (1u << 6) | (1u << 0) | (1u << 8);
    CHECK(GetFeaturesText(changed) == "without Radar in 3D, Three, two, one, Fly from the small window");
    CHECK(GetFeaturesText(changed | c_research) ==
      "without Radar in 3D, Three, two, one, Fly from the small window, with radar shadows as something you research");
  }

  TEST_CASE("the server drops only bits with no entry")
  {
    CHECK(KeepKnownFeatures(~0u) == c_known);
    CHECK(KeepKnownFeatures(~c_known) == 0u);
    CHECK(KeepKnownFeatures(0x80000155u) == 0x155u);
  }

  TEST_CASE("all 512 combinations go by what is on, with or without unknown bits")
  {
    for (unsigned int changed = 0; changed <= c_known; ++changed)
    {
      unsigned int on = c_classic ^ changed;
      if (!(on & c_shadows))
        on &= ~c_research;

      FeatureChoice choice = FeatureChoice::Own;
      std::string text;
      if (!on)
      {
        choice = FeatureChoice::Classic;
        text = "Classic";
      }
      else if (on == c_classic)
      {
        choice = FeatureChoice::HeliumRun;
        text = "Helium Run";
      }
      else
      {
        for (int i = 0; i < 9; ++i)
        {
          if (c_vFeatures[i].bHeliumRun && !(on & (1u << i)))
          {
            text += text.empty() ? "without " : ", ";
            text += c_vFeatures[i].szName;
          }
        }
        if (on & c_research)
        {
          if (!text.empty())
            text += ", ";
          text += "with radar shadows as something you research";
        }
      }

      for (unsigned int bits : { changed, changed | ~c_known })
      {
        CAPTURE(bits);
        CHECK(KeepKnownFeatures(bits) == changed);
        CHECK(GetFeatureChoice(bits) == choice);
        CHECK(GetFeaturesText(bits) == text);
        for (int i = 0; i < 9; ++i)
        {
          CAPTURE(i);
          CHECK(IsFeatureOn(bits, c_vFeatures[i].feature) == bool(on & (1u << i)));
        }
      }
    }
  }
}
