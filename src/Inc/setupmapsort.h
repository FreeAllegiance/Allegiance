#ifndef _SETUPMAPSORT_H_
#define _SETUPMAPSORT_H_

#include "setupmapgroups.h"

constexpr bool c_bSetupMapSort = true;

inline std::vector<SetupMapRow> BrowseSetupMaps(const std::vector<SetupMapRow>& maps, int group, int filter, bool byAlephs, bool enabled = c_bSetupMapSort)
{
    if (enabled && ((filter == 1 && group == 1) || (filter == 2 && group == 0)))
        return {};

    std::vector<SetupMapRow> rows = SetupMapsIn(maps, group);
    if (enabled && byAlephs)
        std::stable_sort(rows.begin(), rows.end(), [](const SetupMapRow& a, const SetupMapRow& b) {
            return a.alephs < b.alephs;
        });
    return rows;
}

inline int FindSetupVersion(const std::vector<SetupMapRow>& maps, int option, int version, bool enabled = c_bSetupMapSort)
{
    if (!enabled || option < 0 || version < 0 || version > 1)
        return -1;
    for (int i = 0; i < (int)maps.size(); ++i) {
        if (maps[i].option == option && maps[i].version == version)
            return i;
    }
    return -1;
}

#endif
