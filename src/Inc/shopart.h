#ifndef _SHOPART_H_
#define _SHOPART_H_

#include <string>

constexpr bool c_bShopArt = true;

struct ShopArt
{
    std::string key;
    int width = 0;
    int height = 0;
    int gap = 0;
};

inline ShopArt GetShopArt(const std::string& model, bool hull, bool choice, bool enabled = c_bShopArt)
{
    if (!enabled || model.empty())
        return {};

    std::string key = hull ? "i" : "l";
    for (char c : model)
        key += c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    key += "bmp";
    return { key, choice ? 48 : 0, choice ? 18 : 0, choice ? 4 : 0 };
}

#endif
