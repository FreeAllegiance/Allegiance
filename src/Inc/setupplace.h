#ifndef _SETUPPLACE_H_
#define _SETUPPLACE_H_

// Where Game setup lies in the hangar with the live sector, and what it leaves for the sector: from under the base's state down to the
// chat, at the left of the panel. create_beside_setup in Artwork/menubase/livebase.lua and Artwork/menubase/setuppanel.lua have the same
// numbers, in the units of their two designs. This takes plain values and needs no other header of the game, so tests can call it.
#include <algorithm>

// In pixels from the top left corner of the window
struct SpaceBesideSetup
{
    float left, top, right, bottom;
};

inline SpaceBesideSetup GetSpaceBesideSetup(float width, float height)
{
    const bool bNarrow = width < height * 1.5f; // narrow_below
    const float scale = std::min(width / (bNarrow ? 1024.0f : 1366.0f), height / 768.0f);
    const float margin = bNarrow ? 14.0f : 16.0f;
    const float panel = (bNarrow ? 672.0f : 840.0f) + (bNarrow ? 12.0f : 16.0f); // with the gap beside it
    const float above = 146.0f;                         // orders, money and the base, also with a new order
    const float below = 76.0f + 10.0f + 150.0f + 8.0f;  // Launch and the chat
    return { margin * scale, (margin + above) * scale, width - (margin + panel) * scale, height - (margin + below) * scale };
}

#endif
