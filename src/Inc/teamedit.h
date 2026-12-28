#ifndef _TEAMEDIT_H_
#define _TEAMEDIT_H_

#include <array>
#include "teamsets.h"

constexpr bool c_bTeamEdit = c_bTeamSets && true;
using TeamPaint = std::array<int, 6>;

inline TeamPaint StartTeamPaint()
{
    return {{ VividColor(0), VividColor(2), VividColor(1), VividColor(3), VividColor(4), VividColor(5) }};
}

inline int NextPaintSet(int set, bool enabled = c_bTeamEdit)
{
    return enabled && set == 1 ? 2 : NextTeamSet(set);
}

inline int PaintByte(float fraction)
{
    if (!(fraction > 0))
        return 0;
    return fraction >= 1 ? 255 : (int)(fraction * 255.0f + 0.5f);
}

inline int MixPaint(int red, int green, int blue)
{
    auto byte = [](int n) { return n < 0 ? 0 : n > 255 ? 255 : n; };
    return (byte(red) << 16) | (byte(green) << 8) | byte(blue);
}

inline bool PaintFits(const TeamPaint& paint)
{
    for (int i = 0; i < 6; ++i) {
        if (paint[i] <= 0 || paint[i] > 0xffffff)
            return false;
        for (int j = 0; j < i; ++j) {
            // Chat uses three shades. In byte times percent, 0.01 is exactly 255.
            for (int a : { 100, 85, 75 })
                for (int b : { 100, 85, 75 }) {
                    auto close = [&](int shift) {
                        const int diff = ((paint[i] >> shift) & 255) * a - ((paint[j] >> shift) & 255) * b;
                        return diff > -255 && diff < 255;
                    };
                    if (close(16) && close(8) && close(0))
                        return false;
                }
        }
    }
    return true;
}

inline TeamPaint PickPaint(TeamPaint paint, int slot, int rgb)
{
    if (slot < 0 || slot >= 6 || rgb <= 0 || rgb > 0xffffff)
        return paint;
    TeamPaint next = paint;
    for (int i = 0; i < 6; ++i)
        if (paint[i] == rgb)
            next[i] = paint[slot];
    next[slot] = rgb;
    return PaintFits(next) ? next : paint;
}

inline int EditedColor(const TeamPaint& paint, int set, int side, int ours, bool enabled = c_bTeamEdit)
{
    if (!enabled || set != 2)
        return ReadyTeamColor(set, side, ours);
    const int slot = TeamSlot(side, ours);
    if (slot < 0)
        return -1;
    return PaintFits(paint) ? paint[slot] : StartTeamPaint()[slot];
}

#endif
