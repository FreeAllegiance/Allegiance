#ifndef _INVESTWINDOW_H_
#define _INVESTWINDOW_H_

#include <string>

constexpr bool c_bLargeInvest = true;

inline bool ShowInvestWindow(bool requested, bool open, bool on = c_bLargeInvest)
{
    return requested && open && on;
}

inline std::string InvestGroupLabel(int group)
{
    static const char* const names[] = { "Buildings", "Garrison", "Supremacy", "Tactical", "Expansion", "Shipyard" };
    return group >= 0 && group < 6 ? names[group] : "";
}

inline bool InvestLocked(int group, bool lit, bool selected)
{
    return group >= 0 && group < 6 && !lit && !selected;
}

#endif
