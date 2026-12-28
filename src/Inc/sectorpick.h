#ifndef _SECTORPICK_H_
#define _SECTORPICK_H_

#include <cctype>
#include <string>
#include <utility>
#include <vector>

//////////////////////////////////////////////////////////////////////////////
//
// Three ways to look at a sector without its map: the keys for the next and the
// previous one, a double click on a wormhole, and a click on a line in the chat
// that names it. They only look: they never move the player or the ship, never
// pick where a ripcord ends, and never change what a click on the map does.
// The rules, for src/WinTrek/sectorpick.cpp. The tests are in
// src/UnitTests/sectorpick_tests.cpp.
//
//////////////////////////////////////////////////////////////////////////////

// Where the player is when they pick one
struct SectorPickFacts
{
    bool bSetting = false;      // "Other sectors in F3" is on
    bool bLocked = false;       // the game waits for the server to move or launch us, or our ship was just destroyed
    bool bInBase = false;       // in a base of ours, or without lives
    bool bInSpace = false;      // our ship is in a sector
    bool bLiveBase = false;     // the hangar with the live sector shows
    bool bHangar = false;       // one of the hangars shows
    bool bCommand = false;      // the command view (F3) shows
};

enum class SectorPick
{
    Nothing,
    InLiveBase,     // behind the hangar
    OpenCommand,    // in the command view, which opens for it
    InCommand,      // in the command view of a base
    InFlight,       // in the command view, while the ship flies on
};

inline SectorPick GetSectorPick(const SectorPickFacts& facts)
{
    if (!facts.bSetting || facts.bLocked)
        return SectorPick::Nothing;
    if (facts.bInBase)
        return facts.bLiveBase ? SectorPick::InLiveBase : facts.bCommand ? SectorPick::InCommand
            : facts.bHangar ? SectorPick::OpenCommand : SectorPick::Nothing;
    // in the cockpit a slip in a fight must not cover the screen
    return facts.bInSpace && facts.bCommand ? SectorPick::InFlight : SectorPick::Nothing;
}

// The one after or before this in the list, and around at its ends. -1 if there is no other
inline int GetNextSector(const std::vector<int>& ids, int idNow, bool bNext)
{
    const int cSectors = (int)ids.size();
    for (int i = 0; i < cSectors; ++i)
        if (ids[i] == idNow)
            return cSectors > 1 ? ids[(i + (bNext ? 1 : cSectors - 1)) % cSectors] : -1;
    return cSectors == 0 ? -1 : bNext ? ids.front() : ids.back();
}

// The sector that a line of the chat names, or -1. It has to be the whole name, but players don't write its capitals. "Outpost in Altair
// under attack by Rigel" can name two: then it's the one after the last "in", and without that the last of them.
inline int FindNamedSector(const std::string& strLine, const std::vector<std::pair<int, std::string>>& sectors)
{
    auto fnSmall = [](std::string str) {
        for (char& c : str)
            c = (char)std::tolower((unsigned char)c);
        return str;
    };
    const std::string strText = fnSmall(strLine);
    struct Mention
    {
        size_t start, end;
        int id;
        bool bIn;
    };
    std::vector<Mention> mentions;
    auto fnIsPartOfWord = [&strText](size_t i) { return i < strText.size() && (std::isalnum((unsigned char)strText[i]) || strText[i] == '_'); };
    for (const auto& sector : sectors)
    {
        const std::string strName = fnSmall(sector.second);
        if (strName.empty())
            continue;
        for (size_t start = strText.find(strName); start != std::string::npos; start = strText.find(strName, start + 1))
        {
            if ((start > 0 && fnIsPartOfWord(start - 1)) || fnIsPartOfWord(start + strName.size()))
                continue;
            const bool bIn = start >= 3 && strText.compare(start - 3, 3, "in ") == 0 && (start == 3 || !fnIsPartOfWord(start - 4));
            mentions.push_back({ start, start + strName.size(), sector.first, bIn });
        }
    }

    const Mention* pfound = NULL;
    for (const Mention& mention : mentions)
    {
        // "New Rigel" and not the "Rigel" in it
        bool bInside = false;
        for (const Mention& other : mentions)
            bInside = bInside || (other.start <= mention.start && other.end >= mention.end && other.end - other.start > mention.end - mention.start);
        if (!bInside && (!pfound || (mention.bIn != pfound->bIn ? mention.bIn : mention.end > pfound->end)))
            pfound = &mention;
    }
    return pfound ? pfound->id : -1;
}

// Two clicks on the same thing, one soon after the other
class DoubleClick
{
private:
    int             m_id = -1;
    unsigned long   m_ms = 0;

public:
    // An id of -1 is a click on nothing. True for the second click
    bool Click(int id, unsigned long ms, unsigned long msLongest)
    {
        const bool bSecond = id != -1 && id == m_id && ms - m_ms <= msLongest;
        m_id = bSecond ? -1 : id;
        m_ms = ms;
        return bSecond;
    }
};

#endif
