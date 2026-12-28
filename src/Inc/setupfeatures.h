#ifndef _SETUPFEATURES_H_
#define _SETUPFEATURES_H_

#include "features.h"
#include <string>
#include <vector>

constexpr bool c_bSetupFeatures = true;

struct SetupFeatureRow
{
    int column = 0, row = 0;
    bool indent = false, on = false;
    std::string name, text;
};

inline std::vector<SetupFeatureRow> GetSetupFeatures(unsigned int changed, bool enabled = c_bSetupFeatures)
{
    std::vector<SetupFeatureRow> rows;
    if (!enabled)
        return rows;

    int next[2] = {};
    for (int i = 0; i < c_cFeatures; ++i)
    {
        const FeatureInfo& info = GetFeatureInfo(i);
        int column = info.group == FeatureGroup::WhatYouKnow ? 0 : 1;
        rows.push_back({ column, next[column]++, info.bOfTheOneAbove, IsFeatureOn(changed, info.feature), info.szName, info.szText });
    }
    return rows;
}

inline std::string SetupFeatureDetails(unsigned int changed, bool enabled = c_bSetupFeatures)
{
    std::string details;
    for (const SetupFeatureRow& row : GetSetupFeatures(changed, enabled))
        details += row.name + (row.on ? ": On<p>" : ": Off<p>");
    return details;
}

#endif
