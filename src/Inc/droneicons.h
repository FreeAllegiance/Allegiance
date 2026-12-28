#ifndef _DRONEICONS_H_
#define _DRONEICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpDroneIcons = true;

inline const char* GetDroneName(int id)
{
    static const char* const names[] = {
        "ejectpod", "irpdrone", "dn_hiobs", "dn_hircn", "dn_hismrdrn", "dn_hismrdre", "dn_hismratk", "dericon"
    };
    return id >= 701 && id <= 708 ? names[id - 701] : "";
}

inline int GetDroneId(const std::string& name, bool on = c_bSharpDroneIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 701; id <= 708; ++id)
        if (lower == GetDroneName(id))
            return id;
    return 0;
}

inline std::string GetDroneFile(int id, bool on = c_bSharpDroneIcons)
{
    if (!on || id < 701 || id > 708)
        return {};
    return id == 708 ? "derelict" : std::string("fleet-") + GetDroneName(id);
}

inline LineArt GetDroneArt(int id, bool on = c_bSharpDroneIcons)
{
    if (!on || id < 701 || id > 707)
        return {};

    LineArt art;
    if (id == 701) {
        art.strokes.push_back(LineArt::Line({ { 5.2f, 2.0f }, { 5.2f, 20.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 2.0f, 9.5f }, { 4.0f, 6.3f }, { 6.4f, 6.3f }, { 8.4f, 9.5f } }));
        art.strokes.push_back(LineArt::Line({ { 19.5f, 8.3f }, { 14.0f, 8.3f }, { 10.5f, 10.5f }, { 10.5f, 19.8f }, { 19.5f, 19.8f } }));
        art.strokes.push_back(LineArt::Line({ { 10.5f, 14.0f }, { 19.5f, 14.0f } }));
    } else if (id == 702) {
        art.strokes.push_back(LineArt::Solid({ { 10.0f, 1.5f }, { 14.0f, 1.5f }, { 14.0f, 22.5f }, { 10.0f, 22.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 1.5f, 10.0f }, { 22.5f, 10.0f }, { 22.5f, 14.0f }, { 1.5f, 14.0f } }));
    } else if (id == 703) {
        art.strokes.push_back(LineArt::Solid({ { 8.0f, 3.5f }, { 16.0f, 3.5f }, { 16.0f, 6.2f }, { 8.0f, 6.2f } }));
        art.strokes.push_back(LineArt::Line({ { 9.5f, 6.2f }, { 9.5f, 11.0f } }));
        art.strokes.push_back(LineArt::Line({ { 14.5f, 6.2f }, { 14.5f, 11.0f } }));
        art.strokes.push_back(LineArt::Closed({ { 4.0f, 11.0f }, { 20.0f, 11.0f }, { 22.0f, 13.0f }, { 22.0f, 19.5f }, { 20.0f, 21.5f }, { 4.0f, 21.5f }, { 2.0f, 19.5f }, { 2.0f, 13.0f } }));
        art.rings.push_back(LineArt::Circle(12.0f, 16.3f, 3.0f));
    } else if (id == 704) {
        art.strokes.push_back(LineArt::Line({ { 2.2f, 8.5f }, { 2.2f, 2.0f }, { 5.8f, 2.0f }, { 5.8f, 5.5f }, { 2.2f, 5.5f }, { 5.8f, 8.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 10.0f, 1.6f }, { 13.5f, 5.0f }, { 15.5f, 9.5f }, { 15.5f, 12.0f }, { 12.5f, 12.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.5f, 12.0f }, { 15.5f, 12.0f }, { 15.5f, 14.5f }, { 13.5f, 19.0f }, { 10.0f, 22.4f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 12.5f }, { 2.5f, 12.5f } }));
        art.strokes.push_back(LineArt::Line({ { 5.5f, 12.5f }, { 13.0f, 12.5f } }));
        art.strokes.push_back(LineArt::Line({ { 18.5f, 12.5f }, { 20.0f, 12.5f }, { 20.0f, 14.0f } }));
        art.strokes.push_back(LineArt::Line({ { 20.0f, 17.0f }, { 20.0f, 22.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 18.5f, 20.0f }, { 21.5f, 20.0f }, { 21.5f, 22.0f }, { 18.5f, 22.0f } }));
    } else {
        // Small ripcord, with the separate arrow in the upper right.
        art.strokes.push_back(LineArt::Solid({ { 9.5f, 11.0f }, { 15.5f, 11.0f }, { 15.5f, 17.0f }, { 9.5f, 17.0f } }));
        art.strokes.push_back(LineArt::Line({ { 12.5f, 7.0f }, { 12.5f, 21.0f } }));
        art.strokes.push_back(LineArt::Line({ { 5.5f, 14.0f }, { 19.5f, 14.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 10.3f, 8.0f }, { 12.5f, 5.6f }, { 14.7f, 8.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 10.3f, 20.0f }, { 12.5f, 22.4f }, { 14.7f, 20.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 6.5f, 11.8f }, { 4.1f, 14.0f }, { 6.5f, 16.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 18.5f, 11.8f }, { 20.9f, 14.0f }, { 18.5f, 16.2f } }));
        art.strokes.push_back(LineArt::Line({ { 22.4f, 1.6f }, { 18.0f, 6.0f } }));
        art.strokes.push_back(LineArt::Line({ { 18.0f, 2.0f }, { 18.0f, 6.0f }, { 22.0f, 6.0f } }));
        if (id == 706) {
            art.strokes.push_back(LineArt::Line({ { 6.0f, 1.8f }, { 2.0f, 1.8f }, { 2.0f, 8.2f }, { 6.0f, 8.2f } }));
            art.strokes.push_back(LineArt::Line({ { 2.0f, 5.0f }, { 4.8f, 5.0f } }));
        } else if (id == 707) {
            art.strokes.push_back(LineArt::Line({ { 2.0f, 7.8f }, { 2.0f, 1.8f }, { 6.0f, 1.8f }, { 6.0f, 7.8f } }));
            art.strokes.push_back(LineArt::Line({ { 2.0f, 5.0f }, { 6.0f, 5.0f } }));
        }
    }
    return art;
}

#endif
