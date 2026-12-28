#ifndef _HUDPLACES_H_
#define _HUDPLACES_H_

#include "flightchatbox.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

// Where the player put a part of the HUD, such as the chat, how large it is and whether it is pinned. Plain values, so tests can call it. src/WinTrek/hudparts.h does the rest, and Artwork/global/handles.lua draws the bar, the corner and the pin.

// The screens keep places of their own, because each has other things around a part
enum class HudScreen
{
    Flight,     // the cockpit and the views from outside the ship
    Command,    // F3
    Hangar
};
const int c_cHudScreens = 3;
const bool c_bHudGear = false;   // the gear beside the pin. What it opens comes later

struct HudPlace
{
    bool  bMoved = false;       // false: it stands where the game puts it, and nothing below but the pin counts
    float x = 0.0f, y = 0.0f;   // how much of the free room is left of it and over it, 0 to 1. A part in a corner stays there in every size of window
    float size = 1.0f;          // 1 is the size it starts with. Of the chat it is the width
    float high = 1.0f;          // the height if it changes apart from the width
    bool  bPinned = true;       // it can't be moved or sized

    bool operator==(const HudPlace& other) const
    {
        return bMoved == other.bMoved && x == other.x && y == other.y && size == other.size && high == other.high && bPinned == other.bPinned;
    }
};

const float c_hudSizeMin = 0.6f;
const float c_hudSizeMax = 2.5f;

// What stays in the middle, in percent. Larger round bars would reach the chat above them and the messages below
const int c_hudBarsMin = 70;
const int c_hudBarsMax = 130;
const int c_hudAimMin = 50;
const int c_hudAimMax = 200;

const int c_cChatLinesMin = 1;
const int c_cChatLinesMax = 20;
const int c_cChatLinesStart = GetFirstChatLines();
const int c_cChatLinesOldMax = 10;      // the panel of the older HUD styles isn't higher

// From a place on the screen in pixels to the share of the free room, and back. Neither ever leaves the screen.
inline float GetHudShare(float offset, float room, float size)
{
    const float free = room - size;
    return free > 0.0f ? std::min(std::max(offset / free, 0.0f), 1.0f) : 0.0f;
}

inline float GetHudOffset(float share, float room, float size)
{
    return floorf(std::max(room - size, 0.0f) * std::min(std::max(share, 0.0f), 1.0f) + 0.5f);
}

inline float KeepHudInside(float offset, float room, float size)
{
    return std::min(std::max(offset, 0.0f), std::max(room - size, 0.0f));
}

// A part that grows as a whole while its corner goes from (width, height) to (width + dx, height + dy). It never grows past the edge of the room
// that is left of the screen, from the part's own corner on.
inline float GetHudSize(float size, float width, float height, float dx, float dy, float roomX, float roomY)
{
    if (width <= 0.0f || height <= 0.0f)
        return size;
    const float factor = std::max((width + dx) / width, (height + dy) / height);
    const float fits = std::min(roomX / width, roomY / height);
    return std::min(std::max(size * std::min(factor, fits), c_hudSizeMin), c_hudSizeMax);
}

// The size at which a part of (width, height) at this size fits in the window: it can be larger after a change to a narrower window, or with more in it
inline float GetHudSizeThatFits(float size, float width, float height, float roomX, float roomY)
{
    if (width <= roomX && height <= roomY)
        return size;
    // a little less, because the text in it grows in steps
    return std::max(floorf(size * std::min(roomX / width, roomY / height) * 100.0f) / 100.0f - 0.01f, c_hudSizeMin);
}

// The same for a part that only gets wider
inline float GetHudWidth(float size, float width, float dx, float roomX)
{
    if (width <= 0.0f)
        return size;
    return std::min(std::max(size * std::min((width + dx) / width, roomX / width), c_hudSizeMin), c_hudSizeMax);
}

inline float GetHudHeight(float high, float height, float dy, float roomY)
{
    return GetHudWidth(high, height, dy, roomY);
}

// A slider of the menu from 0 to 1, in steps of 5 percent, and back
inline int GetHudPercent(float slider, int percentMin, int percentMax)
{
    const int percent = percentMin + (int)floorf(slider * (percentMax - percentMin) / 5.0f + 0.5f) * 5;
    return std::min(std::max(percent, percentMin), percentMax);
}

inline float GetHudSlider(int percent, int percentMin, int percentMax)
{
    return (std::min(std::max(percent, percentMin), percentMax) - percentMin) / (float)(percentMax - percentMin);
}

// And how many lines it has then
inline int GetHudLines(int cLines, float height, float dy, float lineHeight, float roomY)
{
    if (lineHeight <= 0.0f)
        return cLines;
    int cNew = cLines + (int)floorf(dy / lineHeight + 0.5f);
    while (cNew > cLines && height + (cNew - cLines) * lineHeight > roomY)
        --cNew;
    return std::min(std::max(cNew, c_cChatLinesMin), c_cChatLinesMax);
}

// What config.json keeps, in whole numbers so that no language of Windows changes the point: moved, x, y, size, pinned and, if different from 1, height.
inline std::string GetHudPlaceText(const HudPlace& place)
{
    if (place == HudPlace())
        return "";
    char sz[80];
    snprintf(sz, sizeof(sz), "%d %d %d %d %d", place.bMoved ? 1 : 0, (int)floorf(place.x * 100000.0f + 0.5f), (int)floorf(place.y * 100000.0f + 0.5f),
        (int)floorf(place.size * 1000.0f + 0.5f), place.bPinned ? 1 : 0);
    if (place.high != 1.0f)
        return std::string(sz) + " " + std::to_string((int)floorf(place.high * 1000.0f + 0.5f));
    return sz;
}

// The parts from the bottom to the top: what was moved last lies over the others. config.json keeps the names with a space between them.
// Names that the text doesn't have are at the bottom, and it can't bring any others.
inline std::vector<std::string> ReadHudOrder(const std::string& str, const std::vector<std::string>& parts)
{
    std::vector<std::string> order = parts;
    std::istringstream words(str);
    for (std::string strName; words >> strName;) {
        const auto found = std::find(order.begin(), order.end(), strName);
        if (found != order.end())
            std::rotate(found, found + 1, order.end());
    }
    return order;
}

inline std::string GetHudOrderText(const std::vector<std::string>& order)
{
    std::string str;
    for (const std::string& strName : order)
        str += (str.empty() ? "" : " ") + strName;
    return str;
}

// Anything that isn't such a text is the place that the game starts with
inline HudPlace ReadHudPlaceText(const std::string& str)
{
    int moved, x, y, size, pinned;
    std::istringstream numbers(str);
    if (!(numbers >> moved >> x >> y >> size >> pinned))
        return HudPlace();
    HudPlace place;
    numbers >> std::ws;
    if (!numbers.eof()) {
        int high;
        if (!(numbers >> high) || !(numbers >> std::ws).eof())
            return HudPlace();
        place.high = std::min(std::max(high / 1000.0f, c_hudSizeMin), c_hudSizeMax);
    }
    place.bMoved = moved != 0;
    place.bPinned = pinned != 0;
    if (place.bMoved) {
        place.x = std::min(std::max(x / 100000.0f, 0.0f), 1.0f);
        place.y = std::min(std::max(y / 100000.0f, 0.0f), 1.0f);
        place.size = std::min(std::max(size / 1000.0f, c_hudSizeMin), c_hudSizeMax);
    }
    return place;
}

#endif
