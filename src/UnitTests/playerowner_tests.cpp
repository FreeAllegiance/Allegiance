#include "doctest/doctest.h"

#include <windows.h>
#include <io.h>
#include <cstring>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>

namespace {
  bool IsFolder(const std::string& path)
  {
    const DWORD attributes = GetFileAttributesA(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
  }

  std::string SourceFolder()
  {
    char path[MAX_PATH];
    const DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
    REQUIRE(length > 0);
    REQUIRE(length < MAX_PATH);

    const std::string program(path, length);
    const size_t slash = program.find_last_of("/\\");
    REQUIRE(slash != std::string::npos);
    const std::string folder = program.substr(0, slash + 1);
    for (size_t end = slash; end != std::string::npos; end = program.find_last_of("/\\", end - 1)) {
      const std::string src = program.substr(0, end + 1) + "src\\";
      if (IsFolder(src + "WinTrek") && IsFolder(src + "clintlib"))
        return src;
      if (end == 0)
        break;
    }
    FAIL("Could not find src\\WinTrek and src\\clintlib starting in ", folder);
    return "";
  }

  int CheckPlayers(const std::string& folder)
  {
    static const std::regex counted(R"(\bTRef\s*<\s*PlayerInfo\s*>)");
    int files = 0;
    _finddata_t entry;
    const intptr_t search = _findfirst((folder + "/*").c_str(), &entry);
    REQUIRE(search != -1);
    do {
      const std::string name = entry.name;
      const std::string path = folder + "/" + name;
      if (entry.attrib & _A_SUBDIR) {
        if (name != "." && name != "..")
          files += CheckPlayers(path);
        continue;
      }
      const char* ext = strrchr(entry.name, '.');
      if (!ext || (_stricmp(ext, ".cpp") && _stricmp(ext, ".h") && _stricmp(ext, ".inl")))
        continue;

      CAPTURE(path);
      std::ifstream file(path, std::ios::binary);
      REQUIRE(file.is_open());
      const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
      CHECK_FALSE(std::regex_search(source, counted));
      ++files;
    } while (_findnext(search, &entry) == 0);
    _findclose(search);
    return files;
  }
}

// PlayerList owns the players by value. Dropping the last counted reference would delete one in place.
TEST_CASE("PlayerInfo never has a counted reference")
{
  const std::string src = SourceFolder();
  const int files = CheckPlayers(src + "WinTrek") + CheckPlayers(src + "clintlib");
  CHECK(files >= 50);
}
