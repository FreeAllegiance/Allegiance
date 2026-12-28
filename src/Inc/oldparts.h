#ifndef _OLDPARTS_H_
#define _OLDPARTS_H_

#include <algorithm>
#include <vector>

#include "hudstyles.h"
#include "markernames.h"

//////////////////////////////////////////////////////////////////////////////
//
// The parts of the older HUD styles, as dialog.mdl draws them: they keep their
// size in pixels in every window. The places are pixels from the top left of
// the window. src/WinTrek/flyingpanels.cpp uses it to keep them clear of the
// other parts. Plain values, for the tests in src/UnitTests/oldparts_tests.cpp.
//
//////////////////////////////////////////////////////////////////////////////

const float c_oldPartGap = 8.0f;
const float c_oldRoomTop = 34.0f;       // the waiting-room text, without a chat over it
const float c_oldBarsRadius = 150.0f;   // the round bars, in the middle of the window

// Where the old chat ends, in its place at the top. CuttingRect in dialog.mdl shows no more than 125 of it
inline float GetOldChatBottom(float lines, float lineHeight)
{
    return 1.0f + std::min(125.0f, lines * lineHeight + 8.0f);
}

// How many lines the old chat may have in so much height, 1 to most. It is as high as places.lua takes it (messages_start), which also counts the
// place of the old big news under it.
inline int GetOldChatLinesIn(float height, float lineHeight, int most)
{
    int lines = std::max(1, most);
    while (lines > 1 && std::max(lines * 12.0f + 8.0f, GetOldChatBottom((float)lines, lineHeight)) > height)
        --lines;
    return lines;
}

// The waiting-room text goes under the chat, with all the lines that the chat can have, so that it stays where it is when somebody writes. In a small
// window it goes no further down than over the round bars.
inline float GetOldRoomTop(float chatBottom, float roomHeight, float windowHeight)
{
    const float lowest = windowHeight / 2 - c_oldBarsRadius - c_oldPartGap - roomHeight;
    return std::max(c_oldRoomTop, std::min(chatBottom + c_oldPartGap, lowest));
}

// How much lower big news and a vote are because of that text (MessagesDrop in dialog.mdl). By themselves they are under the lines of the chat: four
// lines of news from 8, and the vote from 85 to 111.
inline float GetOldMessagesDrop(float roomBottom, float lines, float windowHeight)
{
    const float top = lines * 12.0f;
    const float most = windowHeight / 2 - c_oldBarsRadius - c_oldPartGap - (top + 111.0f);
    return std::max(0.0f, std::min(roomBottom + c_oldPartGap - (top + 8.0f), most));
}

// The parts of an older look that show now inside the Modern style, and where they were moved to
struct OldParts
{
    bool    bChat = false;
    float   chatLines = 0.0f, chatLineHeight = 0.0f, chatDrop = 0.0f;
    bool    bTyping = false;
    float   typingRise = 0.0f;
    int     cNews = 0;          // lines
    bool    bVote = false;
    float   messagesDrop = 0.0f;
    int     cTips = 0;          // lines
    float   tipsRise = 0.0f;
    bool    bMap = false;
    int     cWeaponRows = -1;   // with the cargo. -1 if the list doesn't show
    float   weaponsRise = 0.0f;
    int     target = hudModern; // the look, Modern without an older one
    float   targetDrop = 0.0f;
    int     bars = hudModern;   // the same for the round bars
    float   barsSize = 1.0f;
    bool    bTeleport = false;  // the list of places to teleport to. It is the same in every style
};

struct OldPartAreas
{
    std::vector<NameArea> parts;
    std::vector<NameArea> first;    // what a moved part never hides: what the player types, big news, a vote, and that list
};

// Where they are, for a part that the player moved: over one of them its background is solid, and over space it isn't. The game doesn't tell where the
// older ones draw, so these are the places of dialog.mdl. They may be a little larger than what shows.
inline OldPartAreas GetOldPartAreas(const OldParts& parts, float width, float height)
{
    const float x = width / 2;
    const float y = height / 2;
    OldPartAreas areas;
    if (parts.bChat)
        areas.parts.push_back({ x - 160, parts.chatDrop + 1, x + 195, parts.chatDrop + GetOldChatBottom(parts.chatLines, parts.chatLineHeight) });
    if (parts.bTyping)
        areas.first.push_back({ x - 150, height - 171 - parts.typingRise, x + 150, height - 148 - parts.typingRise });

    const float newsTop = parts.chatLines * 12 + parts.messagesDrop;
    if (parts.cNews > 0)
        areas.first.push_back({ x - 310, newsTop + 8 + (4 - std::min(4, parts.cNews)) * 14, x + 310, newsTop + 64 });
    if (parts.bVote)
        areas.first.push_back({ x - 310, newsTop + 85, x + 310, newsTop + 111 });
    if (parts.bTeleport)
        areas.first.push_back({ 36, y - 117, 378, y + 100 });

    if (parts.cTips > 0)
        areas.parts.push_back({ x - 300, height - (parts.cTips == 1 ? 14 : parts.cTips == 2 ? 25 : 34) - parts.tipsRise, x + 300, height - 1 - parts.tipsRise });

    if (parts.bMap)
        areas.parts.push_back({ 49, height - 177, 262, height - 36 });
    if (parts.cWeaponRows >= 0)
        areas.parts.push_back({ width - 266, height - 40 - parts.weaponsRise - (parts.cWeaponRows + 2) * 18, width - 36, height - 40 - parts.weaponsRise });

    if (parts.target == hudGlass)
        areas.parts.push_back({ width - 230, 30 + parts.targetDrop, width - 30, 330 + parts.targetDrop });
    else if (parts.target != hudModern)
        areas.parts.push_back({ x - 320, height - 159, x + 320, height - 25 });

    // Two styles have their bars side by side, and those are wider
    if (parts.bars != hudModern) {
        const float across = (parts.bars == hudRaveen ? 232.0f : parts.bars == hudParci ? 290.0f : c_oldBarsRadius) * parts.barsSize;
        const float down = (parts.bars == hudRaveen ? 104.0f : parts.bars == hudParci ? 70.0f : c_oldBarsRadius) * parts.barsSize;
        areas.parts.push_back({ x - across, y - down, x + across, y + down });
    }
    return areas;
}

// What the parts that the player moved cover of those, and so what lies over what. There is one order for all of them: either every moved part lies over
// the older ones, or none does.
class OldPartOrder
{
private:
    bool m_bParts = false;
    bool m_bFirst = false;

public:
    // For each part that was moved. fnCovers says whether it lies on one of these areas. True if its background has to be solid.
    template <typename Covers>
    bool Add(const OldPartAreas& areas, const Covers& fnCovers)
    {
        const bool bParts = fnCovers(areas.parts), bFirst = fnCovers(areas.first);
        m_bParts = m_bParts || bParts;
        m_bFirst = m_bFirst || bFirst;
        return bParts || bFirst;
    }

    // For each bar over a part, also one that wasn't moved: it goes to the front with the moved parts, and it's outside the box of its own part. What
    // they never hide has to stay clear of it too. drawn is where the bar shows now.
    void AddBar(const OldPartAreas& areas, const std::vector<NameArea>& drawn)
    {
        const float touch = 2;  // two that only touch each other lie side by side
        for (const NameArea& bar : drawn) {
            m_bFirst = m_bFirst || std::any_of(areas.first.begin(), areas.first.end(), [&](const NameArea& area) {
                return bar.xMin + touch < area.xMax && bar.xMax - touch > area.xMin && bar.yMin + touch < area.yMax && bar.yMax - touch > area.yMin;
            });
        }
    }

    // Whether the moved parts lie over the older ones. What they never hide wins, also over an older part that is covered at the same time.
    bool AreMovedOver() const { return m_bParts && !m_bFirst; }
};

#endif
