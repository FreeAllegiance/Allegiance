#ifndef _SHIPSTRIP_H_
#define _SHIPSTRIP_H_

#include <string>

constexpr bool c_bShipStrip = true;

struct ShipPage { int first, count, pages; };

inline ShipPage GetShipPage(int total, int page, int capacity, bool on = c_bShipStrip)
{
    if (!on || total <= 0 || capacity <= 0)
        return {};
    if (capacity > 11)
        capacity = 11;
    const int last = (total - 1) / capacity;
    const int first = (page < 0 ? 0 : page > last ? last : page) * capacity;
    return { first, total - first < capacity ? total - first : capacity, last + 1 };
}

inline std::string ShipClassPath(std::string model)
{
    if (model.empty())
        return {};
    for (char& c : model) {
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        else if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_' && c != '-')
            return {};
    }
    return "menubase/pictures/class/" + model + ".png";
}

#endif
