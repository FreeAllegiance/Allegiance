#ifndef _SETUPMAPGROUPS_H_
#define _SETUPMAPGROUPS_H_

#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

constexpr bool c_bSetupMapGroups = true;
constexpr int c_lastSmallMap = 8;

struct SetupMapRow
{
    int option = -1;    // position in m_items[m_pcomboMapType]
    int version = -1;   // size 0 or 1, or -1 for a fixed file
    int sectors = 0;
    int alephs = 0;
    std::string name;
    bool available = true;
    bool modern = false;    // the game draws it itself
};

inline int SetupMapGroup(int sectors)
{
    return sectors < 1 ? -1 : sectors <= c_lastSmallMap ? 0 : 1;
}

inline std::vector<SetupMapRow> SetupMapsIn(const std::vector<SetupMapRow>& maps, int group, bool enabled = c_bSetupMapGroups)
{
    std::vector<SetupMapRow> rows;
    if (!enabled || group < 0 || group > 1)
        return rows;

    for (const SetupMapRow& row : maps) {
        if (SetupMapGroup(row.sectors) == group && row.alephs >= 0 && row.option >= 0 && row.version >= -1 && row.version <= 1)
            rows.push_back(row);
    }
    std::sort(rows.begin(), rows.end(), [](const SetupMapRow& a, const SetupMapRow& b) {
        return std::tie(a.sectors, a.alephs, a.option, a.version) < std::tie(b.sectors, b.alephs, b.option, b.version);
    });
    return rows;
}

inline bool IsSetupMap(const SetupMapRow& row, int option, int version)
{
    return row.option == option && (row.version == -1 || row.version == version);
}

#endif
