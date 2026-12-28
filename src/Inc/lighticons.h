#ifndef _LIGHTICONS_H_
#define _LIGHTICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpLightIcons = true;

inline const char* GetLightName(int id)
{
    static const char* const names[] = {
        "dn_hisct", "dn_hisctadv", "dn_hiscthvy", "dn_hifig", "dn_hifigenh", "dn_hifigadv",
        "dn_hiintlt", "dn_hiint", "dn_hiinthvy", "dn_histllt", "dn_histl", "dn_histladv"
    };
    return id >= 1 && id <= 12 ? names[id - 1] : "";
}

inline int GetLightId(const std::string& name, bool on = c_bSharpLightIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 1; id <= 12; ++id)
        if (lower == GetLightName(id))
            return id;
    return 0;
}

inline std::string GetLightFile(int id, bool on = c_bSharpLightIcons)
{
    const char* name = GetLightName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetLightArt(int id, bool on = c_bSharpLightIcons)
{
    if (!on || id < 1 || id > 12)
        return {};

    LineArt art;
    if (id <= 3) {
        art.strokes = {
            LineArt::Line({ { 9.5f, 5.4f }, { 9.5f, 2.1f }, { 11.1f, 2.1f } }),
            LineArt::Line({ { 12.9f, 3.7f }, { 14.5f, 3.7f }, { 14.5f, 2.1f } }),
            LineArt::Line({ { 14.5f, 3.7f }, { 14.5f, 5.4f } }),
            LineArt::Solid({ { 7.0f, 11.0f }, { 9.5f, 8.6f }, { 11.0f, 8.1f }, { 13.0f, 8.1f },
                { 14.5f, 8.6f }, { 17.0f, 11.0f } }),
            LineArt::Line({ { 3.8f, 10.6f }, { 3.9f, 14.0f }, { 4.9f, 17.2f }, { 6.8f, 19.7f },
                { 9.4f, 21.1f }, { 12.0f, 21.5f }, { 14.6f, 21.1f }, { 17.2f, 19.7f },
                { 19.1f, 17.2f }, { 20.1f, 14.0f }, { 20.2f, 10.6f } }),
            LineArt::Line({ { 4.2f, 15.0f }, { 5.8f, 17.8f }, { 8.2f, 19.7f }, { 12.0f, 20.6f },
                { 15.8f, 19.7f }, { 18.2f, 17.8f }, { 19.8f, 15.0f } })
        };
    }
    else if (id <= 9) {
        art.strokes = {
            LineArt::Solid({ { 10.0f, 8.3f }, { 10.0f, 5.5f }, { 11.3f, 2.6f }, { 12.7f, 2.6f },
                { 14.0f, 5.5f }, { 14.0f, 8.3f } }),
            LineArt::Closed({ { 10.0f, 8.3f }, { 14.0f, 8.3f }, { 14.0f, 12.8f }, { 10.0f, 12.8f } }),
            LineArt::Line({ { 6.6f, 10.5f }, { 6.6f, 14.3f }, { 10.0f, 14.3f }, { 10.0f, 12.8f } }),
            LineArt::Line({ { 17.4f, 10.5f }, { 17.4f, 14.3f }, { 14.0f, 14.3f }, { 14.0f, 12.8f } }),
            LineArt::Solid({ { 1.6f, 20.4f }, { 6.6f, 15.5f }, { 17.4f, 15.5f }, { 22.4f, 20.4f } }),
            LineArt::Solid({ { 11.3f, 20.4f }, { 12.7f, 20.4f }, { 12.7f, 22.2f }, { 11.3f, 22.2f } })
        };
        if (id >= 7) {
            art.strokes.insert(art.strokes.end(), {
                LineArt::Line({ { 2.4f, 11.9f }, { 2.4f, 20.0f } }),
                LineArt::Line({ { 21.6f, 11.9f }, { 21.6f, 20.0f } }),
                LineArt::Line({ { 6.6f, 9.0f }, { 6.6f, 10.5f } }),
                LineArt::Line({ { 17.4f, 9.0f }, { 17.4f, 10.5f } }),
                LineArt::Solid({ { 2.4f, 18.7f }, { 21.6f, 18.7f }, { 22.4f, 21.2f }, { 1.6f, 21.2f } })
            });
        }
    }
    else {
        art.strokes = {
            LineArt::Line({ { 12.0f, 4.8f }, { 12.0f, 8.5f } }),
            LineArt::Solid({ { 10.5f, 8.0f }, { 13.5f, 8.0f }, { 14.3f, 10.2f }, { 9.7f, 10.2f } }),
            LineArt::Closed({ { 9.7f, 10.2f }, { 14.3f, 10.2f }, { 16.3f, 14.4f }, { 16.3f, 15.7f },
                { 7.7f, 15.7f }, { 7.7f, 14.4f } }),
            LineArt::Line({ { 7.7f, 14.4f }, { 7.7f, 19.0f } }),
            LineArt::Line({ { 16.3f, 14.4f }, { 16.3f, 19.0f } }),
            LineArt::Line({ { 4.5f, 15.1f }, { 4.5f, 19.0f } }),
            LineArt::Line({ { 19.5f, 15.1f }, { 19.5f, 19.0f } }),
            LineArt::Solid({ { 2.8f, 19.0f }, { 21.2f, 19.0f }, { 21.2f, 20.5f }, { 2.8f, 20.5f } }),
            LineArt::Solid({ { 8.0f, 20.5f }, { 16.0f, 20.5f }, { 15.0f, 21.9f }, { 9.0f, 21.9f } })
        };
    }

    if (id == 2 || id == 6 || id == 12) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 2.0f, 7.0f }, { 2.0f, 2.0f }, { 6.0f, 2.0f }, { 6.0f, 7.0f } }),
            LineArt::Line({ { 2.0f, 5.0f }, { 6.0f, 5.0f } })
        });
    }
    else if (id == 3 || id == 9) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 2.0f, 2.0f }, { 2.0f, 7.0f } }),
            LineArt::Line({ { 6.0f, 2.0f }, { 6.0f, 7.0f } }),
            LineArt::Line({ { 2.0f, 4.1f }, { 6.0f, 4.1f } })
        });
    }
    else if (id == 5) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 6.0f, 2.0f }, { 2.0f, 2.0f }, { 2.0f, 8.0f }, { 6.0f, 8.0f } }),
            LineArt::Line({ { 2.0f, 5.0f }, { 4.8f, 5.0f } })
        });
    }
    else if (id == 7 || id == 10) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 2.0f, 2.0f }, { 2.0f, 7.0f }, { 6.0f, 7.0f } })
        });
    }
    return art;
}

#endif
