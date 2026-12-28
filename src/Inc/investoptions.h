#ifndef _INVESTOPTIONS_H_
#define _INVESTOPTIONS_H_

constexpr bool c_bInvestOptions = true;

// 0 means All.
inline int InvestRows(int saved, bool on = c_bInvestOptions)
{
    return on && (saved == 4 || saved == 0) ? saved : 7;
}

// available is the number of complete rows that fit.
inline int InvestVisibleRows(int saved, int available, int count)
{
    if (available <= 0 || count <= 0)
        return 0;
    const int rows = InvestRows(saved);
    const int fit = available < count ? available : count;
    return rows && rows < fit ? rows : fit;
}

inline bool InvestAudioOption(int saved, bool on = c_bInvestOptions)
{
    return !on || saved != 0;
}

#endif
