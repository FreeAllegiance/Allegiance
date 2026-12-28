#ifndef _INVESTPROGRESS_H_
#define _INVESTPROGRESS_H_

#include <algorithm>
#include <string>

constexpr bool c_bInvestProgress = true;

struct InvestFill { float gold = 0; float green = 0; };

inline InvestFill InvestBar(int paid, int price, int builtPercent, bool ready, bool justPaid)
{
    if (ready)
        return { 1.0f, 1.0f };
    if (price <= 0 || paid <= 0)
        return {};

    const float gold = std::min(paid, price) / (float)price;
    const float built = justPaid && paid >= price ? 0.0f : std::max(0, builtPercent) / 100.0f;
    return { gold, std::min(gold, built) };
}

inline std::string InvestValue(int paid, int price, int secondsLeft, bool ready, bool justPaid, const std::string& cost)
{
    if (ready)
        return "ready";
    if (price <= 0 || paid <= 0)
        return cost;
    if (paid < price)
        return std::to_string(100LL * paid / price) + "% paid";
    if (justPaid || secondsLeft <= 0)
        return "paid";
    return "Building, " + std::to_string(secondsLeft / 60) + (secondsLeft % 60 < 10 ? ":0" : ":") + std::to_string(secondsLeft % 60);
}

inline bool InvestGesture(int row, int selected, bool twice, bool right, bool on = c_bInvestProgress)
{
    return on && row >= 0 && (right || (twice && row == selected));
}

#endif
