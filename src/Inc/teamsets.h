#ifndef _TEAMSETS_H_
#define _TEAMSETS_H_

constexpr bool c_bTeamSets = true;

inline int TeamSlot(int side, int ours)
{
    if (side < 0 || side >= 6 || ours < 0 || ours >= 6)
        return -1;
    if (side == ours)
        return 0;
    return side < ours ? side + 1 : side;
}

inline int VividColor(int index)
{
    static const int colors[] = {
        0xe8c62f, 0x4aa3ff, 0xff8a2b, 0x3fd6a8, 0xd77bff, 0xff5a78, 0xf2f2f2
    };
    return index >= 0 && index < 7 ? colors[index] : -1;
}

inline int ReadyTeamColor(int set, int side, int ours, bool enabled = c_bTeamSets)
{
    if (!enabled || set != 1)
        return -1;
    const int slot = TeamSlot(side, ours);
    // Orange comes before blue in the ready set.
    return VividColor(slot == 1 ? 2 : slot == 2 ? 1 : slot);
}

inline int NextTeamSet(int set)
{
    return set == 0 ? 1 : 0;
}

#endif
