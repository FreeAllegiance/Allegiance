#ifndef _TOWERICONS_H_
#define _TOWERICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpTowerIcons = true;

inline const char* GetTowerName(int id)
{
    static const char* const names[] = {
        "dn_hipdcm", "dn_hipdch", "dn_hipdst", "dn_hipdsh", "dn_hipdta",
        "dn_hipdts", "dn_hipdtg", "dn_hipdex", "dn_hipdeh", "dn_hipdnb"
    };
    return id >= 601 && id <= 610 ? names[id - 601] : "";
}

inline int GetTowerId(const std::string& name, bool on = c_bSharpTowerIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 601; id <= 610; ++id)
        if (lower == GetTowerName(id))
            return id;
    return 0;
}

inline std::string GetTowerFile(int id, bool on = c_bSharpTowerIcons)
{
    const char* name = GetTowerName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetTowerArt(int id, bool on = c_bSharpTowerIcons)
{
    if (!on || id < 601 || id > 610)
        return {};

    LineArt art;
    if (id <= 604) {
        art.strokes.push_back(LineArt::Solid({ { 9.0f, 5.4f }, { 12.0f, 1.6f }, { 15.0f, 5.4f } }));
        art.strokes.push_back(LineArt::Solid({ { 9.5f, 17.2f }, { 14.5f, 17.2f }, { 14.5f, 20.0f }, { 12.0f, 22.4f },
            { 9.5f, 20.0f } }));
    }
    if (id <= 602) {
        art.strokes.push_back(LineArt::Solid({ { 5.0f, 5.4f }, { 19.0f, 5.4f }, { 19.0f, 6.6f }, { 5.0f, 6.6f } }));
        art.strokes.push_back(LineArt::Line({ { 1.8f, 5.0f }, { 1.8f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 22.2f, 5.0f }, { 22.2f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 9.3f, 9.7f }, { 14.7f, 9.7f } }));
        art.strokes.push_back(LineArt::Solid({ { 10.6f, 9.7f }, { 13.4f, 9.7f }, { 13.4f, 14.0f }, { 10.6f, 14.0f } }));
        art.strokes.push_back(LineArt::Line({ { 9.3f, 14.0f }, { 14.7f, 14.0f } }));
    }
    if (id == 603 || id == 604) {
        art.strokes.push_back(LineArt::Closed({ { 5.0f, 5.0f }, { 19.0f, 5.0f }, { 19.0f, 10.0f }, { 5.0f, 10.0f } }));
        art.strokes.push_back(LineArt::Line({ { 5.0f, 10.0f }, { 8.5f, 5.0f }, { 12.0f, 10.0f }, { 15.5f, 5.0f },
            { 19.0f, 10.0f } }));
        art.strokes.push_back(LineArt::Line({ { 1.8f, 5.0f }, { 1.8f, 10.0f } }));
        art.strokes.push_back(LineArt::Line({ { 22.2f, 5.0f }, { 22.2f, 10.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 9.5f, 13.0f }, { 14.5f, 13.0f }, { 14.5f, 14.2f }, { 9.5f, 14.2f } }));
        art.strokes.push_back(LineArt::Line({ { 22.0f, 15.5f }, { 18.2f, 15.5f }, { 18.2f, 18.8f }, { 22.0f, 18.8f },
            { 22.0f, 22.1f }, { 18.2f, 22.1f } }));
    }
    if (id == 602 || id == 604) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 15.5f }, { 2.0f, 22.1f } }));
        art.strokes.push_back(LineArt::Line({ { 5.8f, 15.5f }, { 5.8f, 22.1f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 18.8f }, { 5.8f, 18.8f } }));
    }

    if (id >= 605 && id <= 607) {
        art.strokes.push_back(LineArt::Line({ { 1.5f, 2.3f }, { 1.5f, 4.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 4.6f, 2.6f }, { 19.5f, 2.6f }, { 21.0f, 4.2f }, { 4.6f, 4.2f } }));
        art.strokes.push_back(LineArt::Line({ { 15.5f, 1.5f }, { 17.2f, 1.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 9.5f, 4.2f }, { 21.0f, 4.2f }, { 22.4f, 6.6f }, { 11.4f, 6.6f } }));
        art.strokes.push_back(LineArt::Line({ { 11.2f, 9.7f }, { 22.4f, 9.7f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.6f, 9.7f }, { 18.2f, 9.7f }, { 18.2f, 14.3f }, { 12.6f, 14.3f } }));
        art.strokes.push_back(LineArt::Line({ { 11.2f, 14.3f }, { 22.4f, 14.3f } }));
        art.strokes.push_back(LineArt::Solid({ { 11.4f, 17.4f }, { 22.4f, 17.4f }, { 21.0f, 19.8f }, { 9.5f, 19.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 4.6f, 19.8f }, { 21.0f, 19.8f }, { 19.5f, 21.4f }, { 4.6f, 21.4f } }));
        art.strokes.push_back(LineArt::Line({ { 15.5f, 22.5f }, { 17.2f, 22.5f } }));
        art.strokes.push_back(LineArt::Line({ { 1.5f, 19.8f }, { 1.5f, 21.7f } }));
    }
    if (id == 605) {
        art.strokes.push_back(LineArt::Line({ { 3.3f, 16.0f }, { 3.3f, 9.5f }, { 7.3f, 9.5f }, { 7.3f, 16.0f } }));
        art.strokes.push_back(LineArt::Line({ { 3.3f, 12.75f }, { 7.3f, 12.75f } }));
    }
    if (id == 606) {
        art.strokes.push_back(LineArt::Line({ { 7.3f, 9.5f }, { 3.3f, 9.5f }, { 3.3f, 12.75f }, { 7.3f, 12.75f },
            { 7.3f, 16.0f }, { 3.3f, 16.0f } }));
    }
    if (id == 607) {
        art.strokes.push_back(LineArt::Line({ { 7.3f, 9.5f }, { 2.0f, 9.5f }, { 2.0f, 16.0f }, { 7.3f, 16.0f },
            { 7.3f, 12.75f }, { 5.4f, 12.75f } }));
    }

    if (id == 608 || id == 609) {
        art.strokes.push_back(LineArt::Line({ { 12.0f, 1.5f }, { 12.0f, 4.5f } }));
        art.strokes.push_back(LineArt::Line({ { 12.0f, 19.5f }, { 12.0f, 22.5f } }));
        art.strokes.push_back(LineArt::Line({ { 1.5f, 12.0f }, { 4.5f, 12.0f } }));
        art.strokes.push_back(LineArt::Line({ { 19.5f, 12.0f }, { 22.5f, 12.0f } }));
        art.strokes.push_back(LineArt::Line({ { 4.5f, 4.5f }, { 6.5f, 6.5f } }));
        art.strokes.push_back(LineArt::Line({ { 17.5f, 6.5f }, { 19.5f, 4.5f } }));
        art.strokes.push_back(LineArt::Line({ { 4.5f, 19.5f }, { 6.5f, 17.5f } }));
        art.strokes.push_back(LineArt::Line({ { 17.5f, 17.5f }, { 19.5f, 19.5f } }));
    }
    if (id == 608) {
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 4.6f, true));
    }
    if (id == 609) {
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 4.6f));
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 3.3f));
        art.strokes.push_back(LineArt::Line({ { 12.0f, 9.0f }, { 12.0f, 10.4f } }));
        art.strokes.push_back(LineArt::Line({ { 12.0f, 13.6f }, { 12.0f, 15.0f } }));
    }
    if (id == 610) {
        art.strokes.push_back(LineArt::Line({ { 12.0f, 1.5f }, { 12.0f, 5.5f } }));
        art.strokes.push_back(LineArt::Line({ { 12.0f, 18.5f }, { 12.0f, 22.5f } }));
        art.strokes.push_back(LineArt::Line({ { 1.5f, 12.0f }, { 5.5f, 12.0f } }));
        art.strokes.push_back(LineArt::Line({ { 18.5f, 12.0f }, { 22.5f, 12.0f } }));
        art.strokes.push_back(LineArt::Line({ { 3.0f, 3.0f }, { 5.0f, 5.0f } }));
        art.strokes.push_back(LineArt::Line({ { 19.0f, 5.0f }, { 21.0f, 3.0f } }));
        art.strokes.push_back(LineArt::Line({ { 3.0f, 21.0f }, { 5.0f, 19.0f } }));
        art.strokes.push_back(LineArt::Line({ { 19.0f, 19.0f }, { 21.0f, 21.0f } }));
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 6.4f));
        art.rings.push_back(LineArt::Circle(12.0f, 12.0f, 5.0f));
        art.strokes.push_back(LineArt::Line({ { 9.0f, 15.5f }, { 9.0f, 8.5f }, { 15.0f, 15.5f }, { 15.0f, 8.5f } }));
    }
    return art;
}

#endif
