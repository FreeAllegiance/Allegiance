#ifndef _BUYART_H_
#define _BUYART_H_

constexpr bool c_bInvestArt = true;
constexpr bool c_bClassPictures = true;

struct BuyArt
{
    int kind = 0;
    int inset = 0;
    int step = 0;
};

inline BuyArt GetBuyArt(int type, int equipment, bool large, bool enabled = c_bInvestArt)
{
    if (!enabled)
        return {};

    int kind = 10; // developments, packs and unknown items
    switch (type) {
    case 30: // part
        switch (equipment) {
        case 1: kind = 1; break; // weapon
        case 2: kind = 2; break; // magazine
        case 4: kind = 3; break; // shield
        case 5: kind = 4; break; // cloak
        case 7: kind = 5; break; // afterburner
        case 3: // dispenser
        case 0: kind = 6; break; // chaff launcher
        }
        break;
    case 29: // hull
    case 33: // drone
        kind = large ? 8 : 7;
        break;
    case 31: // station
        kind = 9;
        break;
    }
    return { kind, 4, 1 };
}

#endif
