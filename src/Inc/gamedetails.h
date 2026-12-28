#ifndef _GAMEDETAILS_H_
#define _GAMEDETAILS_H_

// Game Details in the main menu, for the look of the new screens. It is made from the text of the old window (newgamescreen.cpp), so it
// says all that this says: a line that isn't known here goes under "Other". This takes a plain text and needs no other header of the
// game, so tests can call it.

#include <algorithm>
#include <string>
#include <vector>

enum class DetailPlace { Top, Left, Right }; // over the whole width, or in one of the two columns under that

struct GameDetailRow
{
    DetailPlace place;
    int cHeadingsAbove;     // in the same place, for working out where it goes
    int cLinesAbove;
    bool bHeading;
    std::string strLabel;   // the heading, or what the value is about
    std::string strValue;
    bool bOfficial;         // a server or core that the game's list has as an official one, green in the old window
};

struct GameDetailKind
{
    const char* szOld;      // in the old window
    const char* szHeading;
    DetailPlace place;
    const char* szNew;
};

// In the order in which they show
inline const std::vector<GameDetailKind>& GetGameDetailKinds()
{
    static const std::vector<GameDetailKind> kinds = {
        { "Name",                  "Game",     DetailPlace::Top,   "Name" },
        { "Server",                "Game",     DetailPlace::Top,   "Server" },
        { "Core",                  "Game",     DetailPlace::Top,   "Core" },
        { "Map Type",              "Game",     DetailPlace::Top,   "Map" }, // here a custom map's name has room
        { "Map Connectivity",      "Map",      DetailPlace::Left,  "Connectivity" },
        { "Resources",             "Map",      DetailPlace::Left,  "Resources" },
        { "Total money",           "Map",      DetailPlace::Left,  "Total money" },
        { "Lives",                 "Rules",    DetailPlace::Left,  "Lives" },
        { "Eject Pods",            "Rules",    DetailPlace::Left,  "Eject pods" },
        { "Allow Friendly Fire",   "Rules",    DetailPlace::Left,  "Friendly fire" },
        { "Invulnerable Stations", "Rules",    DetailPlace::Left,  "Invulnerable stations" },
        { "Allow Allied Ripcord",  "Rules",    DetailPlace::Left,  "Allied ripcord" },
        { "Scores Count",          "Rules",    DetailPlace::Left,  "Scores count" },
        { "Max Team Imbalance",    "Teams",    DetailPlace::Right, "Max imbalance" },
        { "Allow Defections",      "Teams",    DetailPlace::Right, "Defections" },
        { "Allow Joiners",         "Teams",    DetailPlace::Right, "Joiners" },
        { "Allow Empty Teams",     "Teams",    DetailPlace::Right, "Empty teams" },
        { "Developments",          "Research", DetailPlace::Right, "Developments" },
        { "Allow Shipyards",       "Research", DetailPlace::Right, "Shipyards" },
        { "Allow Tactical",        "Research", DetailPlace::Right, "Tactical" },
        { "Allow Expansion",       "Research", DetailPlace::Right, "Expansion" },
        { "Allow Supremacy",       "Research", DetailPlace::Right, "Supremacy" },
        { "Experimental",          "Research", DetailPlace::Right, "Experimental" },
    };
    return kinds;
}

// "<Color|yellow>Game details<p>Name: Test<p>" and so on. The first line is the old window's title.
inline std::vector<GameDetailRow> ReadGameDetails(const std::string& strText)
{
    struct Line { std::string strLabel, strValue; bool bOfficial; bool bUsed; };
    std::vector<Line> lines;
    std::string strLine;
    bool bGreen = false;
    bool bTitle = true;

    auto fnEndLine = [&]() {
        const size_t begin = strLine.find_first_not_of(' ');
        if (begin != std::string::npos && !bTitle) {
            Line line = { "", strLine.substr(begin), bGreen, false };
            const size_t colon = line.strValue.find(": ");
            if (colon != std::string::npos) {
                line.strLabel = line.strValue.substr(0, colon);
                line.strValue = line.strValue.substr(colon + 2);
                if (line.strValue == "yes" || line.strValue == "no")
                    line.strValue[0] = line.strValue[0] == 'y' ? 'Y' : 'N'; // like the other values
            }
            lines.push_back(line);
        }
        bTitle = bTitle && begin == std::string::npos;
        strLine.clear();
        bGreen = false;
    };
    for (size_t i = 0; i < strText.size(); ++i) {
        const size_t end = strText[i] == '<' ? strText.find('>', i) : std::string::npos;
        const std::string strTag = end == std::string::npos ? "" : strText.substr(i + 1, end - i - 1);
        if (strTag == "p") {
            fnEndLine();
        } else if (strTag.compare(0, 6, "Color|") == 0) {
            bGreen = bGreen || strTag == "Color|green";
        } else if (strTag.compare(0, 5, "Font|") != 0) {
            strLine += strText[i]; // a name can have a < in it
            continue;
        }
        i = end;
    }
    fnEndLine();

    std::vector<GameDetailRow> rows;
    int rgcHeadings[3] = {}, rgcLines[3] = {};
    std::string strHeading;
    auto fnAdd = [&](const char* szHeading, DetailPlace place, const std::string& strLabel, const Line& line) {
        int& cHeadings = rgcHeadings[(int)place];
        int& cLines = rgcLines[(int)place];
        if (strHeading != szHeading) {
            strHeading = szHeading;
            rows.push_back({ place, cHeadings, cLines, true, strHeading, "", false });
            ++cHeadings;
        }
        rows.push_back({ place, cHeadings, cLines, false, strLabel, line.strValue, line.bOfficial });
        ++cLines;
    };
    for (const GameDetailKind& kind : GetGameDetailKinds()) {
        for (Line& line : lines) {
            if (!line.bUsed && line.strLabel == kind.szOld) {
                line.bUsed = true;
                fnAdd(kind.szHeading, kind.place, kind.szNew, line);
                break;
            }
        }
    }
    for (const Line& line : lines) {
        if (!line.bUsed)
            fnAdd("Other", DetailPlace::Right, line.strLabel, line);
    }
    return rows;
}

#endif
