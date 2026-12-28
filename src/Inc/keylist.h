#ifndef _KEYLIST_H_
#define _KEYLIST_H_

// How the key list (InputMapPopup in src/WinTrek/trekinput.cpp) goes into groups in the look of the new screens, and what the arrow
// keys do there. It is made from the lines of the old window, so it has all of them. This takes plain values and needs no other header of
// the game, so tests can call it.

#include <algorithm>
#include <string>
#include <vector>

struct KeyListEntry
{
    std::string strName;
    bool bCommand;          // or else a heading, or without a name an empty line
};

const int c_emptyKeyLine = -1;

struct KeyListGroup
{
    std::string strName;
    std::vector<int> lines; // indexes of the old window's lines, with c_emptyKeyLine between parts of a group
};

inline std::vector<KeyListGroup> GroupKeyList(const std::vector<KeyListEntry>& entries)
{
    std::vector<KeyListGroup> groups;
    bool bEmptyLine = false;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (!entries[i].bCommand) {
            if (entries[i].strName.empty())
                bEmptyLine = true;
            else
                groups.push_back({ entries[i].strName, {} });
            continue;
        }
        if (groups.empty())
            groups.push_back({ "Keys", {} });
        std::vector<int>& lines = groups.back().lines;
        if (bEmptyLine && !lines.empty())
            lines.push_back(c_emptyKeyLine);
        bEmptyLine = false;
        lines.push_back((int)i);
    }
    groups.erase(std::remove_if(groups.begin(), groups.end(), [](const KeyListGroup& group) { return group.lines.empty(); }), groups.end());
    return groups;
}

// The row that is this many rows further in the group, or as far as it goes. Never an empty line
inline int MoveInKeyGroup(const KeyListGroup& group, int row, int move)
{
    const int last = (int)group.lines.size() - 1;
    const int step = move < 0 ? -1 : 1;
    row = std::max(0, std::min(last, row + move));
    while (group.lines[row] == c_emptyKeyLine)
        row += step; // the first and the last row are never empty
    return row;
}

// How far the list is scrolled, from 0 to 1, so that this row shows. It moves no more than it needs to
inline float ScrollToKeyRow(float position, int row, int cRows, int cVisible)
{
    const int cHidden = cRows - cVisible;
    if (cHidden <= 0)
        return 0;
    const float top = position * cHidden;
    const float newTop = std::max((float)(row - cVisible + 1), std::min((float)row, top));
    return std::max(0.0f, std::min(1.0f, newTop / cHidden));
}

#endif
