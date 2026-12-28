#ifndef _MENUSIZE_H_
#define _MENUSIZE_H_

// The sizes of a menu in the look of the new screens (src/engine/menu.cpp). They grow with the window, and a menu with more lines
// than fit gets smaller ones. They take plain numbers and need no other header, so tests can call them.

#include <algorithm>

struct MenuSizes
{
    int line;       // the height of a line
    int narrow;     // of an empty line or a rule
    int font;       // the height of the letters' line, for CreateEngineFont
    int edge;       // the width of the outline
    int pad;        // between the outline and the lines
    int radius;     // of the corners

    int GetHeight(int cLines, int cNarrow) const { return cLines * line + cNarrow * narrow + 2 * (edge + pad); }
};

const int c_menuMargin = 10;    // the main menu opens this far from the bottom of the window, in pixels

inline MenuSizes GetMenuSizes(int heightWindow, int cLines, int cNarrow)
{
    const float scale = std::max(heightWindow, 1) / 768.0f;
    auto fnScaled = [scale](float size) { return std::max(1, (int)(size * scale + 0.5f)); };

    MenuSizes sizes;
    sizes.edge = fnScaled(1);
    sizes.pad = fnScaled(8);
    sizes.radius = fnScaled(12);

    // smaller letters than this can't be read, so an even longer menu is cut off
    const int lineMin = 13;
    sizes.line = std::max(fnScaled(21), lineMin);
    for (;; --sizes.line) {
        sizes.narrow = std::max(sizes.line * 2 / 5, 3);
        sizes.font = sizes.line * 6 / 7;
        if (sizes.line <= lineMin || sizes.GetHeight(cLines, cNarrow) <= heightWindow - 2 * c_menuMargin)
            return sizes;
    }
}

// The same with letters of a given size. When the lines don't fit, they get closer together first, and only then the letters get smaller.
inline MenuSizes GetMenuSizesForFont(int heightWindow, int cLines, int cNarrow, int font)
{
    MenuSizes sizes = GetMenuSizes(heightWindow, 0, 0); // for all that doesn't depend on the letters
    const int lineMin = 13;
    sizes.line = std::max(font * 7 / 6, lineMin);
    for (;; --sizes.line) {
        sizes.narrow = std::max(sizes.line * 2 / 5, 3);
        sizes.font = std::min(font, sizes.line);
        if (sizes.line <= lineMin || sizes.GetHeight(cLines, cNarrow) <= heightWindow - 2 * c_menuMargin)
            return sizes;
    }
}

// How high the letters' line of the chat is in the new screens: the sums of Artwork/flying/chat.lua and, in a base, of
// Artwork/menubase/chat.lua. textSize is the setting "Chat text size", from 1 to 3.
inline int GetChatFontHeight(int widthWindow, int heightWindow, int textSize, bool bFlying)
{
    const float width = (float)std::max(widthWindow, 1);
    const float height = (float)std::max(heightWindow, 1);
    const bool bNarrow = width / height < 1.5f;
    const float scale = bFlying
        ? std::min(width / 1366, height / 768) * (bNarrow ? 1366 / 1024.0f : 1.0f)
        : std::min(width / (bNarrow ? 1024 : 1366), height / 768);
    const int size = bFlying ? textSize + 13 + std::max(0, textSize - 2) : textSize * 3 + 9;
    return std::max(17, (int)(scale * size * 1.2f + 0.5f));
}

// A menu can open under a mouse that lies still. That must not choose a line, so the mouse counts once it has gone this far from where
// it was when the menu opened. A bump of the table isn't enough.
inline bool HasMenuMouseMoved(float xOpened, float yOpened, float x, float y)
{
    const float tolerance = 3;     // pixels
    return std::max(x - xOpened, xOpened - x) > tolerance || std::max(y - yOpened, yOpened - y) > tolerance;
}

#endif
