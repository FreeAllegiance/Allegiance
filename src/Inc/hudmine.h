#ifndef _HUDMINE_H_
#define _HUDMINE_H_

#include <sstream>
#include <string>
#include <vector>

constexpr bool c_bHudMine = true;

struct MineValues
{
    std::vector<int> grounds;
    int bars = 100;
    bool target = true;
    bool center = true;
    int style = 6;
};

inline bool ValidMine(const MineValues& values)
{
    if (values.grounds.size() != 11 || values.bars < 70 || values.bars > 130 || values.style < 0 || values.style > 6)
        return false;
    for (int percent : values.grounds)
        if (percent < 0 || percent > 100)
            return false;
    return true;
}

inline std::string WriteMine(const MineValues& values)
{
    if (!ValidMine(values))
        return {};
    std::ostringstream out;
    out << 1;
    for (int percent : values.grounds)
        out << ' ' << percent;
    out << ' ' << values.bars << ' ' << values.target << ' ' << values.center << ' ' << values.style;
    return out.str();
}

inline bool ReadMine(const std::string& text, MineValues& values)
{
    if (text.find_first_not_of("0123456789 \t\r\n") != std::string::npos)
        return false;
    std::istringstream in(text);
    int version;
    if (!(in >> version) || version != 1)
        return false;
    MineValues saved;
    saved.grounds.resize(11);
    for (int& percent : saved.grounds)
        if (!(in >> percent))
            return false;
    if (!(in >> saved.bars >> saved.target >> saved.center >> saved.style) || !ValidMine(saved))
        return false;
    in >> std::ws;
    if (!in.eof())
        return false;
    values = saved;
    return true;
}

inline std::string MineSizeKey(int screen, std::string part)
{
    const char* const screens[] = { "Flight", "Command", "Hangar" };
    if (screen < 0 || screen > 2 || part.empty())
        return {};
    for (char& ch : part)
        if (ch == ' ')
            ch = '_';
    return std::string("HudMine") + screens[screen] + "_" + part;
}

inline bool ValidMineSize(int percent)
{
    return percent >= 60 && percent <= 250;
}

#endif
