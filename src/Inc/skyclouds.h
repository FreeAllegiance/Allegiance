#ifndef _SKYCLOUDS_H_
#define _SKYCLOUDS_H_

#include "skyfirst.h"
#include <string>

constexpr bool c_bSharpClouds = true;

// An empty path keeps the old picture.
inline std::string SharpCloudFile(const std::string& name, bool modern, bool enabled = c_bSharpClouds)
{
    static const struct { const char* name; const char* file; } clouds[] = {
        {"globe1", "environmentclouds/cloud1.png"},
        {"globe2", "environmentclouds/cloud2.png"},
        {"globe3", "environmentclouds/cloud3.png"},
        {"globe4", "environmentclouds/cloud4.png"},
        {"globe5", "environmentclouds/cloud5.png"},
        {"globe7", "environmentclouds/cloud7.png"},
        {"globe8", "environmentclouds/cloud8.png"},
    };
    if (modern && enabled)
        for (const auto& cloud : clouds)
            if (name == cloud.name)
                return cloud.file;
    return FirstCloud(name, modern);
}

#endif
