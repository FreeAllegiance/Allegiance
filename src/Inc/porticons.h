#ifndef _PORTICONS_H_
#define _PORTICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpPortIcons = true;

inline const char* GetPortName(int id)
{
    static const char* const names[] = {
        "ripstation", "refinery", "cc_sitelref", "iconspref", "iconsy", "iconddk", "iconshipyd",
        "station", "iconpal", "iconres", "iconop", "icongarr", "iconstar", "iconsup", "iconadvsup",
        "iconexp", "iconadvexp", "icontac", "iconadvtac"
    };
    return id >= 501 && id <= 519 ? names[id - 501] : "";
}

inline int GetPortId(const std::string& name, bool on = c_bSharpPortIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 501; id <= 519; ++id)
        if (lower == GetPortName(id))
            return id;
    return 0;
}

inline std::string GetPortFile(int id, bool on = c_bSharpPortIcons)
{
    const char* name = GetPortName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetPortArt(int id, bool on = c_bSharpPortIcons)
{
    if (!on || id < 501 || id > 519)
        return {};

    LineArt art;
    if (id == 501) {
        art.strokes.push_back(LineArt::Line({ {21.5f, 2.5f}, {11.0f, 13.0f} }));
        art.strokes.push_back(LineArt::Solid({ {11.5f, 7.0f}, {11.0f, 13.0f}, {17.0f, 12.5f} }));
        art.rings.push_back(LineArt::Circle(5.5f, 18.5f, 3.8f, true));
    } else if (id == 502) {
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 9.8f));
        art.strokes.push_back(LineArt::Solid({
            {7.0f, 4.0f}, {12.0f, 2.5f}, {17.0f, 4.0f}, {16.0f, 8.0f}, {13.5f, 11.0f}
        }));
        art.strokes.push_back(LineArt::Solid({ {17.0f, 4.0f}, {20.5f, 8.0f}, {16.0f, 8.0f} }));
        art.strokes.push_back(LineArt::Solid({ {16.0f, 8.0f}, {20.5f, 8.0f}, {21.5f, 11.0f}, {19.0f, 10.0f} }));
        art.strokes.push_back(LineArt::Solid({
            {3.0f, 9.0f}, {10.0f, 13.0f}, {10.0f, 16.0f}, {7.5f, 20.0f}, {4.0f, 17.0f},
            {2.5f, 13.0f}
        }));
        art.strokes.push_back(LineArt::Solid({ {5.5f, 5.0f}, {6.0f, 9.0f}, {5.5f, 11.0f}, {3.0f, 9.0f} }));
        art.strokes.push_back(LineArt::Line({ {8.0f, 8.0f}, {9.0f, 10.0f} }));
    } else if (id == 503) {
        art.strokes.push_back(LineArt::Line({ {21.5f, 2.5f}, {12.5f, 11.5f} }));
        art.strokes.push_back(LineArt::Solid({ {13.0f, 6.0f}, {12.5f, 11.5f}, {18.0f, 11.0f} }));
        art.rings.push_back(LineArt::Circle(7.0f, 17.0f, 5.3f));
        art.strokes.push_back(LineArt::Solid({
            {5.0f, 12.2f}, {8.0f, 12.0f}, {11.0f, 13.5f}, {12.0f, 16.0f}, {8.0f, 16.0f}
        }));
        art.strokes.push_back(LineArt::Solid({ {2.0f, 16.0f}, {6.0f, 18.0f}, {5.0f, 21.5f}, {2.5f, 19.0f} }));
    } else if (id == 504) {
        art.rings = {
            LineArt::Circle(12.0f, 13.5f, 6.25f), LineArt::Circle(12.0f, 13.5f, 6.75f),
            { 12.0f, 12.0f, 10.0f, -8.0f, 166.0f, false }
        };
    } else {
        // Start at the top tip and go clockwise, alternating tips and inner corners.
        auto star = [&](const LineArt::Points& p, bool filled) {
            if (filled) {
                art.strokes.push_back(LineArt::Solid({ p[1], p[3], p[5], p[7], p[9] }));
                for (size_t i = 0; i < 10; i += 2)
                    art.strokes.push_back(LineArt::Solid({ p[(i + 9) % 10], p[i], p[i + 1] }));
            } else {
                art.strokes.push_back(LineArt::Closed(p));
            }
        };

        if (id <= 507) {
            if (id == 507) {
                star({
                    {17.0f, 2.5f}, {18.8f, 5.5f}, {22.0f, 6.5f}, {20.0f, 9.0f}, {20.5f, 12.5f},
                    {17.0f, 11.0f}, {13.5f, 12.5f}, {14.0f, 9.0f}, {12.0f, 6.5f}, {15.2f, 5.5f}
                }, true);
            } else {
                star({
                    {17.0f, 2.0f}, {18.3f, 5.5f}, {22.3f, 5.5f}, {19.3f, 8.0f}, {20.5f, 12.2f},
                    {17.0f, 9.8f}, {13.5f, 12.2f}, {14.7f, 8.0f}, {11.7f, 5.5f}, {15.7f, 5.5f}
                }, id == 506);
            }
            art.strokes.push_back(LineArt::Solid({
                {7.5f, 10.0f}, {9.0f, 12.0f}, {9.0f, 19.0f}, {6.0f, 19.0f}, {6.0f, 12.0f}
            }));
            art.strokes.push_back(LineArt::Solid({ {7.5f, 12.0f}, {11.0f, 15.7f}, {4.0f, 15.7f} }));
            art.strokes.push_back(LineArt::Solid({ {6.0f, 18.5f}, {9.0f, 18.5f}, {12.0f, 21.5f}, {3.0f, 21.5f} }));
        } else if (id == 508) {
            star({
                {12.0f, 1.8f}, {14.5f, 9.0f}, {22.3f, 9.0f}, {16.2f, 14.2f}, {18.5f, 22.2f},
                {12.0f, 17.2f}, {5.5f, 22.2f}, {7.8f, 14.2f}, {1.7f, 9.0f}, {9.5f, 9.0f}
            }, true);
        } else {
            star({
                {12.0f, 4.0f}, {14.2f, 10.8f}, {21.5f, 10.8f}, {16.0f, 15.0f}, {18.0f, 21.5f},
                {12.0f, 17.5f}, {6.0f, 21.5f}, {8.0f, 15.0f}, {2.5f, 10.8f}, {9.8f, 10.8f}
            }, id < 512 || id % 2 == 1);
        }

        if (id == 509 || id == 510) {
            art.strokes.push_back(LineArt::Line({
                {17.0f, 8.0f}, {17.0f, 2.0f}, {22.0f, 2.0f}, {22.0f, 5.0f}, {17.0f, 5.0f}
            }));
            if (id == 510)
                art.strokes.push_back(LineArt::Line({ {19.0f, 5.0f}, {22.0f, 8.0f} }));
        } else if (id == 511) {
            art.strokes.push_back(LineArt::Closed({ {17.0f, 2.0f}, {22.0f, 2.0f}, {22.0f, 8.0f}, {17.0f, 8.0f} }));
        } else if (id == 514 || id == 515) {
            art.strokes.push_back(LineArt::Line({
                {22.0f, 2.0f}, {17.0f, 2.0f}, {17.0f, 5.0f}, {22.0f, 5.0f}, {22.0f, 8.0f},
                {17.0f, 8.0f}
            }));
        } else if (id == 516 || id == 517) {
            art.strokes.push_back(LineArt::Line({ {22.0f, 2.0f}, {17.0f, 2.0f}, {17.0f, 8.0f}, {22.0f, 8.0f} }));
            art.strokes.push_back(LineArt::Line({ {17.0f, 5.0f}, {21.5f, 5.0f} }));
        } else if (id == 518 || id == 519) {
            art.strokes.push_back(LineArt::Line({ {16.0f, 2.0f}, {22.0f, 2.0f} }));
            art.strokes.push_back(LineArt::Line({ {19.0f, 2.0f}, {19.0f, 8.0f} }));
        }
    }
    return art;
}

#endif
