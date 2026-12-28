#include "DeviceLogReport.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace {
    typedef std::map<std::string, std::string> Fields;

    bool ReadLine(std::istream& log, std::string& str)
    {
        if (!std::getline(log, str))
            return false;
        if (!str.empty() && str.back() == '\r')
            str.pop_back();
        return true;
    }

    bool StartsWith(const std::string& str, const char* szStart)
    {
        return str.compare(0, strlen(szStart), szStart) == 0;
    }

    std::vector<std::string> Split(const std::string& str)
    {
        std::vector<std::string> words;
        size_t start = 0;
        while (start < str.size()) {
            const size_t end = std::min(str.find(' ', start), str.size());
            if (end > start)
                words.push_back(str.substr(start, end - start));
            start = end + 1;
        }
        return words;
    }

    // The words of the form name=value
    Fields ReadFields(const std::string& str)
    {
        Fields fields;
        for (const std::string& word : Split(str)) {
            const size_t equals = word.find('=');
            if (equals != std::string::npos && equals > 0)
                fields[word.substr(0, equals)] = word.substr(equals + 1);
        }
        return fields;
    }

    std::string Get(const Fields& fields, const char* szName)
    {
        auto it = fields.find(szName);
        return it == fields.end() ? "?" : it->second;
    }

    // "states <hash> = <values>"
    bool ReadNamed(const std::string& strLine, const char* szKind, std::map<std::string, Fields>& named)
    {
        if (!StartsWith(strLine, szKind))
            return false;
        const size_t start = strlen(szKind), equals = strLine.find(" =", start);
        if (equals == std::string::npos)
            return false;
        named[strLine.substr(start, equals - start)] = ReadFields(strLine.substr(equals + 2));
        return true;
    }

    // The value most of them have, for each setting
    Fields GetCommonValues(const std::map<std::string, Fields>& named)
    {
        std::map<std::string, std::map<std::string, int>> counts;
        for (const auto& one : named) {
            for (const auto& field : one.second)
                ++counts[field.first][field.second];
        }
        Fields common;
        for (const auto& setting : counts) {
            int cMost = 0;
            for (const auto& value : setting.second) {
                if (value.second > cMost) {
                    cMost = value.second;
                    common[setting.first] = value.first;
                }
            }
        }
        return common;
    }

    // Leaves out the settings that are the same in all
    std::string GetDifferences(const Fields& fields, const Fields& common)
    {
        std::string str;
        for (const auto& value : common) {
            const std::string strValue = Get(fields, value.first.c_str());
            if (strValue != value.second)
                str += " " + value.first + "=" + (strValue == "?" ? "unset" : strValue);
        }
        return str.empty() ? " (the common settings)" : str;
    }

    void CountLines(std::string& strReport, const char* szTitle, const std::map<std::string, int>& counts)
    {
        strReport += szTitle;
        for (const auto& count : counts)
            strReport += (&count == &*counts.begin() ? " " : ", ") + count.first + " " + std::to_string(count.second);
        strReport += "\n";
    }

    // The numbers of names go: texture12 becomes texture. Those before = are part of a setting's name, as in stage0=.
    std::string WithoutNumbers(const std::string& str)
    {
        static const char* const c_kinds[] = { "texture", "target", "depth", "plain", "vertices", "indices", "device", "volume", "cube",
                                               "chain", "declaration", "vertexshader", "pixelshader" };
        std::string strResult;
        for (size_t i = 0; i < str.size(); ) {
            if (!isalpha((unsigned char)str[i])) {
                strResult += str[i++];
                continue;
            }
            size_t end = i;
            while (end < str.size() && isalpha((unsigned char)str[end]))
                ++end;
            const std::string strWord = str.substr(i, end - i);
            size_t endNumber = end;
            while (endNumber < str.size() && isdigit((unsigned char)str[endNumber]))
                ++endNumber;
            const bool bKind = std::find(std::begin(c_kinds), std::end(c_kinds), strWord) != std::end(c_kinds);
            const bool bName = bKind && (endNumber == str.size() || str[endNumber] != '=');
            strResult += bName ? strWord : str.substr(i, endNumber - i);
            i = endNumber;
        }
        return strResult;
    }

    // What a line says was drawn, or nothing if it only prepares for that, as every draw names all its settings
    std::string GetDrawn(const std::string& strLine)
    {
        if (StartsWith(strLine, "  with ")) {
            std::string str;
            for (const std::string& word : Split(strLine)) {
                if (!StartsWith(word, "from="))
                    str += (str.empty() ? "  " : " ") + word;
            }
            return WithoutNumbers(str);
        }
        static const char* const c_methods[] = { ".Draw", ".Clear(", ".ColorFill(", ".StretchRect(", ".UpdateSurface(", ".UpdateTexture(", ".Present(" };
        const size_t bracket = strLine.find('(');
        const size_t dot = strLine.rfind('.', bracket);
        if (!StartsWith(strLine, "device") || bracket == std::string::npos || dot == std::string::npos)
            return "";
        if (std::none_of(std::begin(c_methods), std::end(c_methods), [&](const char* sz) { return strLine.compare(dot, strlen(sz), sz) == 0; }))
            return "";
        std::string str;
        for (const std::string& word : Split(strLine)) {
            const size_t end = word.find_last_of("),");
            if (StartsWith(word, "base=") || StartsWith(word, "start="))
                str += end == word.size() - 1 && word[end] == ')' ? ")" : "";
            else
                str += (str.empty() ? "" : " ") + word;
        }
        return WithoutNumbers(str);
    }

    struct Frame {
        std::string                 strName;
        std::vector<std::string>    lines;
    };

    // Calls found(frame) for each frame that was logged call by call from its start to its Present
    template<class F>
    bool ReadFrames(std::istream& log, F found)
    {
        std::string strLine;
        if (!ReadLine(log, strLine) || !StartsWith(strLine, "# Direct3D 9 call log, format 1"))
            return false;
        Frame frame;
        bool bWhole = false;
        while (ReadLine(log, strLine)) {
            if (StartsWith(strLine, "frame ")) {
                const size_t comma = strLine.find(',');
                bWhole = comma != std::string::npos && strLine.compare(comma, std::string::npos, ", every call") == 0;
                frame.strName = strLine.substr(0, comma);
                frame.lines.clear();
                continue;
            }
            if (!bWhole)
                continue;
            const std::string strDrawn = GetDrawn(strLine);
            if (strDrawn.empty())
                continue;
            frame.lines.push_back(strDrawn);
            if (strDrawn.find(".Present(") != std::string::npos) {
                found(frame);
                bWhole = false;
            }
        }
        return true;
    }

    std::string DescribeDifference(const std::vector<std::string>& a, const std::vector<std::string>& b)
    {
        size_t i = 0;
        while (i < a.size() && i < b.size() && a[i] == b[i])
            ++i;
        std::string str = "First difference, at line " + std::to_string(i + 1) + " of " + std::to_string(a.size()) + " and "
            + std::to_string(b.size()) + " of what was drawn:\n";
        if (i > 0 && StartsWith(i < a.size() ? a[i] : i < b.size() ? b[i] : "", "  with"))
            str += "  both: " + a[i - 1] + "\n";
        if (i < a.size() && i < b.size() && StartsWith(a[i], "  with") && StartsWith(b[i], "  with")) {
            const Fields fieldsA = ReadFields(a[i]), fieldsB = ReadFields(b[i]);
            std::set<std::string> names;
            for (const auto& field : fieldsA)
                names.insert(field.first);
            for (const auto& field : fieldsB)
                names.insert(field.first);
            for (const std::string& strName : names) {
                const std::string strA = Get(fieldsA, strName.c_str()), strB = Get(fieldsB, strName.c_str());
                if (strA != strB)
                    str += "  " + strName + ": A has " + strA + ", B has " + strB + "\n";
            }
            return str;
        }
        str += "  A: " + (i < a.size() ? a[i] : "(ends)") + "\n";
        str += "  B: " + (i < b.size() ? b[i] : "(ends)") + "\n";
        return str;
    }
}

std::string SummarizeDeviceLog(std::istream& log)
{
    std::map<std::string, Fields> states, samplers;
    std::vector<Fields> combinations;
    std::set<std::string> notWrapped;
    int cFrames = 0, cDraws = 0;
    std::map<std::string, int> draws;

    std::string strLine;
    if (!ReadLine(log, strLine) || !StartsWith(strLine, "# Direct3D 9 call log, format 1"))
        return "This is not a log of -d3dlog.\n";
    const std::string strTitle = strLine.substr(2);
    while (ReadLine(log, strLine)) {
        if (ReadNamed(strLine, "states ", states) || ReadNamed(strLine, "samplers ", samplers))
            continue;
        if (StartsWith(strLine, "combination ")) {
            combinations.push_back(ReadFields(strLine));
            continue;
        }
        if (StartsWith(strLine, "device") && strLine.find(".Present(") != std::string::npos)
            ++cFrames;
        if (strLine.find("not wrapped") != std::string::npos || strLine.find("not followed") != std::string::npos)
            notWrapped.insert(WithoutNumbers(strLine));
        const size_t draw = strLine.find(".Draw");
        if (draw != std::string::npos && StartsWith(strLine, "device")) {
            const size_t bracket = strLine.find('(', draw);
            ++cDraws;
            if (bracket != std::string::npos)
                ++draws[strLine.substr(bracket + 1, strLine.find_first_of(",)", bracket) - bracket - 1)];
        }
    }

    std::map<std::string, int> shapes, targets, smoothings;
    std::map<std::string, std::vector<std::string>> pipelines;  // without the sampler settings, and which sampler settings each has
    std::vector<std::string> order;
    for (const Fields& combination : combinations) {
        ++shapes[Get(combination, "shape")];
        ++targets[Get(combination, "target") + " with depth " + Get(combination, "depth")];
        ++smoothings["level " + Get(combination, "smoothing")];
        std::string strKey;
        for (const char* szName : { "shape", "target", "depth", "smoothing", "stride", "pictures", "lights", "shaders", "states" }) {
            if (combination.count(szName))
                strKey += std::string(strKey.empty() ? "" : " ") + szName + "=" + Get(combination, szName);
        }
        if (!pipelines.count(strKey))
            order.push_back(strKey);
        pipelines[strKey].push_back(Get(combination, "samplers"));
    }

    const Fields common = GetCommonValues(states), commonSamplers = GetCommonValues(samplers);
    std::string strReport = strTitle + "\n";
    strReport += std::to_string(combinations.size()) + " combinations of settings, " + std::to_string(pipelines.size())
        + " without the sampler settings (about one DirectX 12 pipeline each)\n";
    strReport += std::to_string(states.size()) + " sets of states, " + std::to_string(samplers.size()) + " sets of sampler settings\n";
    CountLines(strReport, "Combinations by shape:", shapes);
    CountLines(strReport, "Combinations by formats drawn to:", targets);
    CountLines(strReport, "Combinations by smoothing:", smoothings);
    CountLines(strReport, ("Draws in the " + std::to_string(cFrames) + " frames logged call by call, " + std::to_string(cDraws) + ":").c_str(), draws);

    for (const std::string& str : notWrapped)
        strReport += "WARNING, the log is not complete: " + str + "\n";

    strReport += "\nCommon settings:";
    for (const auto& value : common)
        strReport += " " + value.first + "=" + value.second;
    strReport += "\n\nCommon sampler settings:";
    for (const auto& value : commonSamplers)
        strReport += " " + value.first + "=" + value.second;
    strReport += "\n";

    int number = 0;
    for (const std::string& strKey : order) {
        const Fields fields = ReadFields(strKey);
        strReport += "\n" + std::to_string(++number) + ". " + strKey.substr(0, strKey.find(" states=")) + "\n";
        strReport += "   settings:" + GetDifferences(states[Get(fields, "states")], common) + "\n";
        for (const std::string& strSamplers : pipelines[strKey])
            strReport += "   samplers:" + GetDifferences(samplers[strSamplers], commonSamplers) + "\n";
    }
    return strReport;
}

DeviceLogComparison CompareDeviceLogs(std::istream& logA, std::istream& logB)
{
    DeviceLogComparison result = { false, "" };
    std::string strA, strB, strFrame = "before the first frame";
    for (int line = 1; ; ++line) {
        const bool bA = ReadLine(logA, strA), bB = ReadLine(logB, strB);
        if (!bA && !bB) {
            result.bSame = line > 1;
            result.strReport = result.bSame ? "SAME: all " + std::to_string(line - 1) + " lines are the same.\n" : "Both logs are empty.\n";
            return result;
        }
        if (bA != bB || strA != strB) {
            result.strReport = "DIFFERENT, first at line " + std::to_string(line) + " (" + strFrame + "):\n  A: " + (bA ? strA : "(ends)")
                + "\n  B: " + (bB ? strB : "(ends)") + "\n";
            return result;
        }
        if (StartsWith(strA, "frame "))
            strFrame = strA;
    }
}

DeviceLogComparison CompareDeviceLogFrames(std::istream& logA, std::istream& logB)
{
    DeviceLogComparison result = { false, "" };
    Frame a, b;
    int cStill = 0, cFrames = 0;
    std::string strMatch;
    if (!ReadFrames(logA, [&](const Frame& frame) {
            cStill = frame.lines == a.lines ? cStill + 1 : 1;
            a = frame;
        })
        || !ReadFrames(logB, [&](const Frame& frame) {
            ++cFrames;
            if (frame.lines == a.lines)
                strMatch = frame.strName;
            b = frame;
        })) {
        result.strReport = "One of these is not a log of -d3dlog.\n";
        return result;
    }
    if (a.lines.empty() || b.lines.empty()) {
        result.strReport = "One of the logs has no whole frame that was logged call by call.\n";
        return result;
    }
    const std::string strStill = "The last " + std::to_string(cStill) + " whole frames of A are the same as each other.\n";
    result.bSame = !strMatch.empty();
    if (result.bSame)
        result.strReport = "SAME: " + a.strName + " of A drew the same as " + strMatch + " of B, " + std::to_string(a.lines.size()) + " lines.\n" + strStill;
    else
        result.strReport = "DIFFERENT: " + a.strName + " of A is none of the " + std::to_string(cFrames) + " whole frames of B.\n" + strStill
            + "Against " + b.strName + ", the last of B. " + DescribeDifference(a.lines, b.lines);
    return result;
}
