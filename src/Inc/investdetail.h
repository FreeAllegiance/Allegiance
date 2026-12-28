#ifndef _INVESTDETAIL_H_
#define _INVESTDETAIL_H_

#include <string>

constexpr bool c_bInvestDetail = true;

inline int InvestDetailId(int selected, int pointed, bool large, bool on = c_bInvestDetail)
{
    return (on && large) || pointed == -1 ? selected : pointed;
}

inline std::string InvestDuration(int seconds)
{
    if (seconds < 0)
        seconds = 0;
    return std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60);
}

inline std::string InvestPayLabel(int left, int canPay, const std::string& amount)
{
    if (canPay <= 0)
        return "Pay the rest";
    return (canPay >= left ? "Pay the rest, " : "Pay ") + amount;
}

inline std::string InvestCount(int count)
{
    return count < 0 ? "" : "Your team has " + std::to_string(count) + " now.";
}

#endif
