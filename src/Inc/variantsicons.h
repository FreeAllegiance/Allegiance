#ifndef _VARIANTSICONS_H_
#define _VARIANTSICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpVariantIcons = true;

inline const char* GetVariantName(int id)
{
    static const char* const names[] = {
        "dn_hifigadn", "dn_hifigenn", "dn_hifiglxy", "dn_hifigmus", "dn_hifignan", "dn_hifigomn", "dn_hifigvng",
        "dn_hifigwar", "dn_hiinthvn", "dn_hiintlxy", "dn_histladn", "dn_histllxm", "dn_histllxy", "dn_histlnan"
    };
    return id >= 801 && id <= 814 ? names[id - 801] : "";
}

inline int GetVariantId(const std::string& name, bool on = c_bSharpVariantIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 801; id <= 814; ++id)
        if (lower == GetVariantName(id))
            return id;
    return 0;
}

inline std::string GetVariantFile(int id, bool on = c_bSharpVariantIcons)
{
    const char* name = GetVariantName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetVariantArt(int id, bool on = c_bSharpVariantIcons)
{
    if (!on || id < 801 || id > 814)
        return {};

    LineArt art;
    if (id >= 811) {
        art.strokes = {
            LineArt::Line({ { 11.4f, 5.0f }, { 11.4f, 8.5f } }),
            LineArt::Solid({ { 10.0f, 8.2f }, { 12.8f, 8.2f }, { 13.6f, 10.1f }, { 9.2f, 10.1f } }),
            LineArt::Closed({ { 9.2f, 10.1f }, { 13.6f, 10.1f }, { 15.4f, 14.1f }, { 15.4f, 15.7f }, { 7.4f, 15.7f }, { 7.4f, 14.1f } }),
            LineArt::Line({ { 7.4f, 14.1f }, { 7.4f, 19.0f } }),
            LineArt::Line({ { 15.4f, 14.1f }, { 15.4f, 19.0f } }),
            LineArt::Line({ { 4.0f, 15.6f }, { 4.0f, 19.0f } }),
            LineArt::Line({ { 18.8f, 15.6f }, { 18.8f, 19.0f } }),
            LineArt::Solid({ { 2.5f, 18.8f }, { 20.3f, 18.8f }, { 20.3f, 20.4f }, { 2.5f, 20.4f } }),
            LineArt::Solid({ { 8.0f, 20.4f }, { 14.8f, 20.4f }, { 14.5f, 21.8f }, { 8.3f, 21.8f } })
        };
    }
    else if (id == 807) {
        art.strokes = {
            LineArt::Solid({ { 11.3f, 2.2f }, { 12.7f, 2.2f }, { 12.7f, 3.9f }, { 11.3f, 3.9f } }),
            LineArt::Closed({ { 9.9f, 3.9f }, { 14.1f, 3.9f }, { 14.1f, 8.3f }, { 9.9f, 8.3f } }),
            LineArt::Line({ { 9.9f, 4.0f }, { 8.2f, 4.0f }, { 8.2f, 6.6f } }),
            LineArt::Line({ { 14.1f, 4.0f }, { 15.8f, 4.0f }, { 15.8f, 6.6f } }),
            LineArt::Solid({ { 9.9f, 8.3f }, { 14.1f, 8.3f }, { 14.1f, 13.3f }, { 9.9f, 13.3f } }),
            LineArt::Solid({ { 2.4f, 14.0f }, { 21.6f, 14.0f }, { 19.3f, 17.2f }, { 4.7f, 17.2f } }),
            LineArt::Line({ { 2.4f, 14.0f }, { 2.4f, 12.7f }, { 4.8f, 12.7f } }),
            LineArt::Line({ { 21.6f, 14.0f }, { 21.6f, 12.7f }, { 19.2f, 12.7f } }),
            LineArt::Solid({ { 8.5f, 13.8f }, { 8.5f, 12.9f }, { 15.5f, 12.9f }, { 15.5f, 13.8f } }),
            LineArt::Solid({ { 9.0f, 17.2f }, { 15.0f, 17.2f }, { 15.7f, 20.2f }, { 8.3f, 20.2f } }),
            LineArt::Line({ { 9.0f, 20.2f }, { 7.0f, 21.8f } }),
            LineArt::Line({ { 15.0f, 20.2f }, { 17.0f, 21.8f } }),
            LineArt::Line({ { 11.4f, 21.8f }, { 12.6f, 21.8f } })
        };
    }
    else if (id == 804 || id == 808) {
        art.strokes = {
            LineArt::Solid({ { 11.3f, 2.3f }, { 12.7f, 2.3f }, { 15.5f, 7.7f }, { 15.5f, 8.2f }, { 8.5f, 8.2f }, { 8.5f, 7.7f } }),
            LineArt::Closed({ { 8.5f, 8.2f }, { 15.5f, 8.2f }, { 15.5f, 12.7f }, { 8.5f, 12.7f } }),
            LineArt::Line({ { 10.0f, 8.2f }, { 10.0f, 12.7f } }),
            LineArt::Line({ { 14.0f, 8.2f }, { 14.0f, 12.7f } }),
            LineArt::Line({ { 8.5f, 12.7f }, { 6.7f, 12.7f }, { 2.3f, 17.3f }, { 2.3f, 19.0f } }),
            LineArt::Line({ { 15.5f, 12.7f }, { 17.3f, 12.7f }, { 21.7f, 17.3f }, { 21.7f, 19.0f } }),
            LineArt::Closed({ { 10.0f, 12.7f }, { 14.0f, 12.7f }, { 14.0f, 17.5f }, { 10.0f, 17.5f } }),
            LineArt::Line({ { 6.7f, 15.5f }, { 10.0f, 15.5f } }),
            LineArt::Line({ { 14.0f, 15.5f }, { 17.3f, 15.5f } }),
            LineArt::Solid({ { 2.3f, 18.7f }, { 21.7f, 18.7f }, { 22.5f, 20.1f }, { 1.5f, 20.1f } }),
            LineArt::Line({ { 8.3f, 21.7f }, { 9.8f, 21.7f }, { 9.8f, 20.1f } }),
            LineArt::Line({ { 15.7f, 21.7f }, { 14.2f, 21.7f }, { 14.2f, 20.1f } })
        };
    }
    else if (id >= 809) {
        art.strokes = {
            LineArt::Solid({ { 11.3f, 3.7f }, { 12.7f, 3.7f }, { 14.1f, 6.7f }, { 14.1f, 9.6f }, { 9.9f, 9.6f }, { 9.9f, 6.7f } }),
            LineArt::Closed({ { 9.9f, 9.6f }, { 14.1f, 9.6f }, { 14.1f, 14.0f }, { 9.9f, 14.0f } }),
            LineArt::Line({ { 6.7f, 9.5f }, { 6.7f, 15.5f }, { 9.9f, 15.5f }, { 9.9f, 14.0f } }),
            LineArt::Line({ { 17.3f, 9.5f }, { 17.3f, 15.5f }, { 14.1f, 15.5f }, { 14.1f, 14.0f } }),
            LineArt::Line({ { 2.4f, 12.4f }, { 2.4f, 20.2f } }),
            LineArt::Line({ { 21.6f, 12.4f }, { 21.6f, 20.2f } }),
            LineArt::Solid({ { 1.5f, 21.2f }, { 6.7f, 17.0f }, { 17.3f, 17.0f }, { 22.5f, 21.2f } }),
            LineArt::Solid({ { 11.3f, 21.2f }, { 12.7f, 21.2f }, { 12.7f, 22.6f }, { 11.3f, 22.6f } })
        };
    }
    else {
        art.strokes = {
            LineArt::Solid({ { 11.3f, 2.3f }, { 12.7f, 2.3f }, { 14.1f, 5.3f }, { 14.1f, 8.2f }, { 9.9f, 8.2f }, { 9.9f, 5.3f } }),
            LineArt::Closed({ { 9.9f, 8.2f }, { 14.1f, 8.2f }, { 14.1f, 12.6f }, { 9.9f, 12.6f } }),
            LineArt::Line({ { 6.7f, 11.0f }, { 6.7f, 14.2f }, { 9.9f, 14.2f }, { 9.9f, 12.6f } }),
            LineArt::Line({ { 17.3f, 11.0f }, { 17.3f, 14.2f }, { 14.1f, 14.2f }, { 14.1f, 12.6f } }),
            LineArt::Solid({ { 1.5f, 20.2f }, { 6.7f, 15.7f }, { 17.3f, 15.7f }, { 22.5f, 20.2f } }),
            LineArt::Solid({ { 11.3f, 20.2f }, { 12.7f, 20.2f }, { 12.7f, 22.2f }, { 11.3f, 22.2f } })
        };
    }

    // Left mark
    if (id == 801 || id == 811) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 7.0f }, { 2.0f, 2.0f }, { 6.0f, 2.0f }, { 6.0f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 4.7f }, { 6.0f, 4.7f } }));
    }
    else if (id == 802) {
        art.strokes.push_back(LineArt::Line({ { 6.0f, 2.0f }, { 2.0f, 2.0f }, { 2.0f, 8.0f }, { 6.0f, 8.0f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 5.0f }, { 4.3f, 5.0f } }));
    }
    else if (id == 803 || id == 810 || id == 812 || id == 813) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 2.0f }, { 6.0f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 6.0f, 2.0f }, { 2.0f, 7.0f } }));
    }
    else if (id == 804) {
        art.strokes.push_back(LineArt::Line({ { 1.4f, 5.8f }, { 1.4f, 2.0f }, { 2.4f, 2.0f }, { 4.1f, 4.0f }, { 5.9f, 2.0f }, { 6.9f, 2.0f }, { 6.9f, 5.8f } }));
    }
    else if (id == 806) {
        art.rings.push_back(LineArt::Circle(4.0f, 4.5f, 2.3f));
    }
    else if (id == 807) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 2.0f }, { 2.5f, 5.2f }, { 4.0f, 7.0f }, { 5.5f, 5.2f }, { 6.0f, 2.0f } }));
    }
    else if (id == 808) {
        art.strokes.push_back(LineArt::Line({ { 1.4f, 2.0f }, { 1.4f, 5.7f }, { 2.7f, 5.7f }, { 4.1f, 3.9f }, { 5.5f, 5.7f }, { 6.9f, 5.7f }, { 6.9f, 2.0f } }));
    }
    else if (id == 809) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 2.0f }, { 2.0f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 6.0f, 2.0f }, { 6.0f, 7.0f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 4.0f }, { 6.0f, 4.0f } }));
    }

    // Right mark
    if (id == 801 || id == 802 || id == 805 || id == 806 || id == 809 || id == 811 || id == 814) {
        art.strokes.push_back(LineArt::Line({ { 17.0f, 5.9f }, { 17.0f, 2.0f }, { 18.0f, 2.0f }, { 20.7f, 5.3f }, { 21.7f, 5.9f }, { 21.7f, 2.0f } }));
    }
    else if (id == 812) {
        art.strokes.push_back(LineArt::Line({ { 16.3f, 7.0f }, { 16.3f, 2.0f }, { 19.1f, 5.1f }, { 21.9f, 2.0f }, { 21.9f, 7.0f } }));
    }
    return art;
}

#endif
