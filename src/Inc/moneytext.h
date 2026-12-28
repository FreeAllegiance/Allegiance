#ifndef _MONEYTEXT_H_
#define _MONEYTEXT_H_

#include <string>

// An amount of money as the player reads it, such as $1,000,000. It needs only the standard library, so tests can call it.
inline std::string GetMoneyText(long long money)
{
    std::string str = std::to_string(money < 0 ? -money : money);
    for (int i = (int)str.size() - 3; i > 0; i -= 3)
        str.insert(i, ",");
    return (money < 0 ? "-$" : "$") + str;
}

#endif
