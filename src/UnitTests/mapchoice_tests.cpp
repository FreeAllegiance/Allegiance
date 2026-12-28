// Which maps the host of a game may choose (HostMayPickMap in src/FedSrv/serverrules.h, called for every change of settings, in a
// waiting room and before any other game).
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

namespace
{

const StaticMapInfo c_rgMaps[] = {{"m2brass", "Brass", 2}, {"m4cross", "Cross", 4}};

MissionParams Settings(const char* szMap, int nTeams)
{
  MissionParams mp;
  mp.Reset();
  strcpy_s(mp.szCustomMapFile, szMap);
  mp.nTeams = nTeams;
  return mp;
}

bool MayPick(const MissionParams& mpAsked, const MissionParams& mpNow)
{
  return HostMayPickMap(mpAsked, mpNow, c_rgMaps, 2);
}

}

TEST_SUITE("Map choice")
{
  TEST_CASE("a map the server makes itself is always fine, also when its list is empty")
  {
    CHECK(MayPick(Settings("", 2), Settings("m2brass", 2)));
    CHECK(HostMayPickMap(Settings("", 6), Settings("", 2), nullptr, 0));
  }

  TEST_CASE("a map on the server's list, with the number of teams it was made for")
  {
    CHECK(MayPick(Settings("m2brass", 2), Settings("", 2)));
    CHECK(MayPick(Settings("m4cross", 4), Settings("", 2)));
    CHECK_FALSE(MayPick(Settings("m2brass", 4), Settings("", 4)));
    CHECK_FALSE(MayPick(Settings("m4cross", 2), Settings("", 2)));
  }

  TEST_CASE("a map that isn't on the list is refused")
  {
    CHECK_FALSE(MayPick(Settings("m2other", 2), Settings("", 2)));
    CHECK_FALSE(MayPick(Settings("m2brass2", 2), Settings("", 2)));
    CHECK_FALSE(MayPick(Settings("m2bras", 2), Settings("", 2)));
    CHECK_FALSE(MayPick(Settings("Brass", 2), Settings("", 2))); // the name in the menu isn't the file
    CHECK_FALSE(HostMayPickMap(Settings("m2brass", 2), Settings("", 2), nullptr, 0));
  }

  TEST_CASE("a line of maps.txt is read, and one that can't be right is left out")
  {
    StaticMapInfo map;
    REQUIRE(ReadMapLine("4,AW5Lead,m2v2lead\r\n", map));
    CHECK(map.nNumTeams == 4);
    CHECK(strcmp(map.cbFriendlyName, "AW5Lead") == 0);
    CHECK(strcmp(map.cbIGCFile, "m2v2lead") == 0);
    CHECK(ReadMapLine("2,Brawlv2,m2xbrawlv2", map)); // the last line may have no end

    CHECK_FALSE(ReadMapLine("", map));
    CHECK_FALSE(ReadMapLine("\n", map));
    CHECK_FALSE(ReadMapLine("Brass,m2brass\n", map));
    CHECK_FALSE(ReadMapLine("2,Brass\n", map));
    CHECK_FALSE(ReadMapLine("1,Brass,m2brass\n", map));
    CHECK_FALSE(ReadMapLine("7,Brass,m2brass\n", map));

    const std::string strLong(sizeof(map.cbIGCFile), 'a'), strLongName(sizeof(map.cbFriendlyName), 'a');
    CHECK_FALSE(ReadMapLine(("2,Brass," + strLong).c_str(), map));
    CHECK(ReadMapLine(("2,Brass," + strLong.substr(1)).c_str(), map));
    CHECK_FALSE(ReadMapLine(("2," + strLongName + ",m2brass").c_str(), map));
    CHECK_FALSE(ReadMapLine((std::string(300, ' ') + "2,Brass,m2brass").c_str(), map));
  }

  TEST_CASE("whoever runs the server may start a game with another map, and its host can still change the rest")
  {
    CHECK(MayPick(Settings("m2event", 2), Settings("m2event", 2)));
    CHECK_FALSE(MayPick(Settings("m2event", 3), Settings("m2event", 2)));
    CHECK_FALSE(MayPick(Settings("m2event2", 2), Settings("m2event", 2)));
  }
}
