// The cards and switches for match rules in Game setup.
#include "setupfeaturepicks.h"
#include "doctest/doctest.h"

TEST_SUITE("Game setup feature picks")
{
  TEST_CASE("Classic turns all nine rules off and stays Classic")
  {
    unsigned int changed = PickFeatureCard(0, 0, true);
    CHECK(changed == 507u);
    for (int i = 0; i < 9; ++i)
      CHECK_FALSE(IsFeatureOn(changed, GetFeatureInfo(i).feature));
    CHECK(PickFeatureCard(changed, 0, true) == 507u);
  }

  TEST_CASE("Helium Run restores the defaults with research off")
  {
    for (unsigned int from : { 507u, 4u })
    {
      CAPTURE(from);
      unsigned int changed = PickFeatureCard(from, 1, true);
      CHECK(changed == 0u);
      CHECK_FALSE(IsFeatureOn(changed, Feature::ShadowsByResearch));
    }
  }

  TEST_CASE("Your own and unknown cards keep the current rules")
  {
    CHECK(PickFeatureCard(8, 2, true) == 8u);
    CHECK(PickFeatureCard(32, -1, true) == 32u);
    CHECK(PickFeatureCard(32, 3, true) == 32u);
  }

  TEST_CASE("each switch flips just its own bit and flips it back")
  {
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      CHECK(CanPickFeature(0, i, true));
      unsigned int changed = PickFeature(0, i, true);
      CHECK(changed == (1u << i));
      CHECK(PickFeature(changed, i, true) == 0u);
    }
  }

  TEST_CASE("turning shadows off locks research but keeps the choice")
  {
    CHECK(PickFeature(4, 1, true) == 6u);
    CHECK_FALSE(IsFeatureOn(6, Feature::ShadowsByResearch));
    CHECK_FALSE(CanPickFeature(6, 2, true));
    CHECK(PickFeature(6, 2, true) == 6u);
    unsigned int changed = PickFeature(6, 1, true);
    CHECK(changed == 4u);
    CHECK(IsFeatureOn(changed, Feature::ShadowsByResearch));
  }

  TEST_CASE("changing the last switch in Classic gives Your own")
  {
    unsigned int changed = PickFeature(507, 8, true);
    CHECK(changed == 251u);
    CHECK(GetFeatureChoice(changed) == FeatureChoice::Own);
  }

  TEST_CASE("indices outside the nine switches cannot change the rules")
  {
    for (int i : { -1, 9 })
    {
      CAPTURE(i);
      CHECK_FALSE(CanPickFeature(8, i, true));
      CHECK(PickFeature(8, i, true) == 8u);
    }
  }

  TEST_CASE("switches and presets need both permission and feature picks enabled")
  {
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      CHECK_FALSE(CanPickFeature(8, i, false));
      CHECK(PickFeature(8, i, false) == 8u);
      CHECK_FALSE(CanPickFeature(8, i, true, false));
      CHECK(PickFeature(8, i, true, false) == 8u);
    }
    for (int card : { 0, 1 })
    {
      CAPTURE(card);
      CHECK(PickFeatureCard(8, card, false) == 8u);
      CHECK(PickFeatureCard(8, card, true, false) == 8u);
    }
  }

  TEST_CASE("a switch keeps bit 31 and presets replace all bits")
  {
    CHECK(PickFeature(0x80000000u, 3, true) == 0x80000008u);
    CHECK(PickFeatureCard(0x80000000u, 0, true) == GetFeaturesOf(FeatureChoice::Classic));
    CHECK(PickFeatureCard(0x80000000u, 1, true) == GetFeaturesOf(FeatureChoice::HeliumRun));
  }
}
