#ifndef _WORKICONS_H_
#define _WORKICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpWorkIcons = true;

inline const char* GetWorkName(int id)
{
    static const char* const names[] = {
        "dn_himnr", "dn_himnrenh", "dn_himnradv", "dn_hicon", "dn_hiconenh", "dn_hiconadv",
        "dn_hicsm", "dn_hicsmenh", "dn_hicsmadv", "dn_hicsmtwr", "dn_hicsmmnl", "dn_himnrrip",
        "dn_himnradr", "dn_himnrads", "dn_himnrenr", "dn_himnrens", "dn_himnrsmr"
    };
    return id >= 201 && id <= 217 ? names[id - 201] : "";
}

inline int GetWorkId(const std::string& name, bool on = c_bSharpWorkIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 201; id <= 217; ++id)
        if (lower == GetWorkName(id))
            return id;
    return 0;
}

inline std::string GetWorkFile(int id, bool on = c_bSharpWorkIcons)
{
    const char* name = GetWorkName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetWorkArt(int id, bool on = c_bSharpWorkIcons)
{
    if (!on || id < 201 || id > 217)
        return {};

    LineArt art;
    if (id <= 203 || id >= 212) {
        // Open grip, shaft and blade.
        art.strokes = {
            LineArt::Closed({ { 9.6f, 2.2f }, { 14.4f, 2.2f }, { 14.4f, 5.4f }, { 9.6f, 5.4f } }),
            LineArt::Solid({ { 11.4f, 5.4f }, { 12.6f, 5.4f }, { 12.6f, 14.5f }, { 11.4f, 14.5f } }),
            LineArt::Solid({ { 7.0f, 14.4f }, { 17.0f, 14.4f }, { 17.0f, 18.6f }, { 15.6f, 20.2f },
                { 13.2f, 21.5f }, { 10.8f, 21.5f }, { 8.4f, 20.2f }, { 7.0f, 18.6f } })
        };
        if (id == 202 || id == 215 || id == 216) {
            art.strokes.push_back(LineArt::Line({ { 5.6f, 2.1f }, { 2.2f, 2.1f }, { 2.2f, 8.2f }, { 5.6f, 8.2f } }));
            art.strokes.push_back(LineArt::Line({ { 2.2f, 5.1f }, { 4.8f, 5.1f } }));
        } else if (id == 203 || id == 213 || id == 214) {
            art.strokes.push_back(LineArt::Line({ { 2.2f, 7.4f }, { 2.2f, 2.1f }, { 5.6f, 2.1f }, { 5.6f, 7.4f } }));
            art.strokes.push_back(LineArt::Line({ { 2.2f, 5.3f }, { 5.6f, 5.3f } }));
        }
        if (id >= 212) {
            art.strokes.push_back(LineArt::Line({ { 18.3f, 5.7f }, { 22.4f, 1.6f } }));
            if (id == 214 || id == 216 || id == 217)
                art.strokes.push_back(LineArt::Line({ { 18.3f, 1.6f }, { 18.3f, 5.7f }, { 22.4f, 5.7f } }));
            else
                art.strokes.push_back(LineArt::Line({ { 18.3f, 1.6f }, { 22.4f, 1.6f }, { 22.4f, 5.7f } }));
        }
        return art;
    }

    if (id <= 206) {
        art.strokes = {
            LineArt::Solid({ { 2.4f, 2.3f }, { 5.1f, 2.3f }, { 5.1f, 12.6f }, { 2.4f, 12.6f } }),
            LineArt::Solid({ { 18.9f, 2.3f }, { 21.6f, 2.3f }, { 21.6f, 12.6f }, { 18.9f, 12.6f } }),
            LineArt::Solid({ { 2.4f, 12.6f }, { 5.1f, 12.6f }, { 9.0f, 16.0f }, { 6.5f, 18.5f } }),
            LineArt::Solid({ { 21.6f, 12.6f }, { 18.9f, 12.6f }, { 15.0f, 16.0f }, { 17.5f, 18.5f } }),
            LineArt::Solid({ { 4.3f, 15.9f }, { 19.7f, 15.9f }, { 17.4f, 18.6f }, { 14.2f, 19.7f },
                { 9.8f, 19.7f }, { 6.6f, 18.6f } }),
            LineArt::Solid({ { 9.8f, 19.0f }, { 14.2f, 19.0f }, { 14.2f, 21.6f }, { 9.8f, 21.6f } })
        };
        if (id == 204) {
            art.strokes.push_back(LineArt::Closed({ { 12.0f, 2.1f }, { 15.6f, 6.0f }, { 12.0f, 9.9f }, { 8.4f, 6.0f } }));
        } else {
            art.strokes.push_back(LineArt::Solid({ { 11.4f, 2.3f }, { 12.6f, 2.3f }, { 12.6f, 9.7f }, { 11.4f, 9.7f } }));
            art.strokes.push_back(LineArt::Solid({ { 8.3f, 5.4f }, { 15.7f, 5.4f }, { 15.7f, 6.6f }, { 8.3f, 6.6f } }));
            if (id == 206) {
                art.rings = {
                    LineArt::Circle(8.5f, 2.4f, 0.3f, true), LineArt::Circle(15.5f, 2.4f, 0.3f, true),
                    LineArt::Circle(8.5f, 9.6f, 0.3f, true), LineArt::Circle(15.5f, 9.6f, 0.3f, true)
                };
            }
        }
        return art;
    }

    // The small fork sits lower, with the tips closer together.
    art.strokes = {
        LineArt::Solid({ { 4.6f, 5.3f }, { 5.9f, 5.3f }, { 5.9f, 15.3f }, { 4.6f, 15.3f } }),
        LineArt::Solid({ { 18.1f, 5.3f }, { 19.4f, 5.3f }, { 19.4f, 15.3f }, { 18.1f, 15.3f } }),
        LineArt::Solid({ { 4.6f, 15.3f }, { 5.9f, 15.3f }, { 10.2f, 19.0f }, { 8.6f, 20.1f } }),
        LineArt::Solid({ { 19.4f, 15.3f }, { 18.1f, 15.3f }, { 13.8f, 19.0f }, { 15.4f, 20.1f } }),
        LineArt::Solid({ { 8.0f, 18.6f }, { 16.0f, 18.6f }, { 15.4f, 20.1f }, { 8.6f, 20.1f } })
    };
    if (id == 207) {
        art.strokes.push_back(LineArt::Closed({ { 12.0f, 6.6f }, { 15.2f, 9.9f }, { 12.0f, 13.2f }, { 8.8f, 9.9f } }));
    } else if (id == 208 || id == 209) {
        art.strokes.push_back(LineArt::Line({ { 12.0f, 6.3f }, { 12.0f, 13.5f } }));
        art.strokes.push_back(LineArt::Line({ { 8.5f, 9.9f }, { 15.5f, 9.9f } }));
        if (id == 209) {
            art.rings = {
                LineArt::Circle(9.0f, 6.8f, 0.3f, true), LineArt::Circle(15.0f, 6.8f, 0.3f, true),
                LineArt::Circle(9.0f, 13.0f, 0.3f, true), LineArt::Circle(15.0f, 13.0f, 0.3f, true)
            };
        }
    } else if (id == 210) {
        // Tower
        art.strokes.push_back(LineArt::Line({ { 8.6f, 6.7f }, { 13.5f, 6.7f }, { 15.1f, 8.5f }, { 15.1f, 11.3f },
            { 13.5f, 13.1f }, { 8.6f, 13.1f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.6f, 6.7f }, { 15.1f, 8.5f }, { 12.6f, 8.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.6f, 13.1f }, { 15.1f, 11.3f }, { 12.6f, 11.3f } }));
    } else {
        // Mine
        art.strokes.push_back(LineArt::Closed({ { 8.7f, 6.4f }, { 15.3f, 6.4f }, { 15.3f, 13.4f }, { 8.7f, 13.4f } }));
        art.strokes.push_back(LineArt::Closed({ { 12.0f, 8.2f }, { 13.6f, 9.9f }, { 12.0f, 11.6f }, { 10.4f, 9.9f } }));
    }
    return art;
}

#endif
