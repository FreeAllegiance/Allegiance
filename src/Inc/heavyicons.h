#ifndef _HEAVYICONS_H_
#define _HEAVYICONS_H_

#include "lineart.h"
#include <string>

constexpr bool c_bSharpHeavyIcons = true;

inline const char* GetHeavyName(int id)
{
    static const char* const names[] = {
        "dn_hicardrn", "dn_hicardrl", "dn_hicardre", "dn_hicaratk", "dn_hiass",
        "dn_hicrv", "dn_hifrg", "dn_hides", "dn_hidev", "dn_hicrs", "dn_hibtl", "dn_hibtc",
        "dn_hifrgatk", "dn_hidesatk", "dn_hidevatk", "dn_hiatk", "dn_hicrslt", "dn_hicrsatk", "dn_hicrsass"
    };
    return id >= 301 && id <= 319 ? names[id - 301] : "";
}

inline int GetHeavyId(const std::string& name, bool on = c_bSharpHeavyIcons)
{
    if (!on)
        return 0;

    std::string lower = name;
    for (char& ch : lower)
        if (ch >= 'A' && ch <= 'Z')
            ch = char(ch - 'A' + 'a');
    for (int id = 301; id <= 319; ++id)
        if (lower == GetHeavyName(id))
            return id;
    return 0;
}

inline std::string GetHeavyFile(int id, bool on = c_bSharpHeavyIcons)
{
    const char* name = GetHeavyName(id);
    return on && *name ? std::string("fleet-") + name : std::string();
}

inline LineArt GetHeavyArt(int id, bool on = c_bSharpHeavyIcons)
{
    if (!on || id < 301 || id > 319)
        return {};

    LineArt art;
    const bool destroyer = id == 308 || id == 314;
    const bool lightDeck = id == 307 || id == 313 || id == 317;
    const bool fullDeck = id == 305 || destroyer || id == 316;
    const bool splitDeck = id == 309 || id == 310 || id == 312 || id == 315 || id >= 318;
    const bool commonHull = lightDeck || fullDeck || splitDeck;

    // Carriers
    if (id <= 304) {
        art.strokes.push_back(LineArt::Closed({ { 9.5f, 10.8f }, { 15.5f, 10.8f }, { 15.5f, 16.8f }, { 9.5f, 16.8f } }));
        art.strokes.push_back(LineArt::Line({ { 12.5f, 6.0f }, { 12.5f, 10.8f } }));
        art.strokes.push_back(LineArt::Line({ { 12.5f, 16.8f }, { 12.5f, 21.5f } }));
        art.strokes.push_back(LineArt::Line({ { 4.0f, 13.8f }, { 9.5f, 13.8f } }));
        art.strokes.push_back(LineArt::Line({ { 15.5f, 13.8f }, { 21.0f, 13.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.5f, 5.0f }, { 10.2f, 7.5f }, { 14.8f, 7.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 12.5f, 22.5f }, { 10.2f, 20.0f }, { 14.8f, 20.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 3.5f, 13.8f }, { 6.0f, 11.5f }, { 6.0f, 16.1f } }));
        art.strokes.push_back(LineArt::Solid({ { 21.5f, 13.8f }, { 19.0f, 11.5f }, { 19.0f, 16.1f } }));
    }
    if (id == 302) {
        art.strokes.push_back(LineArt::Line({ { 2.3f, 2.0f }, { 2.3f, 7.0f }, { 5.6f, 7.0f } }));
    }
    if (id == 303) {
        art.strokes.push_back(LineArt::Line({ { 5.7f, 2.0f }, { 2.3f, 2.0f }, { 2.3f, 8.0f }, { 5.7f, 8.0f } }));
        art.strokes.push_back(LineArt::Line({ { 2.3f, 5.0f }, { 4.7f, 5.0f } }));
    }
    if (id == 304 || id == 316) {
        art.strokes.push_back(LineArt::Line({ { 2.0f, 7.2f }, { 2.0f, 2.2f }, { 5.9f, 2.2f }, { 5.9f, 7.2f } }));
        art.strokes.push_back(LineArt::Line({ { 2.0f, 5.2f }, { 5.9f, 5.2f } }));
    }

    // Class letters
    if (id == 307 || id == 313) {
        art.strokes.push_back(LineArt::Line({ { 2.3f, 8.0f }, { 2.3f, 2.2f }, { 5.8f, 2.2f } }));
        art.strokes.push_back(LineArt::Line({ { 2.3f, 5.1f }, { 4.8f, 5.1f } }));
    }
    if (destroyer) {
        art.strokes.push_back(LineArt::Closed({ { 2.1f, 2.0f }, { 4.4f, 2.0f }, { 5.9f, 3.5f }, { 5.9f, 5.5f },
            { 4.4f, 7.0f }, { 2.1f, 7.0f } }));
    }
    if (id == 309 || id == 315) {
        art.strokes.push_back(LineArt::Closed({ { 2.1f, 2.0f }, { 4.4f, 2.0f }, { 5.9f, 3.5f }, { 5.9f, 6.7f },
            { 4.4f, 8.2f }, { 2.1f, 8.2f } }));
    }
    if (id == 310 || id >= 317) {
        art.strokes.push_back(LineArt::Line({ { 5.7f, 2.2f }, { 2.3f, 2.2f }, { 2.3f, 8.0f }, { 5.7f, 8.0f } }));
    }
    if (id == 311 || id == 312) {
        art.strokes.push_back(LineArt::Closed({ { 1.9f, 1.8f }, { 4.3f, 1.8f }, { 5.5f, 2.8f }, { 5.5f, 4.0f },
            { 4.3f, 5.0f }, { 5.5f, 6.0f }, { 5.5f, 7.2f }, { 4.3f, 8.2f },
            { 1.9f, 8.2f } }));
        art.strokes.push_back(LineArt::Line({ { 1.9f, 5.0f }, { 4.3f, 5.0f } }));
    }

    // Corvette
    if (id == 306) {
        art.strokes.push_back(LineArt::Solid({ { 9.7f, 3.8f }, { 11.2f, 2.2f }, { 12.8f, 2.2f }, { 14.3f, 3.8f } }));
        art.strokes.push_back(LineArt::Line({ { 9.7f, 3.8f }, { 9.7f, 7.0f }, { 14.3f, 7.0f }, { 14.3f, 3.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 9.3f, 6.8f }, { 14.7f, 6.8f }, { 17.0f, 8.4f }, { 7.0f, 8.4f } }));
        art.strokes.push_back(LineArt::Line({ { 9.7f, 8.4f }, { 9.7f, 21.5f } }));
        art.strokes.push_back(LineArt::Line({ { 14.3f, 8.4f }, { 14.3f, 21.5f } }));
        art.strokes.push_back(LineArt::Line({ { 7.0f, 11.3f }, { 17.0f, 11.3f } }));
        art.strokes.push_back(LineArt::Line({ { 5.3f, 14.0f }, { 5.3f, 18.8f }, { 7.3f, 20.0f } }));
        art.strokes.push_back(LineArt::Line({ { 18.7f, 14.0f }, { 18.7f, 18.8f }, { 16.7f, 20.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 5.3f, 16.0f }, { 9.0f, 14.2f }, { 15.0f, 14.2f }, { 18.7f, 16.0f },
            { 18.7f, 18.6f }, { 5.3f, 18.6f } }));
    }

    // The battleship has a forked bow and wider decks.
    if (commonHull) {
        art.strokes.push_back(LineArt::Solid({ { 9.8f, 3.8f }, { 11.2f, 2.2f }, { 12.8f, 2.2f }, { 14.2f, 3.8f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 3.8f }, { 9.8f, 7.0f }, { 14.2f, 7.0f }, { 14.2f, 3.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 9.8f, 7.0f }, { 14.2f, 7.0f }, { 16.2f, 9.0f }, { 7.8f, 9.0f } }));
    }
    if (id == 311) {
        art.strokes.push_back(LineArt::Solid({ { 11.3f, 2.2f }, { 12.7f, 2.2f }, { 12.7f, 6.3f }, { 11.3f, 6.3f } }));
        art.strokes.push_back(LineArt::Line({ { 8.0f, 3.5f }, { 8.0f, 9.0f } }));
        art.strokes.push_back(LineArt::Line({ { 16.0f, 3.5f }, { 16.0f, 9.0f } }));
        art.strokes.push_back(LineArt::Line({ { 8.0f, 6.3f }, { 16.0f, 6.3f } }));
        art.strokes.push_back(LineArt::Line({ { 9.4f, 6.3f }, { 9.4f, 9.0f } }));
        art.strokes.push_back(LineArt::Line({ { 14.6f, 6.3f }, { 14.6f, 9.0f } }));
        art.strokes.push_back(LineArt::Line({ { 7.2f, 9.0f }, { 16.8f, 9.0f } }));
        art.strokes.push_back(LineArt::Solid({ { 7.2f, 9.0f }, { 9.4f, 9.0f }, { 9.4f, 12.2f }, { 3.8f, 12.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 16.8f, 9.0f }, { 14.6f, 9.0f }, { 14.6f, 12.2f }, { 20.2f, 12.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 8.4f, 12.2f }, { 10.0f, 12.2f }, { 10.0f, 18.8f }, { 8.4f, 18.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 14.0f, 12.2f }, { 15.6f, 12.2f }, { 15.6f, 18.8f }, { 14.0f, 18.8f } }));
        art.strokes.push_back(LineArt::Line({ { 5.5f, 15.5f }, { 18.5f, 15.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 5.5f, 18.8f }, { 9.8f, 18.8f }, { 9.8f, 22.4f }, { 2.1f, 22.4f } }));
        art.strokes.push_back(LineArt::Solid({ { 14.2f, 18.8f }, { 18.5f, 18.8f }, { 21.9f, 22.4f }, { 14.2f, 22.4f } }));
    }
    if (fullDeck) {
        art.strokes.push_back(LineArt::Solid({ { 7.8f, 9.0f }, { 16.2f, 9.0f }, { 19.0f, 12.2f }, { 5.0f, 12.2f } }));
    }

    // Frigate and light cruiser
    if (lightDeck) {
        art.strokes.push_back(LineArt::Solid({ { 7.8f, 9.0f }, { 16.2f, 9.0f }, { 17.5f, 10.6f }, { 6.5f, 10.6f } }));
        art.strokes.push_back(LineArt::Solid({ { 6.5f, 10.6f }, { 9.8f, 10.6f }, { 9.8f, 12.2f }, { 5.0f, 12.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 14.2f, 10.6f }, { 17.5f, 10.6f }, { 19.0f, 12.2f }, { 14.2f, 12.2f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 13.8f }, { 14.2f, 13.8f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 17.2f }, { 14.2f, 17.2f } }));
    }
    if (splitDeck) {
        art.strokes.push_back(LineArt::Solid({ { 7.8f, 9.0f }, { 9.8f, 9.0f }, { 9.8f, 12.2f }, { 5.0f, 12.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 14.2f, 9.0f }, { 16.2f, 9.0f }, { 19.0f, 12.2f }, { 14.2f, 12.2f } }));
    }

    // Waist and stern
    if (commonHull) {
        art.strokes.push_back(LineArt::Line({ { 9.8f, 12.2f }, { 9.8f, 20.4f } }));
        art.strokes.push_back(LineArt::Line({ { 14.2f, 12.2f }, { 14.2f, 20.4f } }));
        art.strokes.push_back(LineArt::Line({ { 6.6f, 15.5f }, { 9.8f, 15.5f } }));
        art.strokes.push_back(LineArt::Line({ { 14.2f, 15.5f }, { 17.4f, 15.5f } }));
        art.strokes.push_back(LineArt::Solid({ { 6.8f, 18.8f }, { 9.8f, 18.8f }, { 9.8f, 22.4f }, { 3.5f, 22.4f },
            { 3.5f, 21.8f } }));
        art.strokes.push_back(LineArt::Solid({ { 14.2f, 18.8f }, { 17.2f, 18.8f }, { 20.5f, 21.8f }, { 20.5f, 22.4f },
            { 14.2f, 22.4f } }));
    }
    if (destroyer) {
        art.strokes.push_back(LineArt::Line({ { 9.8f, 13.4f }, { 14.2f, 13.4f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 17.6f }, { 14.2f, 17.6f } }));
    }
    if ((fullDeck && !destroyer) || splitDeck) {
        art.strokes.push_back(LineArt::Line({ { 9.8f, 15.5f }, { 14.2f, 15.5f } }));
    }
    if (fullDeck) {
        art.strokes.push_back(LineArt::Solid({ { 9.8f, 18.8f }, { 14.2f, 18.8f }, { 14.2f, 22.4f }, { 9.8f, 22.4f } }));
    }
    if (lightDeck) {
        art.strokes.push_back(LineArt::Solid({ { 9.8f, 20.4f }, { 14.2f, 20.4f }, { 14.2f, 22.4f }, { 9.8f, 22.4f } }));
    }
    if (splitDeck || id == 311) {
        art.strokes.push_back(LineArt::Line({ { 9.8f, 12.2f }, { 14.2f, 12.2f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 18.8f }, { 14.2f, 18.8f } }));
        art.strokes.push_back(LineArt::Line({ { 9.8f, 22.4f }, { 14.2f, 22.4f } }));
    }

    // Corner arrow and assault mark
    if (id <= 305 || (id >= 313 && id != 317)) {
        art.strokes.push_back(LineArt::Line({ { 22.4f, 1.6f }, { 18.8f, 5.2f } }));
        art.strokes.push_back(LineArt::Solid({ { 18.6f, 2.0f }, { 18.6f, 5.4f }, { 22.0f, 5.4f } }));
    }
    if (id == 305 || id == 319) {
        art.strokes.push_back(LineArt::Line({ { 21.0f, 7.9f }, { 21.0f, 11.1f } }));
        art.strokes.push_back(LineArt::Line({ { 19.5f, 9.5f }, { 22.5f, 9.5f } }));
    }
    return art;
}

#endif
