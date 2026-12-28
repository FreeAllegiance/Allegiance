#ifndef _MATCHNOTE_H_
#define _MATCHNOTE_H_

#include <string>

constexpr bool c_bMatchNote = true;
constexpr int c_noteLimit = 240;

inline bool EditMatchNote(std::string& note, int ch)
{
    if (ch == 8 && !note.empty())
        note.pop_back();
    else if (ch >= 32 && ch <= 126 && note.size() < c_noteLimit)
        note += (char)ch;
    else
        return false;
    return true;
}

inline std::string WriteMatchNote(const std::string& note, bool enabled = c_bMatchNote)
{
    if (!enabled || note.size() > c_noteLimit)
        return {};
    for (char ch : note)
        if (ch < 32 || ch > 126)
            return {};
    return "HRNOTE 1\n" + note + "\nEND\n";
}

inline bool ReadMatchNote(const std::string& text, std::string& note)
{
    if (text.size() < 14 || text.size() > c_noteLimit + 14)
        return false;
    const std::string line = text.substr(9, text.size() - 14);
    if (WriteMatchNote(line, true) != text)
        return false;
    note = line;
    return true;
}

inline std::string NoteSuffix(int revision)
{
    if (revision < 1 || revision > 999999)
        return {};
    return "." + std::to_string(1000000 + revision).substr(1) + ".note";
}

inline int NoteRevision(const std::string& suffix)
{
    if (suffix.size() != 12 || suffix[0] != '.' || suffix.substr(7) != ".note")
        return -1;
    int revision = 0;
    for (size_t i = 1; i <= 6; ++i) {
        if (suffix[i] < '0' || suffix[i] > '9')
            return -1;
        revision = revision * 10 + (suffix[i] - '0');
    }
    return revision ? revision : -1;
}

#endif
