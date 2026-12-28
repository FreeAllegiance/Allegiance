#ifndef _SETUPMAPSOURCE_H_
#define _SETUPMAPSOURCE_H_

#include "setupmapgroups.h"
#include <vector>

constexpr bool c_bSetupMapSource = true;
enum class MapSource { Classic, Modern };

inline std::vector<SetupMapRow> MapsFrom(const std::vector<SetupMapRow>& maps, MapSource source, bool enabled = c_bSetupMapSource)
{
    if (!enabled)
        return maps;

    std::vector<SetupMapRow> rows;
    for (const SetupMapRow& row : maps)
        if (row.modern == (source == MapSource::Modern))
            rows.push_back(row);
    return rows;
}

inline MapSource SourceOf(const std::vector<SetupMapRow>& maps, int option, bool enabled = c_bSetupMapSource)
{
    if (!enabled || option < 0)
        return MapSource::Classic;
    for (const SetupMapRow& row : maps)
        if (row.option == option && row.modern)
            return MapSource::Modern;
    return MapSource::Classic;
}

inline bool HasSource(const std::vector<SetupMapRow>& maps, MapSource source, bool enabled = c_bSetupMapSource)
{
    if (!enabled)
        return false;
    for (const SetupMapRow& row : maps)
        if (row.modern == (source == MapSource::Modern))
            return true;
    return false;
}

inline bool ShowsVersions(const std::vector<SetupMapRow>& maps, int option)
{
    if (option < 0)
        return false;
    for (const SetupMapRow& row : maps)
        if (row.option == option && (row.version == 0 || row.version == 1))
            return true;
    return false;
}

#endif
