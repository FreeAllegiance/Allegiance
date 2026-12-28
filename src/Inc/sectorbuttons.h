#ifndef _SECTORBUTTONS_H_
#define _SECTORBUTTONS_H_

constexpr bool c_bSectorButtons = true;

enum class SectorButtonClick { Usual, Ignore, Look, Orders };

inline SectorButtonClick GetSectorButtonClick(bool inSpace, bool awake, bool busy, bool special, bool orders, bool canLook,
    bool enabled = c_bSectorButtons)
{
    if (!enabled || !inSpace)
        return SectorButtonClick::Usual;
    if (!awake || busy)
        return SectorButtonClick::Ignore;
    if (special)
        return SectorButtonClick::Usual;
    if (orders)
        return SectorButtonClick::Orders;
    return canLook ? SectorButtonClick::Look : SectorButtonClick::Ignore;
}

#endif
