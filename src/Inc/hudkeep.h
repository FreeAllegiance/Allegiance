#ifndef _HUDKEEP_H_
#define _HUDKEEP_H_

#include "hudstarts.h"
#include "hudmine.h"

inline bool ShowsEmptyParts(bool pointer, bool loose, bool settingsOpen)
{
    return settingsOpen || (pointer && loose);
}

enum class KeptLook { Mine, Before };

inline std::string KeptSizeKey(KeptLook look, int screen, const std::string& part, bool high)
{
    std::string key = MineSizeKey(screen, part);
    if (key.empty())
        return {};
    if (look == KeptLook::Before)
        key.replace(0, 7, "HudBefore");
    return high ? key + "_high" : key;
}

inline bool LightsHudStart(const HudStartValues& start, int style, const std::vector<int>& sizes,
                           int bars, const std::vector<int>& grounds)
{
    return (!sizes.empty() || start.style == GetHudStart(HudStart::Classic).style)
        && MatchesHudStart(start, style, sizes, bars, grounds);
}

inline bool PartDiffers(int wide, int high, bool hasHigh)
{
    return wide != 100 || (hasHigh && high != 100);
}

struct WantedSize
{
    int wide = 0;
    int high = 0;
};

inline std::string WriteWantedSize(WantedSize size)
{
    if (!ValidMineSize(size.wide) || !ValidMineSize(size.high))
        return {};
    return std::to_string(size.wide) + " " + std::to_string(size.high);
}

inline bool ReadWantedSize(const std::string& text, WantedSize& size)
{
    if (text.find_first_not_of("0123456789 \t\r\n") != std::string::npos)
        return false;
    std::istringstream in(text);
    WantedSize saved;
    if (!(in >> saved.wide >> saved.high) || !ValidMineSize(saved.wide) || !ValidMineSize(saved.high))
        return false;
    in >> std::ws;
    if (!in.eof())
        return false;
    size = saved;
    return true;
}

#endif
