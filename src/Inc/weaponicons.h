#ifndef _WEAPONICONS_H_
#define _WEAPONICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpWeaponIcons = true;

inline LineArt GetWeaponArt(int row)
{
    switch (row) {
    case 1: // Weapon
        return { {
            LineArt::Solid({ {2.0f, 5.0f}, {19.5f, 5.0f}, {19.5f, 10.0f}, {2.0f, 10.0f} }),
            LineArt::Solid({ {13.5f, 10.0f}, {19.5f, 10.0f}, {22.0f, 17.5f}, {20.0f, 19.0f}, {16.0f, 19.0f} }),
            LineArt::Line({ {8.0f, 10.0f}, {9.0f, 13.5f}, {15.0f, 13.5f} })
        }, {} };
    case 2: // Missile
        return { {
            LineArt::Solid({ {2.0f, 11.0f}, {19.0f, 11.0f}, {22.0f, 12.0f}, {19.0f, 13.0f}, {2.0f, 13.0f} }),
            LineArt::Solid({ {2.0f, 8.0f}, {3.5f, 8.0f}, {7.0f, 12.0f}, {3.5f, 16.0f}, {2.0f, 16.0f} }),
            LineArt::Solid({ {14.0f, 12.0f}, {16.5f, 9.5f}, {16.5f, 14.5f} })
        }, {} };
    case 3: // Equipment
        return { {
            LineArt::Solid({ {6.0f, 8.5f}, {8.5f, 6.0f}, {18.0f, 15.5f}, {15.5f, 18.0f} }),
            LineArt::Solid({ {2.0f, 6.0f}, {5.0f, 8.0f}, {5.0f, 11.0f}, {4.0f, 11.0f}, {2.0f, 9.0f} }),
            LineArt::Solid({ {6.0f, 2.0f}, {9.0f, 2.0f}, {11.0f, 4.0f}, {11.0f, 5.0f}, {8.0f, 5.0f} }),
            LineArt::Solid({ {5.0f, 8.0f}, {8.0f, 8.0f}, {9.0f, 11.0f}, {5.0f, 11.0f} }),
            LineArt::Solid({ {8.0f, 5.0f}, {11.0f, 5.0f}, {11.0f, 9.0f}, {9.0f, 11.0f}, {8.0f, 8.0f} }),
            LineArt::Line({ {2.0f, 6.0f}, {5.0f, 8.0f}, {8.0f, 8.0f}, {8.0f, 5.0f}, {6.0f, 2.0f} }),
            LineArt::Solid({ {22.0f, 18.0f}, {19.0f, 16.0f}, {19.0f, 13.0f}, {20.0f, 13.0f}, {22.0f, 15.0f} }),
            LineArt::Solid({ {18.0f, 22.0f}, {15.0f, 22.0f}, {13.0f, 20.0f}, {13.0f, 19.0f}, {16.0f, 19.0f} }),
            LineArt::Solid({ {19.0f, 16.0f}, {16.0f, 16.0f}, {15.0f, 13.0f}, {19.0f, 13.0f} }),
            LineArt::Solid({ {16.0f, 19.0f}, {13.0f, 19.0f}, {13.0f, 15.0f}, {15.0f, 13.0f}, {16.0f, 16.0f} }),
            LineArt::Line({ {22.0f, 18.0f}, {19.0f, 16.0f}, {16.0f, 16.0f}, {16.0f, 19.0f}, {18.0f, 22.0f} })
        }, {} };
    case 4: // Turret
        return { {
            LineArt::Solid({ {2.0f, 7.5f}, {14.5f, 7.5f}, {17.5f, 10.5f}, {2.0f, 10.5f} }),
            LineArt::Solid({ {6.0f, 13.5f}, {18.0f, 13.5f}, {18.0f, 16.5f}, {6.0f, 16.5f} }),
            LineArt::Solid({ {15.5f, 10.5f}, {17.5f, 10.5f}, {18.0f, 13.5f}, {15.5f, 13.5f} }),
            LineArt::Line({ {18.0f, 14.0f}, {21.5f, 14.0f}, {22.0f, 9.5f} })
        }, {} };
    default:
        return {};
    }
}

inline std::string GetWeaponFile(const std::string& file, bool on = c_bSharpWeaponIcons)
{
    if (on) {
        if (file == "part-weapon")    return "sharp-weapon";
        if (file == "part-missile")   return "sharp-missile";
        if (file == "part-equipment") return "sharp-equipment";
        if (file == "part-turret")    return "sharp-turret";
    }
    return file;
}

#endif
