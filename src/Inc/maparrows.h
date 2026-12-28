#ifndef _MAPARROWS_H_
#define _MAPARROWS_H_

constexpr bool c_bMapArrowsTogether = true;

inline bool CanUseMapInput(bool bTurning, bool bF3, bool bArrow, bool bTogether = c_bMapArrowsTogether)
{
    return !bTurning || (bTogether && bF3 && bArrow);
}

#endif
