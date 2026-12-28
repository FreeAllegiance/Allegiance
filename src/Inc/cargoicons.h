#ifndef _CARGOICONS_H_
#define _CARGOICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpCargoIcons = true;

inline LineArt GetCargoArt(const std::string& file)
{
    if (file == "part-cargo") {
        return { {
            LineArt::Solid({ {2.0f, 8.0f}, {13.0f, 8.0f}, {13.0f, 20.0f}, {2.0f, 20.0f} }),
            LineArt::Line({ {2.0f, 8.0f}, {11.0f, 3.5f}, {22.0f, 3.5f}, {13.0f, 8.0f} }),
            LineArt::Line({ {22.0f, 3.5f}, {22.0f, 15.5f}, {13.0f, 20.0f} }),
            LineArt::Line({ {16.0f, 6.5f}, {16.0f, 18.5f} }),
            LineArt::Line({ {19.0f, 5.0f}, {19.0f, 17.0f} })
        }, {} };
    }
    if (file == "gauge-fuel") {
        return { {
            LineArt::Line({ {5.0f, 5.0f}, {2.0f, 5.0f}, {2.0f, 14.0f} }),
            LineArt::Line({ {2.0f, 9.5f}, {4.5f, 9.5f} }),
            LineArt::Closed({ {8.0f, 5.0f}, {16.0f, 5.0f}, {16.0f, 19.0f}, {8.0f, 19.0f} }),
            LineArt::Closed({ {10.0f, 7.0f}, {14.0f, 7.0f}, {14.0f, 10.0f}, {10.0f, 10.0f} }),
            LineArt::Solid({ {8.0f, 12.0f}, {16.0f, 12.0f}, {16.0f, 19.0f}, {8.0f, 19.0f} }),
            LineArt::Line({ {16.0f, 11.0f}, {18.5f, 12.0f}, {18.5f, 17.5f}, {20.0f, 19.0f}, {22.0f, 17.5f}, {22.0f, 8.5f}, {19.0f, 5.5f} }),
            LineArt::Line({ {20.0f, 6.5f}, {20.0f, 9.0f}, {22.0f, 10.0f} })
        }, {} };
    }
    if (file == "gauge-ammo") {
        return { {
            LineArt::Line({ {2.0f, 17.0f}, {2.0f, 9.0f}, {3.5f, 7.5f}, {5.0f, 9.0f}, {5.0f, 17.0f} }),
            LineArt::Line({ {2.0f, 12.0f}, {5.0f, 12.0f} }),
            LineArt::Solid({ {8.0f, 4.0f}, {19.5f, 4.0f}, {22.0f, 6.0f}, {19.5f, 8.0f}, {8.0f, 8.0f} }),
            LineArt::Solid({ {8.0f, 10.0f}, {19.5f, 10.0f}, {22.0f, 12.0f}, {19.5f, 14.0f}, {8.0f, 14.0f} }),
            LineArt::Solid({ {8.0f, 16.0f}, {19.5f, 16.0f}, {22.0f, 18.0f}, {19.5f, 20.0f}, {8.0f, 20.0f} })
        }, {} };
    }
    return {};
}

inline std::string GetCargoFile(const std::string& file, bool on = c_bSharpCargoIcons)
{
    if (on) {
        if (file == "part-cargo") return "sharp-cargo";
        if (file == "gauge-fuel") return "sharp-fuel";
        if (file == "gauge-ammo") return "sharp-ammo";
    }
    return file;
}

#endif
