#ifndef _HUDTABLE_H_
#define _HUDTABLE_H_

#include <string>
#include <vector>

constexpr bool c_bHudTable = true;

struct HudTableRow
{
    std::string name;
    int ground = -1;
    int part = -1;
    int cockpit = -1;
};

inline std::vector<HudTableRow> GetHudTable(const std::vector<std::string>& parts, bool hangar, bool enabled = c_bHudTable)
{
    if (!enabled)
        return {};

    const char* const names[] = {
        "Map", "Weapons", "Cargo", "Target", "News and votes", "Messages",
        "Chat", "Round bars", "Sector window", "Live hangar", "Everything else"
    };
    std::vector<HudTableRow> rows;
    for (const char* name : names)
        rows.push_back({ name, (int)rows.size() });
    rows[3].cockpit = 0;
    rows[7].cockpit = 1;

    const char* const frames[] = { "map", "weapons", "cargo", "target", "news", "tips", "chat" };
    for (int i = 0; i < (int)parts.size(); ++i) {
        int ground = -1;
        if (hangar) {
            if (parts[i] == "chat")
                ground = 9;
        }
        else {
            for (int j = 0; j < 7; ++j)
                if (parts[i] == frames[j])
                    ground = j;
        }
        if (ground >= 0 && rows[ground].part < 0)
            rows[ground].part = i;
        else
            rows.push_back({ parts[i], -1, i });
    }
    return rows;
}

inline int HudTablePercent(float fraction)
{
    if (fraction <= 0.0f) return 60;
    if (fraction >= 1.0f) return 250;
    return 60 + (int)(fraction * 38.0f + 0.5f) * 5;
}

inline float HudTableFraction(int percent)
{
    if (percent <= 60) return 0.0f;
    if (percent >= 250) return 1.0f;
    return (percent - 60) / 190.0f;
}

#endif
