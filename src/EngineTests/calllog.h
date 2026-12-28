#pragma once

// For tests that compare the Direct3D calls of today's code with a log of the same work done by older code.

#include <LoggingDevice9.h>
#include "doctest/doctest.h"

#include <fstream>
#include <string>
#include <vector>

class MemoryLog : public DeviceLogOutput {
public:
    std::vector<std::string> lines;
    void Write(const std::string& strLine) { lines.push_back(strLine); }
};

inline std::string LogBesideProgram(const std::string& strName)
{
    char szProgram[MAX_PATH];
    GetModuleFileNameA(nullptr, szProgram, MAX_PATH);
    std::string str = szProgram;
    return str.substr(0, str.rfind('\\') + 1) + "logs\\" + strName;
}

inline std::vector<std::string> ReadLogLines(const std::string& strFile)
{
    std::ifstream file(strFile);
    std::vector<std::string> lines;
    for (std::string str; std::getline(file, str); )
        lines.push_back(str);
    return lines;
}

// As logs\<strName>-now.txt. Returns the whole name
inline std::string SaveLogLines(const std::string& strName, const std::vector<std::string>& lines)
{
    const std::string strNow = LogBesideProgram(strName + "-now.txt");
    std::ofstream file(strNow);
    for (const std::string& str : lines)
        file << str << "\n";
    REQUIRE(file.good());
    return strNow;
}

// The first line that differs fails. lines go to logs\<strName>-now.txt, to look at.
// comparable: takes a log and returns the lines to compare, for what is allowed to differ.
template<class Comparable>
void CheckAgainstLog(const std::string& strName, const std::vector<std::string>& lines, Comparable comparable)
{
    const std::string strNow = SaveLogLines(strName, lines);
    const std::vector<std::string> whole = ReadLogLines(LogBesideProgram(strName + ".txt"));
    REQUIRE_FALSE(whole.empty());
    const std::vector<std::string> before = comparable(whole), now = comparable(lines);
    size_t i = 0;
    while (i < before.size() && i < now.size() && before[i] == now[i])
        ++i;
    CAPTURE(strNow);
    CAPTURE(i + 1);
    const std::string strBefore = i < before.size() ? before[i] : "(the end)";
    const std::string strLine = i < now.size() ? now[i] : "(the end)";
    CHECK(strLine == strBefore);
}

inline void CheckAgainstLog(const std::string& strName, const std::vector<std::string>& lines)
{
    CheckAgainstLog(strName, lines, [](const std::vector<std::string>& all) { return all; });
}
