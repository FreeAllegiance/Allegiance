#ifndef _SAVEDMATCH_H_
#define _SAVEDMATCH_H_

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

constexpr bool c_bMatchRecord = true;
constexpr bool c_bCleanMatch = true;
constexpr int c_matchBytes = 262144;

enum class MatchResult { Other, Won, Lost, Draw };

struct MatchTeam {
    std::string name;
    int taken = 0, destroyed = 0, kills = 0, deaths = 0;
    bool mine = false;
};

struct MatchPilot {
    std::string name;
    int team = -1, points = 0, kills = 0, assists = 0, losses = 0;
    bool mine = false, leader = false, pink = false;
};

struct SavedMatch {
    std::string map;
    int seconds = -1;
    MatchResult result = MatchResult::Other;
    bool ejects = false;
    std::vector<MatchTeam> teams;
    std::vector<MatchPilot> pilots;
};

inline std::string MatchMap(int type, int size, bool custom, const std::string& friendly)
{
    if (custom)
        return friendly.empty() ? "Custom map" : friendly;

    static const char* const names[] = {
        "Single Ring", "Double Ring", "Pinwheel", "Diamond Ring", "Snowflake",
        "Split Bases", "Brawl", "Big Ring", "HiLo", "HiHigher", "Star",
        "InsideOut", "Grid", "EastWest", "LargeSplit"
    };
    if (type < 0 || type > 14)
        return "Unknown map";
    return std::string(names[type]) + (size == 0 ? ", small" : size == 1 ? ", large" : "");
}

inline std::string MatchCaption(const SavedMatch& match, bool enabled = c_bMatchRecord)
{
    if (!enabled)
        return {};
    if (match.seconds < 0)
        return match.map;
    int seconds = match.seconds % 60;
    return match.map + ", " + std::to_string(match.seconds / 60) +
        (seconds < 10 ? ":0" : ":") + std::to_string(seconds);
}

namespace SavedMatchDetail
{
    inline bool ValidText(const std::string& text, size_t limit)
    {
        if (text.size() > limit)
            return false;
        for (unsigned char c : text)
            if (c < 32 || c == 127)
                return false;
        return true;
    }

    inline bool Stat(int n)
    {
        return n >= 0 && n <= 1000000;
    }

    inline bool Valid(const SavedMatch& match)
    {
        if (match.map.empty() || !ValidText(match.map, 96) || match.seconds < -1 || match.seconds > 604800 ||
            match.result < MatchResult::Other || match.result > MatchResult::Draw ||
            match.teams.empty() || match.teams.size() > 6 || match.pilots.size() > 512)
            return false;
        for (const MatchTeam& team : match.teams)
            if (team.name.empty() || !ValidText(team.name, 64) || !Stat(team.taken) ||
                !Stat(team.destroyed) || !Stat(team.kills) || !Stat(team.deaths))
                return false;
        for (const MatchPilot& pilot : match.pilots)
            if (pilot.name.empty() || !ValidText(pilot.name, 64) ||
                pilot.team < -1 || pilot.team >= (int)match.teams.size() ||
                pilot.points < -100000000 || pilot.points > 100000000 ||
                !Stat(pilot.kills) || !Stat(pilot.assists) || !Stat(pilot.losses))
                return false;
        return true;
    }

    struct Reader {
        const std::string& text;
        size_t pos = 0;

        bool Field(std::string& value, char end = '\t')
        {
            size_t next = text.find_first_of("\t\n", pos);
            if (next == std::string::npos || text[next] != end)
                return false;
            value.assign(text, pos, next - pos);
            pos = next + 1;
            return true;
        }

        bool Number(int& value)
        {
            std::string digits;
            if (!Field(digits) || digits.empty())
                return false;
            bool negative = digits[0] == '-';
            size_t start = negative ? 1 : 0;
            if (start == digits.size() || (digits[start] == '0' && digits.size() != 1))
                return false;
            int n = 0;
            for (size_t i = start; i < digits.size(); ++i) {
                char c = digits[i];
                if (c < '0' || c > '9')
                    return false;
                int digit = c - '0';
                // Points have the largest magnitude of any field.
                if (n > (100000000 - digit) / 10)
                    return false;
                n = n * 10 + digit;
            }
            value = negative ? -n : n;
            return true;
        }

        bool Flag(bool& value, char end = '\t')
        {
            if (pos + 1 >= text.size() || text[pos + 1] != end || (text[pos] != '0' && text[pos] != '1'))
                return false;
            value = text[pos] == '1';
            pos += 2;
            return true;
        }
    };
}

inline std::string WriteMatch(const SavedMatch& match)
{
    if (!c_bMatchRecord || !SavedMatchDetail::Valid(match))
        return {};

    using std::to_string;
    std::string text = "HRMATCH\t1\n" + match.map + '\t' + to_string(match.seconds) + '\t' +
        to_string((int)match.result) + '\t' + to_string(match.ejects) + '\t' +
        to_string(match.teams.size()) + '\t' + to_string(match.pilots.size()) + "\t\n";
    for (const MatchTeam& team : match.teams)
        text += team.name + '\t' + to_string(team.taken) + '\t' + to_string(team.destroyed) + '\t' +
            to_string(team.kills) + '\t' + to_string(team.deaths) + '\t' + to_string(team.mine) + '\n';
    for (const MatchPilot& pilot : match.pilots)
        text += pilot.name + '\t' + to_string(pilot.team) + '\t' + to_string(pilot.points) + '\t' +
            to_string(pilot.kills) + '\t' + to_string(pilot.assists) + '\t' + to_string(pilot.losses) + '\t' +
            to_string(pilot.mine) + '\t' + to_string(pilot.leader) + '\t' + to_string(pilot.pink) + '\n';
    text += "END\n";
    if (text.size() > c_matchBytes)
        return {};
    return text;
}

namespace SavedMatchDetail
{
    inline std::string CleanText(std::string text, size_t limit, const std::string& standIn)
    {
        for (char& ch : text)
            if ((unsigned char)ch < 32 || ch == 127)
                ch = ' ';
        text.erase(0, (std::min)(text.find_first_not_of(' '), text.size()));
        if (text.size() > limit)
            text.resize(limit);
        text.erase(text.find_last_not_of(' ') + 1);
        return text.empty() ? standIn : text;
    }
}

// One odd name or number must not lose the match for everyone. The counts stay, so a partial match is still refused.
inline SavedMatch CleanMatch(SavedMatch match, bool enabled = c_bCleanMatch)
{
    if (!enabled)
        return match;
    using SavedMatchDetail::CleanText;
    const auto hold = [](int value, int least, int most) { return (std::max)(least, (std::min)(value, most)); };
    match.map = CleanText(match.map, 96, "Unknown map");
    for (size_t i = 0; i < match.teams.size(); ++i) {
        MatchTeam& team = match.teams[i];
        team.name = CleanText(team.name, 64, "Team " + std::to_string(i + 1));
        for (int* value : { &team.taken, &team.destroyed, &team.kills, &team.deaths })
            *value = hold(*value, 0, 1000000);
    }
    for (MatchPilot& pilot : match.pilots) {
        pilot.name = CleanText(pilot.name, 64, "Unknown pilot");
        if (pilot.team < -1 || pilot.team >= (int)match.teams.size())
            pilot.team = -1;
        pilot.points = hold(pilot.points, -100000000, 100000000);
        for (int* value : { &pilot.kills, &pilot.assists, &pilot.losses })
            *value = hold(*value, 0, 1000000);
    }
    return match;
}

inline bool ReadMatch(const std::string& text, SavedMatch& match)
{
    static const char header[] = "HRMATCH\t1\n";
    if (text.size() > c_matchBytes || text.compare(0, sizeof(header) - 1, header) != 0)
        return false;

    SavedMatchDetail::Reader in{ text, sizeof(header) - 1 };
    SavedMatch read;
    int result, teams, pilots;
    std::string recording;
    if (!in.Field(read.map) || !in.Number(read.seconds) || !in.Number(result) || !in.Flag(read.ejects) ||
        !in.Number(teams) || teams < 1 || teams > 6 || !in.Number(pilots) || pilots < 0 || pilots > 512 ||
        !in.Field(recording, '\n') || !SavedMatchDetail::ValidText(recording, 128))
        return false;
    read.result = (MatchResult)result;
    read.teams.resize(teams);
    read.pilots.resize(pilots);
    for (MatchTeam& team : read.teams)
        if (!in.Field(team.name) || !in.Number(team.taken) || !in.Number(team.destroyed) ||
            !in.Number(team.kills) || !in.Number(team.deaths) || !in.Flag(team.mine, '\n'))
            return false;
    for (MatchPilot& pilot : read.pilots)
        if (!in.Field(pilot.name) || !in.Number(pilot.team) || !in.Number(pilot.points) ||
            !in.Number(pilot.kills) || !in.Number(pilot.assists) || !in.Number(pilot.losses) ||
            !in.Flag(pilot.mine) || !in.Flag(pilot.leader) || !in.Flag(pilot.pink, '\n'))
            return false;
    if (text.compare(in.pos, std::string::npos, "END\n") != 0 || !SavedMatchDetail::Valid(read))
        return false;
    match = std::move(read);
    return true;
}

#endif
