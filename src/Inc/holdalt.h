#ifndef _HOLDALT_H_
#define _HOLDALT_H_

constexpr bool c_bHoldAltKeys = true;
constexpr int c_noHoldKey = -1; // no command on this key

inline bool KeepsAltForWindows(int vk)
{
    // F4, Enter, Tab, Esc and Space
    return vk == 0x73 || vk == 0x0D || vk == 0x09 || vk == 0x1B || vk == 0x20;
}

inline int KeyWithHeldAlt(int vk, int withAlt, int withoutAlt, bool held, bool enabled = c_bHoldAltKeys)
{
    if (enabled && held && withAlt == c_noHoldKey && !KeepsAltForWindows(vk))
        return withoutAlt;
    return withAlt;
}

inline bool WorksWithHeldAlt(int vk, bool altHasOwn, bool enabled = c_bHoldAltKeys)
{
    return enabled && !altHasOwn && !KeepsAltForWindows(vk);
}

#endif
