#ifndef _SETUPFEATUREPICKS_H_
#define _SETUPFEATUREPICKS_H_

#include "features.h"

constexpr bool c_bSetupFeaturePicks = true;

inline bool CanPickFeature(unsigned int changed, int index, bool canChange, bool enabled = c_bSetupFeaturePicks)
{
    if (!enabled || !canChange || index < 0 || index >= c_cFeatures)
        return false;

    return !GetFeatureInfo(index).bOfTheOneAbove
        || (index > 0 && IsFeatureOn(changed, GetFeatureInfo(index - 1).feature));
}

inline unsigned int PickFeature(unsigned int changed, int index, bool canChange, bool enabled = c_bSetupFeaturePicks)
{
    if (!CanPickFeature(changed, index, canChange, enabled))
        return changed;

    Feature feature = GetFeatureInfo(index).feature;
    return SetFeature(changed, feature, !IsFeatureOn(changed, feature));
}

inline unsigned int PickFeatureCard(unsigned int changed, int card, bool canChange, bool enabled = c_bSetupFeaturePicks)
{
    if (!enabled || !canChange || (card != 0 && card != 1))
        return changed;

    return GetFeaturesOf(card == 0 ? FeatureChoice::Classic : FeatureChoice::HeliumRun);
}

#endif
