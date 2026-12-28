#ifndef _SCOREBOARD_H_
#define _SCOREBOARD_H_

#include <string>
#include <vector>

// The score panel of the Modern flying screen (../Artwork/flying/scores.lua). The rules are those of the old panel (FillWinCondition in
// src/WinTrek/WinTrek.cpp). They take plain values and need only the standard library, so tests can call them.

// A team or a pilot in one list
struct ScoreEntry
{
    int     score = 0;
    int     cost = 0;       // counts when the scores are the same, and less is better: deaths, for kills
    bool    bMine = false;
};

inline bool IsBetterScore(const ScoreEntry& entry1, const ScoreEntry& entry2)
{
    return entry1.score == entry2.score ? entry1.cost < entry2.cost : entry1.score > entry2.score;
}

// The two that show, as places in the list, or -1 without one
struct ScorePick
{
    int first = -1;         // the best, which is rank 1
    int second = -1;        // mine, or the best of the others if mine is the first
    int rankSecond = 0;
};

// Mine is first when nobody is better, so a tie is mine.
inline ScorePick PickScores(const std::vector<ScoreEntry>& entries)
{
    int mine = -1;
    int best = -1;          // of the others
    for (int i = 0; i < (int)entries.size(); ++i)
    {
        if (entries[i].bMine)
            mine = i;
        else if (best == -1 || IsBetterScore(entries[i], entries[best]))
            best = i;
    }

    int myRank = 1;
    if (mine != -1)
    {
        for (const ScoreEntry& entry : entries)
        {
            if (!entry.bMine && IsBetterScore(entry, entries[mine]))
                ++myRank;
        }
    }

    ScorePick pick;
    if (mine == -1)
        pick.first = best;
    else if (myRank == 1)
    {
        pick.first = mine;
        pick.second = best;
        pick.rankSecond = best == -1 ? 0 : 2;
    }
    else
    {
        pick.first = best;
        pick.second = mine;
        pick.rankSecond = myRank;
    }
    return pick;
}

inline std::string GetRankText(int rank)
{
    switch (rank)
    {
        case 1:  return "1st";
        case 2:  return "2nd";
        case 3:  return "3rd";
        default: return "#" + std::to_string(rank);
    }
}

// "1 kill", "12 kills"
inline std::string GetCountText(int count, const std::string& strOne)
{
    return std::to_string(count) + " " + strOne + (count == 1 ? "" : "s");
}

// The time that is left in a game that ends at a time, and otherwise the time so far. Below zero the game is over, or didn't start yet.
inline std::string GetGameTimeText(bool bCountdown, int seconds)
{
    if (seconds < 0)
        return bCountdown ? "Game over" : "Game starting";
    const int rest = seconds % 60;
    return std::string(bCountdown ? "Time left: " : "Time so far: ") + std::to_string(seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

enum class ScoreLineKind
{
    Goal,       // the title of a way to win
    Kills,      // the title over the kills
    Sentence,   // what a team has to do to win
    Row         // a team or a pilot
};

// Everything is a copy: teams and pilots can go away.
struct ScoreLine
{
    ScoreLineKind   kind = ScoreLineKind::Row;
    int             section = 0;            // which part of the panel it is in, from 0. There is a gap between two of them
    std::string     strText;                // the title, the sentence or the name
    std::string     strRank;                // the rest is only for a row
    int             cFigures = 0;
    std::string     strFigures[3];          // the one at the right first
    float           red = 1.0f, green = 1.0f, blue = 1.0f;
};

inline bool IsSameLine(const ScoreLine& line1, const ScoreLine& line2)
{
    return line1.kind == line2.kind && line1.section == line2.section && line1.strText == line2.strText && line1.strRank == line2.strRank
        && line1.cFigures == line2.cFigures
        && line1.strFigures[0] == line2.strFigures[0] && line1.strFigures[1] == line2.strFigures[1] && line1.strFigures[2] == line2.strFigures[2]
        && line1.red == line2.red && line1.green == line2.green && line1.blue == line2.blue;
}

inline bool HasSameLines(const std::vector<ScoreLine>& lines1, const std::vector<ScoreLine>& lines2)
{
    if (lines1.size() != lines2.size())
        return false;
    for (size_t i = 0; i < lines1.size(); ++i)
    {
        if (!IsSameLine(lines1[i], lines2[i]))
            return false;
    }
    return true;
}

// Reads the game into lines (src/WinTrek/scorelines.cpp).
std::vector<ScoreLine> ReadScoreLines();

#endif
