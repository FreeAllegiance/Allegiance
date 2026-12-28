#ifndef _RESULTSRULES_H_
#define _RESULTSRULES_H_

// The rules of the new results screen after a match (gameoverscreen.cpp). They take plain values and need nothing else of the game, so
// tests can call them.
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

// The columns in the order of the script, Artwork/global/results.lua. Place is how far down a row is in the current order.
enum class ResultsTeamColumn { Place, Name, BaseKills, BaseCaptures, Flags, Artifacts, Kills, Deaths };
enum class ResultsPlayerColumn { Place, Name, Rank, BaseKills, BaseCaptures, Points, Assists, Kills, Deaths, Time };

// A row by its numbers: numbers[column] is what the column sorts by. Rank has a second one, the faction, as in the old screen.
struct ResultsRow {
    std::string         strName;
    std::vector<double> numbers;
    double              second = 0;
};

// Which column sorts a table. A click works as on the old screen: the first one on a column puts the lowest on top, the next one the
// highest, and so on. A click on the place is one on the column that sorts now.
struct ResultsSort {
    int  column = 1;
    bool bHighestFirst = false;

    ResultsSort() {}
    ResultsSort(int column, bool bHighestFirst) : column(column), bHighestFirst(bHighestFirst) {}

    void Click(int columnClicked)
    {
        const int columnNew = columnClicked == 0 ? column : columnClicked;
        bHighestFirst = columnNew == column && !bHighestFirst;
        column = columnNew;
    }
};

inline int CompareResultsNames(const std::string& a, const std::string& b)
{
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        const int difference = tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]);
        if (difference)
            return difference;
    }
    return (int)a.size() - (int)b.size();
}

// The order of the rows, as places in the list. Rows that are the same in that column stay as the server sent them.
inline std::vector<int> SortResults(const std::vector<ResultsRow>& rows, const ResultsSort& sort, int columnOfNames, int columnWithSecond = -1)
{
    std::vector<int> order;
    for (size_t i = 0; i < rows.size(); ++i)
        order.push_back((int)i);

    auto fnCompare = [&](const ResultsRow& a, const ResultsRow& b) {
        if (sort.column == columnOfNames)
            return CompareResultsNames(a.strName, b.strName);
        const double x = a.numbers[sort.column], y = b.numbers[sort.column];
        if (x != y || sort.column != columnWithSecond)
            return x < y ? -1 : x > y ? 1 : 0;
        return a.second < b.second ? -1 : a.second > b.second ? 1 : 0;
    };
    std::stable_sort(order.begin(), order.end(), [&](int i, int j) {
        const int compared = fnCompare(rows[i], rows[j]);
        return sort.bHighestFirst ? compared > 0 : compared < 0;
    });
    return order;
}

// Hours and minutes, "0:42"
inline std::string GetResultsPlayTime(int seconds)
{
    seconds = std::max(0, seconds);
    const int minutes = seconds / 60 % 60;
    return std::to_string(seconds / 3600) + (minutes > 9 ? ":" : ":0") + std::to_string(minutes);
}

// Minutes and seconds until the next game, "1:45"
inline std::string GetResultsCountdown(int seconds)
{
    seconds = std::max(0, seconds);
    return std::to_string(seconds / 60) + (seconds % 60 > 9 ? ":" : ":0") + std::to_string(seconds % 60);
}

// For whoever has neither won nor lost, such as a player on no team, the old screen leaves the title empty
inline std::string GetResultsTitle(bool bWon, bool bLost)
{
    return bWon ? "You are victorious!" : bLost ? "You have been defeated." : "The game is over.";
}

constexpr bool c_bMatchResults = true;

inline std::string MatchHeadline(bool won, bool lost, bool draw, bool enabled = c_bMatchResults)
{
    if (!enabled)
        return GetResultsTitle(won, lost);
    return won ? "Your team won." : lost ? "Your team lost." : draw ? "Draw." : "The game is over.";
}

inline int MatchColumn(bool team, int visible)
{
    static const int teams[] = { 1, 3, 2, 6, 7 };
    static const int players[] = { 1, 5, 7, 6, 8 };
    if (visible < 0 || visible >= 5)
        return -1;
    return team ? teams[visible] : players[visible];
}

// What is typed on the results screen, as the old line works: letters go to the end, and only Backspace takes one away
struct TypedLine {
    std::string str;

    // True if it is to be sent: Enter
    bool OnChar(int ch)
    {
        if (ch == 13)
            return true;
        if (ch == 8) {
            if (!str.empty())
                str.pop_back();
        }
        else if (ch >= ' ' && ch != 127)
            str += (char)ch;
        return false;
    }

    std::string Take()
    {
        std::string strTaken;
        strTaken.swap(str);
        return strTaken;
    }
};

#endif
