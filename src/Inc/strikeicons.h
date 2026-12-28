#ifndef _STRIKEICONS_H_
#define _STRIKEICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpStrikeIcons = true;

inline const char* GetStrikeName(int id)
{
    static const char* const names[] = {
        "dn_hibmb", "dn_hibmbhvy", "dn_hibmbstl", "dn_hibmbstg",
        "dn_hibmbtrp", "dn_hibmbfig", "dn_higns", "dn_hitrn",
        "dn_hitrnhvy", "dn_hifrt", "dn_hipat", "dn_hitrnhva",
        "dn_hisctads", "dn_hiscthvs", "dn_hisctlxy", "dn_hisctsmr"
    };
    return id >= 101 && id <= 116 ? names[id - 101] : "";
}

inline int GetStrikeId(const std::string& name, bool on = c_bSharpStrikeIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 101; id <= 116; ++id)
        if (lower == GetStrikeName(id))
            return id;
    return 0;
}

inline std::string GetStrikeFile(int id, bool on = c_bSharpStrikeIcons)
{
    const char* name = GetStrikeName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetStrikeArt(int id, bool on = c_bSharpStrikeIcons)
{
    if (!on || id < 101 || id > 116)
        return {};

    LineArt art;
    if (id <= 106 || id == 110) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Closed({ { 8.5f, 6.5f }, { 9.0f, 4.8f }, { 11.2f, 2.2f }, { 12.8f, 2.2f }, { 15.0f, 4.8f },
                { 15.5f, 6.5f } }),
            LineArt::Solid({ { 10.0f, 3.7f }, { 11.2f, 2.2f }, { 12.8f, 2.2f }, { 14.0f, 3.7f } })
        });
    }
    if (id <= 106) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Solid({ { 8.5f, 6.5f }, { 15.5f, 6.5f }, { 15.5f, 11.5f }, { 14.0f, 17.5f }, { 10.0f, 17.5f },
                { 8.5f, 11.5f } }),
            LineArt::Line({ { 8.3f, 21.8f }, { 8.3f, 18.8f }, { 10.0f, 17.5f }, { 14.0f, 17.5f }, { 15.7f, 18.8f },
                { 15.7f, 21.8f } }),
            LineArt::Solid({ { 11.4f, 17.5f }, { 12.6f, 17.5f }, { 12.6f, 21.8f }, { 11.4f, 21.8f } })
        });
    }
    if (id <= 102 || id == 106) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 5.2f, 9.8f }, { 18.8f, 9.8f } })
        });
    }
    if (id == 103 || id == 104) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 5.8f, 2.0f }, { 2.0f, 2.0f }, { 2.0f, 5.0f }, { 5.8f, 5.0f }, { 5.8f, 8.0f },
                { 2.0f, 8.0f } })
        });
    }
    if (id == 105) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 1.7f, 2.0f }, { 6.3f, 2.0f } }),
            LineArt::Line({ { 4.0f, 2.0f }, { 4.0f, 7.0f } })
        });
    }
    if (id == 106) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 6.0f, 2.0f }, { 2.0f, 2.0f }, { 2.0f, 8.0f } }),
            LineArt::Line({ { 2.0f, 5.0f }, { 5.0f, 5.0f } }),
            LineArt::Line({ { 8.8f, 13.0f }, { 1.5f, 20.0f }, { 8.3f, 20.0f } }),
            LineArt::Solid({ { 1.5f, 20.0f }, { 5.4f, 16.3f }, { 5.4f, 20.0f } }),
            LineArt::Line({ { 15.2f, 13.0f }, { 22.5f, 20.0f }, { 15.7f, 20.0f } }),
            LineArt::Solid({ { 22.5f, 20.0f }, { 18.6f, 16.3f }, { 18.6f, 20.0f } })
        });
    }
    if (id == 107) {
        art.strokes = {
            LineArt::Solid({ { 8.7f, 5.5f }, { 11.0f, 2.0f }, { 13.0f, 2.0f }, { 15.3f, 5.5f } }),
            LineArt::Solid({ { 8.7f, 5.5f }, { 10.0f, 5.5f }, { 10.0f, 18.0f }, { 8.7f, 17.5f } }),
            LineArt::Solid({ { 14.0f, 5.5f }, { 15.3f, 5.5f }, { 15.3f, 17.5f }, { 14.0f, 18.0f } }),
            LineArt::Solid({ { 10.0f, 9.2f }, { 14.0f, 9.2f }, { 14.0f, 10.0f }, { 10.0f, 10.0f } }),
            LineArt::Solid({ { 10.0f, 13.4f }, { 14.0f, 13.4f }, { 14.0f, 14.2f }, { 10.0f, 14.2f } }),
            LineArt::Solid({ { 8.7f, 17.8f }, { 15.3f, 17.8f }, { 13.0f, 20.0f }, { 11.0f, 20.0f } }),
            LineArt::Line({ { 6.8f, 12.0f }, { 9.0f, 12.0f } }),
            LineArt::Line({ { 15.0f, 12.0f }, { 17.2f, 12.0f } }),
            LineArt::Solid({ { 11.0f, 20.0f }, { 13.0f, 20.0f }, { 15.5f, 22.0f }, { 8.5f, 22.0f } })
        };
    }
    if (id == 104 || id == 107) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 22.2f, 2.0f }, { 18.2f, 2.0f }, { 18.2f, 8.0f }, { 22.3f, 8.0f }, { 22.3f, 5.3f },
                { 21.0f, 5.3f } })
        });
    }

    if (id == 108 || id == 109 || id == 112) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Closed({ { 8.3f, 9.5f }, { 8.3f, 6.9f }, { 11.2f, 3.6f }, { 12.8f, 3.6f }, { 15.7f, 6.9f },
                { 15.7f, 9.5f } }),
            LineArt::Solid({ { 10.0f, 5.4f }, { 11.2f, 3.6f }, { 12.8f, 3.6f }, { 14.0f, 5.4f } }),
            LineArt::Solid({ { 7.0f, 9.5f }, { 17.0f, 9.5f }, { 14.5f, 11.3f }, { 9.5f, 11.3f } }),
            LineArt::Closed({ { 9.5f, 11.3f }, { 14.5f, 11.3f }, { 14.5f, 19.0f }, { 9.5f, 19.0f } }),
            LineArt::Line({ { 4.0f, 9.5f }, { 4.0f, 18.5f }, { 9.5f, 18.5f } }),
            LineArt::Line({ { 4.0f, 12.5f }, { 9.5f, 12.5f } }),
            LineArt::Line({ { 4.0f, 15.5f }, { 9.5f, 15.5f } }),
            LineArt::Line({ { 20.0f, 9.5f }, { 20.0f, 18.5f }, { 14.5f, 18.5f } }),
            LineArt::Line({ { 20.0f, 12.5f }, { 14.5f, 12.5f } }),
            LineArt::Line({ { 20.0f, 15.5f }, { 14.5f, 15.5f } }),
            LineArt::Solid({ { 9.5f, 19.0f }, { 14.5f, 19.0f }, { 17.2f, 22.4f }, { 6.8f, 22.4f } })
        });
    }
    if (id == 112) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 18.2f, 7.0f }, { 18.2f, 2.0f }, { 22.2f, 2.0f }, { 22.2f, 7.0f } }),
            LineArt::Line({ { 18.2f, 5.0f }, { 22.2f, 5.0f } })
        });
    }
    if (id == 110) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Closed({ { 6.7f, 6.5f }, { 17.3f, 6.5f }, { 17.3f, 19.5f }, { 14.5f, 21.8f }, { 9.5f, 21.8f },
                { 6.7f, 19.5f } }),
            LineArt::Line({ { 6.7f, 10.8f }, { 17.3f, 10.8f } }),
            LineArt::Line({ { 6.7f, 15.2f }, { 17.3f, 15.2f } }),
            LineArt::Line({ { 6.7f, 19.5f }, { 17.3f, 19.5f } }),
            LineArt::Solid({ { 10.0f, 6.5f }, { 14.0f, 6.5f }, { 14.0f, 19.5f }, { 10.0f, 19.5f } })
        });
    }
    if (id == 111) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 9.6f, 2.0f }, { 9.6f, 5.5f }, { 14.4f, 5.5f }, { 14.4f, 2.0f } }),
            LineArt::Solid({ { 9.6f, 5.5f }, { 14.4f, 5.5f }, { 17.2f, 9.6f }, { 6.8f, 9.6f } }),
            LineArt::Closed({ { 9.6f, 9.6f }, { 14.4f, 9.6f }, { 14.4f, 21.8f }, { 9.6f, 21.8f } }),
            LineArt::Line({ { 9.6f, 13.4f }, { 3.5f, 18.6f }, { 20.5f, 18.6f }, { 14.4f, 13.4f } }),
            LineArt::Line({ { 7.2f, 15.5f }, { 16.8f, 15.5f } }),
            LineArt::Solid({ { 3.5f, 18.6f }, { 9.6f, 13.4f }, { 9.6f, 18.6f } }),
            LineArt::Solid({ { 20.5f, 18.6f }, { 14.4f, 13.4f }, { 14.4f, 18.6f } }),
            LineArt::Line({ { 5.8f, 18.6f }, { 5.8f, 20.0f } }),
            LineArt::Line({ { 18.2f, 18.6f }, { 18.2f, 20.0f } }),
            LineArt::Solid({ { 8.4f, 21.0f }, { 15.6f, 21.0f }, { 15.6f, 22.4f }, { 8.4f, 22.4f } })
        });
    }

    if (id >= 113) {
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
    if (id == 113 || id == 114 || id == 116) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 18.1f, 1.6f }, { 18.1f, 5.9f }, { 22.4f, 5.9f } }),
            LineArt::Line({ { 18.1f, 5.9f }, { 22.4f, 1.6f } })
        });
    }
    if (id == 115) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 1.8f, 2.0f }, { 6.2f, 7.0f } }),
            LineArt::Line({ { 6.2f, 2.0f }, { 1.8f, 7.0f } })
        });
    }

    if (id == 113) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 2.0f, 7.0f }, { 2.0f, 2.0f }, { 6.0f, 2.0f }, { 6.0f, 7.0f } }),
            LineArt::Line({ { 2.0f, 5.0f }, { 6.0f, 5.0f } })
        });
    }
    if (id == 102 || id == 109 || id == 112 || id == 114) {
        art.strokes.insert(art.strokes.end(), {
            LineArt::Line({ { 2.0f, 2.0f }, { 2.0f, 7.0f } }),
            LineArt::Line({ { 6.0f, 2.0f }, { 6.0f, 7.0f } }),
            LineArt::Line({ { 2.0f, 4.1f }, { 6.0f, 4.1f } })
        });
    }
    return art;
}

#endif
