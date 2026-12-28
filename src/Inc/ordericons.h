#ifndef _ORDERICONS_H_
#define _ORDERICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpOrderIcons = true;

// Command order and hot spots from cursor.mdl.
struct OrderIcon
{
    const char* name;
    float x, y;
};

constexpr OrderIcon c_orderIcons[] = {
    { "attack", 7.0f, 7.0f }, { "capture", 5.0f, 2.0f }, { "defend", 7.0f, 7.0f },
    { "pickup", 7.0f, 3.0f }, { "goto", 11.0f, 10.0f }, { "repair", 7.0f, 7.0f },
    { "join", 7.0f, 7.0f }, { "mine", 7.0f, 7.0f }, { "build", 7.0f, 7.0f }
};

constexpr int c_cOrderIcons = sizeof(c_orderIcons) / sizeof(c_orderIcons[0]);

inline int GetOrderIconId(const std::string& name)
{
    for (int i = 0; i < c_cOrderIcons; ++i)
        if (name == c_orderIcons[i].name)
            return i + 1;
    return -1;
}

inline LineArt GetOrderArt(int id, bool on = c_bSharpOrderIcons)
{
    if (!on)
        return {};

    switch (id)
    {
        case 1: // Attack
            return { {
                LineArt::Line({ { 2.0f, 12.0f }, { 7.0f, 12.0f } }),
                LineArt::Line({ { 17.0f, 12.0f }, { 22.0f, 12.0f } }),
                LineArt::Line({ { 12.0f, 2.0f }, { 12.0f, 7.0f } }),
                LineArt::Line({ { 12.0f, 17.0f }, { 12.0f, 22.0f } })
            }, { LineArt::Circle(12.0f, 12.0f, 5.0f), LineArt::Circle(12.0f, 12.0f, 0.8f, true) } };
        case 2: // Capture
            return { {
                LineArt::Solid({ { 8.0f, 5.0f }, { 18.0f, 5.0f }, { 18.0f, 10.0f }, { 8.0f, 10.0f } }),
                LineArt::Line({ { 8.0f, 10.0f }, { 8.0f, 21.0f } })
            } };
        case 3: // Defend
            return { {
                LineArt::Solid({ { 7.0f, 5.0f }, { 19.0f, 5.0f }, { 19.0f, 14.5f }, { 17.8f, 15.8f } }),
                LineArt::Solid({ { 5.0f, 8.0f }, { 15.5f, 18.5f }, { 14.0f, 20.0f }, { 9.0f, 20.0f }, { 5.0f, 16.0f } }),
                LineArt::Line({ { 5.0f, 7.0f }, { 16.0f, 18.0f } })
            } };
        case 4: // Pickup
            return { {
                LineArt::Line({ { 12.0f, 5.0f }, { 12.0f, 12.0f } }),
                LineArt::Line({ { 6.0f, 18.0f }, { 6.0f, 14.0f }, { 8.0f, 12.0f }, { 16.0f, 12.0f }, { 18.0f, 14.0f }, { 18.0f, 18.0f } }),
                LineArt::Solid({ { 9.5f, 15.5f }, { 14.5f, 15.5f }, { 14.5f, 20.5f }, { 9.5f, 20.5f } })
            } };
        case 5: // Go to
            return { {
                LineArt::Line({ { 3.0f, 21.0f }, { 10.0f, 14.0f } }),
                LineArt::Solid({ { 5.0f, 14.0f }, { 10.0f, 14.0f }, { 10.0f, 19.0f } }),
                LineArt::Line({ { 13.0f, 4.0f }, { 21.0f, 11.0f } }),
                LineArt::Line({ { 13.0f, 11.0f }, { 21.0f, 4.0f } })
            } };
        case 6: // Repair
            return { {
                LineArt::Solid({ { 7.0f, 15.0f }, { 15.0f, 7.0f }, { 17.0f, 9.0f }, { 9.0f, 17.0f } }),
                LineArt::Solid({ { 14.0f, 9.0f }, { 14.0f, 3.0f }, { 17.0f, 3.0f }, { 16.0f, 7.0f } }),
                LineArt::Solid({ { 14.0f, 9.0f }, { 16.0f, 7.0f }, { 21.0f, 6.0f }, { 21.0f, 9.0f } }),
                LineArt::Solid({ { 10.0f, 15.0f }, { 10.0f, 21.0f }, { 7.0f, 21.0f }, { 8.0f, 17.0f } }),
                LineArt::Solid({ { 10.0f, 15.0f }, { 8.0f, 17.0f }, { 3.0f, 18.0f }, { 3.0f, 15.0f } })
            } };
        case 7: // Join
            return { {
                LineArt::Solid({ { 6.0f, 11.0f }, { 6.0f, 7.0f }, { 12.0f, 5.0f }, { 18.0f, 7.0f }, { 18.0f, 11.0f }, { 12.0f, 8.5f } }),
                LineArt::Solid({ { 6.0f, 20.0f }, { 6.0f, 16.0f }, { 12.0f, 14.0f }, { 18.0f, 16.0f }, { 18.0f, 20.0f }, { 12.0f, 17.5f } })
            } };
        case 8: // Mine
            return { {
                LineArt::Line({ { 5.0f, 20.0f }, { 16.0f, 8.0f } }),
                LineArt::Solid({ { 9.0f, 5.0f }, { 15.0f, 5.0f }, { 19.0f, 9.0f }, { 19.0f, 15.0f }, { 15.0f, 9.0f } })
            } };
        case 9: // Build
            return { {
                LineArt::Line({ { 9.0f, 9.0f }, { 21.0f, 20.0f } }),
                LineArt::Solid({ { 3.0f, 11.0f }, { 9.0f, 5.0f }, { 12.0f, 8.0f }, { 6.0f, 14.0f } }),
                LineArt::Line({ { 9.0f, 5.0f }, { 14.0f, 5.0f }, { 16.0f, 7.0f } })
            } };
    }
    return {};
}

inline std::string GetOrderFile(int id, bool on = c_bSharpOrderIcons)
{
    if (!on || id < 1 || id > c_cOrderIcons)
        return {};
    return std::string("order-") + c_orderIcons[id - 1].name;
}

inline AimShape GetOrderPointer(int id, const ShapeColor& ink, const ShapeColor& edge, bool on = c_bSharpOrderIcons)
{
    if (!on || id < 1 || id > c_cOrderIcons)
        return {};

    const LineArt art = GetOrderArt(id, on);
    const float unit = 16.0f / 24.0f;
    AimShape drawing;
    art.AddLines(drawing, unit, 2.5f, edge);
    art.AddInsides(drawing, unit, ink);
    art.AddLines(drawing, unit, 1.25f, ink);

    const OrderIcon& icon = c_orderIcons[id - 1];
    AimShape pointer;
    pointer.Append(drawing, 8.0f - icon.x, 8.0f - icon.y);
    return pointer;
}

#endif
