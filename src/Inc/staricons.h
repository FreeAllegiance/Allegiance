#ifndef _STARICONS_H_
#define _STARICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpStarIcons = true;

inline const char* GetStarName(int id)
{
    static const char* const names[] = {
        "dn_hsgar", "dn_hsgaradv", "dn_hsout", "dn_hssup", "dn_hssupadv", "dn_hsexp", "dn_hsexpadv",
        "dn_hstac", "dn_hstacadv", "dn_hspal", "dn_hsres", "dn_hstrn", "dn_hsgarass", "dn_hssupass",
        "dn_hsexpass", "dn_hstacass"
    };
    return id >= 401 && id <= 416 ? names[id - 401] : "";
}

inline int GetStarId(const std::string& name, bool on = c_bSharpStarIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 401; id <= 416; ++id)
        if (lower == GetStarName(id))
            return id;
    return 0;
}

inline std::string GetStarFile(int id, bool on = c_bSharpStarIcons)
{
    const char* name = GetStarName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetStarArt(int id, bool on = c_bSharpStarIcons)
{
    if (!on || id < 401 || id > 416)
        return {};

    LineArt art;
    if (id == 403) {
        art.strokes.push_back(LineArt::Closed({
            {12.0f, 3.5f}, {14.5f, 12.5f}, {21.5f, 20.5f}, {12.0f, 17.5f}, {2.5f, 20.5f}, {9.5f, 12.5f}
        }));
    } else if (id == 411 || id == 412) {
        art.strokes.push_back(LineArt::Closed({
            {12.0f, 4.0f}, {14.5f, 11.0f}, {21.5f, 13.5f}, {14.5f, 16.0f},
            {12.0f, 22.5f}, {9.5f, 16.0f}, {2.5f, 13.5f}, {9.5f, 11.0f}
        }));
    } else {
        const LineArt::Points star = {
            {12.0f, 4.0f}, {14.5f, 10.5f}, {21.5f, 11.0f}, {16.0f, 15.0f}, {18.0f, 21.5f},
            {12.0f, 17.5f}, {6.0f, 21.5f}, {8.0f, 15.0f}, {2.5f, 11.0f}, {9.5f, 10.5f}
        };
        if (id == 402 || id == 405 || id == 407 || id == 409 || id >= 413) {
            // Fill the pentagon and each tip.
            art.strokes.push_back(LineArt::Solid({ star[1], star[3], star[5], star[7], star[9] }));
            for (size_t i = 0; i < star.size(); i += 2)
                art.strokes.push_back(LineArt::Solid({ star[i ? i - 1 : 9], star[i], star[i + 1] }));
        } else {
            art.strokes.push_back(LineArt::Closed(star));
        }
    }

    switch (id) {
    case 403: // O
        art.strokes.push_back(LineArt::Closed({ {2.0f, 2.0f}, {6.5f, 2.0f}, {6.5f, 8.0f}, {2.0f, 8.0f} }));
        break;
    case 404: case 405: case 414: // S
        art.strokes.push_back(LineArt::Line({
            {6.5f, 2.0f}, {2.0f, 2.0f}, {2.0f, 5.0f}, {6.5f, 5.0f}, {6.5f, 8.0f}, {2.0f, 8.0f}
        }));
        break;
    case 406: case 407: case 415: // E
        art.strokes.push_back(LineArt::Line({ {6.5f, 2.0f}, {2.0f, 2.0f}, {2.0f, 8.0f}, {6.5f, 8.0f} }));
        art.strokes.push_back(LineArt::Line({ {2.0f, 5.0f}, {5.0f, 5.0f} }));
        break;
    case 408: case 409: case 412: case 416: // T
        art.strokes.push_back(LineArt::Line({ {2.0f, 2.0f}, {8.0f, 2.0f} }));
        art.strokes.push_back(LineArt::Line({ {5.0f, 2.0f}, {5.0f, 8.0f} }));
        break;
    case 410: case 411: // P and R
        art.strokes.push_back(LineArt::Line({
            {2.0f, 8.0f}, {2.0f, 2.0f}, {6.5f, 2.0f}, {6.5f, 5.0f}, {2.0f, 5.0f}
        }));
        if (id == 411)
            art.strokes.push_back(LineArt::Line({ {4.0f, 5.0f}, {6.5f, 8.0f} }));
        break;
    }

    if (id >= 412) {
        art.strokes.push_back(LineArt::Line({ {22.5f, 1.5f}, {18.5f, 5.5f} }));
        art.strokes.push_back(LineArt::Line({ {18.5f, 1.5f}, {18.5f, 5.5f}, {22.5f, 5.5f} }));
    }
    if (id >= 413) {
        art.strokes.push_back(LineArt::Line({ {20.75f, 15.25f}, {20.75f, 18.75f} }));
        art.strokes.push_back(LineArt::Line({ {19.0f, 17.0f}, {22.5f, 17.0f} }));
    }
    return art;
}

#endif
