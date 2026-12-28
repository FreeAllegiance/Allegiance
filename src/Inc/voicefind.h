#ifndef VOICEFIND_H
#define VOICEFIND_H

#include <string>
#include <vector>

constexpr bool c_bVoiceFind = true;
constexpr int c_voiceRows = 4;
constexpr int c_voiceLetters = 48;
constexpr int c_findVoiceItem = -31;

struct VoiceLine { std::string text, group; };
struct VoiceHit { int index, start; };

inline std::string LowerVoiceText(std::string text)
{
  for (char& ch : text)
    if (ch >= 'A' && ch <= 'Z')
      ch += 'a' - 'A';
  return text;
}

inline std::vector<VoiceHit> FindVoiceLines(const std::vector<VoiceLine>& lines,
                                           const std::string& query, bool on = c_bVoiceFind)
{
  std::vector<VoiceHit> hits;
  if (on && !query.empty())
  {
    const auto words = LowerVoiceText(query);
    for (int i = 0; i < (int)lines.size(); ++i)
    {
      const auto start = LowerVoiceText(lines[i].text).find(words);
      if (start != std::string::npos)
        hits.push_back({i, (int)start});
    }
  }
  return hits;
}

inline int VoicePage(int first, int change, int count)
{
  if (change > 0 && count - first > c_voiceRows)
    return first + c_voiceRows;
  if (change < 0 && first >= c_voiceRows)
    return first - c_voiceRows;
  return first;
}

inline int VoicePick(int first, int key, int count)
{
  const int row = key == 13 ? 0 : key - '1';
  if (first < 0 || first >= count || row < 0 || row >= c_voiceRows || row >= count - first)
    return -1;
  return first + row;
}

inline std::string EditVoiceQuery(std::string query, int ch)
{
  if (ch == 8 && !query.empty())
    query.pop_back();
  else if (ch >= 32 && ch <= 126 && (ch < '0' || ch > '9') && query.size() < c_voiceLetters)
    query += char(ch);
  return query;
}

#endif
