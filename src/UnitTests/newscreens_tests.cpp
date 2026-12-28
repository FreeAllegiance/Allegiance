// What pops up over the new screens: when it has their look, and the sizes of the menu in that look.
// The rules are in src/Inc/newscreens.h and src/Inc/menusize.h. The client calls the first for every message box and menu
// (TrekWindowImpl::AreNewScreensInUse in WinTrek.cpp) and the second for every such menu (src/engine/menu.cpp).
// Game Details and Player Pings (src/WinTrek/newpanels.cpp) use src/Inc/gamedetails.h and playerpings.h, and the key list
// (src/WinTrek/trekinput.cpp) keylist.h.
#include "newscreens.h"
#include "menusize.h"
#include "gamedetails.h"
#include "playerpings.h"
#include "keylist.h"
#include "doctest/doctest.h"

namespace
{
  const bool c_bOld = true;
  const bool c_bNew = false;

  // the numbers of lines of the largest main menu: in a waiting room, with every line that can be in it and squad tags
  const int c_cMainLines = 32;
  const int c_cMainNarrow = 12;
}

TEST_SUITE("Look of what pops up")
{
  TEST_CASE("with the classic settings it is the old look everywhere")
  {
    for (ScreenPlace place : { ScreenPlace::Home, ScreenPlace::Base, ScreenPlace::Flight })
      for (int style = hudClassic; style < hudModern; ++style)
        CHECK_FALSE(AreNewScreensInUse(place, c_bOld, c_bOld, style));
  }

  TEST_CASE("each place goes by its own setting")
  {
    CHECK(AreNewScreensInUse(ScreenPlace::Home, c_bNew, c_bOld, hudClassic));
    CHECK_FALSE(AreNewScreensInUse(ScreenPlace::Home, c_bOld, c_bNew, hudModern));

    CHECK(AreNewScreensInUse(ScreenPlace::Base, c_bOld, c_bNew, hudClassic));
    CHECK_FALSE(AreNewScreensInUse(ScreenPlace::Base, c_bNew, c_bOld, hudModern));

    CHECK(AreNewScreensInUse(ScreenPlace::Flight, c_bOld, c_bOld, hudModern));
    CHECK_FALSE(AreNewScreensInUse(ScreenPlace::Flight, c_bNew, c_bNew, hudJello));
  }
}

TEST_SUITE("Which menu the Escape key opens")
{
  const ScreenPlace c_places[] = { ScreenPlace::Home, ScreenPlace::Base, ScreenPlace::Flight };

  TEST_CASE("with the new home screen it is the new one everywhere, whatever the hangar and the flying screen are")
  {
    for (ScreenPlace place : c_places)
      for (bool bOldBase : { c_bOld, c_bNew })
        for (int style = hudClassic; style <= hudModern; ++style)
          CHECK(OpensNewEscapeMenu(false, place, c_bNew, bOldBase, style));
  }

  TEST_CASE("with the classic settings it is the classic one everywhere")
  {
    for (ScreenPlace place : c_places)
      for (int style = hudClassic; style < hudModern; ++style)
        CHECK_FALSE(OpensNewEscapeMenu(false, place, c_bOld, c_bOld, style));
  }

  TEST_CASE("with the classic home screen it goes by the screen that shows")
  {
    CHECK(OpensNewEscapeMenu(false, ScreenPlace::Base, c_bOld, c_bNew, hudClassic));
    CHECK_FALSE(OpensNewEscapeMenu(false, ScreenPlace::Home, c_bOld, c_bNew, hudModern));
    CHECK(OpensNewEscapeMenu(false, ScreenPlace::Flight, c_bOld, c_bOld, hudModern));
  }

  TEST_CASE("the player can have the classic one over all new screens")
  {
    for (ScreenPlace place : c_places)
      CHECK_FALSE(OpensNewEscapeMenu(true, place, c_bNew, c_bNew, hudModern));
  }

  TEST_CASE("Shift+Escape is the key for the classic one, and nothing near it")
  {
    const int vkEscape = 0x1B;
    CHECK(IsClassicMenuKey(vkEscape, true, true, false, false));
    CHECK_FALSE(IsClassicMenuKey(vkEscape, true, false, false, false));
    CHECK_FALSE(IsClassicMenuKey(vkEscape, false, true, false, false));
    CHECK_FALSE(IsClassicMenuKey(vkEscape, true, true, true, false));
    CHECK_FALSE(IsClassicMenuKey(vkEscape, true, true, false, true));
    CHECK_FALSE(IsClassicMenuKey(0x0D, true, true, false, false));
  }
}

TEST_SUITE("Sizes of the menu")
{
  TEST_CASE("the largest main menu fits, and its letters can be read")
  {
    for (int height : { 768, 900, 1080, 1440, 2160 }) {
      CAPTURE(height);
      const MenuSizes sizes = GetMenuSizes(height, c_cMainLines, c_cMainNarrow);
      CHECK(sizes.GetHeight(c_cMainLines, c_cMainNarrow) <= height - 2 * c_menuMargin);
      CHECK(sizes.font >= 14);
      CHECK(sizes.font <= sizes.line);
    }
  }

  TEST_CASE("it grows with the window")
  {
    const MenuSizes small = GetMenuSizes(768, 5, 0);
    const MenuSizes large = GetMenuSizes(1440, 5, 0);
    CHECK(small.line == 21);
    CHECK(small.font == 18);
    CHECK(large.line == 39);
    CHECK(large.font == 33);
    CHECK(large.edge == 2);
  }

  TEST_CASE("more lines than fit make smaller lines, and only as small as needed")
  {
    const int height = 768;
    const int cLines = 45;
    const MenuSizes sizes = GetMenuSizes(height, cLines, 0);
    CHECK(sizes.line < GetMenuSizes(height, 5, 0).line);
    CHECK(sizes.GetHeight(cLines, 0) <= height - 2 * c_menuMargin);
    CHECK(sizes.GetHeight(cLines, 0) + cLines > height - 2 * c_menuMargin);
  }

  TEST_CASE("the quick chat's longest list fits with letters as large as the chat's")
  {
    const int cLines = 34; // generalMenu in Artwork/quickchat.mdl
    for (int height : { 768, 1080, 1440, 2160 }) {
      for (int textSize : { 1, 2, 3 }) {
        for (bool bFlying : { true, false }) {
          CAPTURE(height);
          CAPTURE(textSize);
          CAPTURE(bFlying);
          const int font = GetChatFontHeight(height * 16 / 9, height, textSize, bFlying);
          const MenuSizes sizes = GetMenuSizesForFont(height, cLines, 0, font);
          CHECK(sizes.GetHeight(cLines, 0) <= height - 2 * c_menuMargin);
          CHECK(sizes.font >= (height > 768 ? font : font - 1));
          CHECK(sizes.line >= sizes.font);
        }
      }
    }
  }

  TEST_CASE("the chat's letters, as its scripts work them out")
  {
    CHECK(GetChatFontHeight(3840, 2160, 2, true) == 51);
    CHECK(GetChatFontHeight(3840, 2160, 3, true) == 57);
    CHECK(GetChatFontHeight(1920, 1080, 2, true) == 25);
    CHECK(GetChatFontHeight(1366, 768, 1, true) == 17);
    CHECK(GetChatFontHeight(1024, 768, 2, true) == 18);
    CHECK(GetChatFontHeight(3840, 2160, 2, false) == 51);
    CHECK(GetChatFontHeight(3840, 2160, 3, false) == 61);
    CHECK(GetChatFontHeight(0, 0, 0, true) == 17);
  }

  TEST_CASE("too many lines get closer together first, and only then smaller letters")
  {
    CHECK(GetMenuSizesForFont(2160, 10, 0, 51).line == 59);
    CHECK(GetMenuSizesForFont(2160, 40, 0, 51).font == 51);
    CHECK(GetMenuSizesForFont(2160, 60, 0, 51).font < 51);
    CHECK(GetMenuSizesForFont(768, 1000, 0, 51).line == 13);
  }

  TEST_CASE("it never gets too small to read, whatever it is asked")
  {
    CHECK(GetMenuSizes(768, 1000, 0).line == 13);
    CHECK(GetMenuSizes(0, 10, 10).line == 13);
    CHECK(GetMenuSizes(-5, 0, 0).line == 13);
    CHECK(GetMenuSizes(768, 0, 0).line == 21);
  }
}

TEST_SUITE("A menu that opens under the mouse")
{
  TEST_CASE("a mouse that rests, or is only bumped, chooses nothing")
  {
    CHECK_FALSE(HasMenuMouseMoved(500, 400, 500, 400));
    CHECK_FALSE(HasMenuMouseMoved(500, 400, 502, 398));
    CHECK_FALSE(HasMenuMouseMoved(500, 400, 497, 403));
  }

  TEST_CASE("a mouse that is moved counts, in every direction")
  {
    CHECK(HasMenuMouseMoved(500, 400, 504, 400));
    CHECK(HasMenuMouseMoved(500, 400, 496, 400));
    CHECK(HasMenuMouseMoved(500, 400, 500, 404));
    CHECK(HasMenuMouseMoved(500, 400, 500, 396));
    CHECK(HasMenuMouseMoved(0, 0, 900, 700));
  }
}

TEST_SUITE("Game Details in the new look")
{
  // as NewGameScreen makes it for the old window in newgamescreen.cpp, with a different value on each line
  const std::string c_strOld =
    "<Color|yellow><Font|medBoldVerdana>Game details<Font|smallFont><Color|white><p>Name: v0<p>"
    "<p>Server: <Color|green>v1<Color|white><p>Core: <Color|white>v2<Color|white><p><p>"
    "Lives: v3<p>Map Type: v4<p>Map Connectivity: v5<p>Resources: v6<p>Total money: v7<p>Scores Count: v8<p>Eject Pods: v9<p>"
    "Allow Friendly Fire: v10<p>Max Team Imbalance: v11<p>Allow Defections: v12<p>Allow Joiners: v13<p>Invulnerable Stations: v14<p>"
    "Developments: v15<p>Allow Shipyards: v16<p>Allow Tactical: v17<p>Allow Expansion: v18<p>Allow Supremacy: v19<p>"
    "Allow Empty Teams: v20<p>Allow Allied Ripcord: v21<p>Experimental: v22<p><p>";
  const int c_cOldLines = 23;

  const GameDetailRow* FindValue(const std::vector<GameDetailRow>& rows, const std::string& strValue)
  {
    const GameDetailRow* pfound = nullptr;
    for (const GameDetailRow& row : rows) {
      if (row.strValue == strValue) {
        CHECK(pfound == nullptr); // only once
        pfound = &row;
      }
    }
    return pfound;
  }

  TEST_CASE("every line of the old window shows once, under a heading")
  {
    const std::vector<GameDetailRow> rows = ReadGameDetails(c_strOld);
    int cLines = 0;
    for (const GameDetailRow& row : rows) {
      cLines += row.bHeading ? 0 : 1;
      CHECK(row.strLabel != "");
      CHECK(row.strLabel != "Other");
    }
    CHECK(cLines == c_cOldLines);
    for (int i = 0; i < c_cOldLines; ++i) {
      CAPTURE(i);
      CHECK(FindValue(rows, "v" + std::to_string(i)) != nullptr);
    }
  }

  TEST_CASE("the lines keep their meaning")
  {
    const std::vector<GameDetailRow> rows = ReadGameDetails(c_strOld);
    REQUIRE(FindValue(rows, "v10"));
    CHECK(FindValue(rows, "v10")->strLabel == "Friendly fire");
    CHECK(FindValue(rows, "v19")->strLabel == "Supremacy");
    CHECK(FindValue(rows, "v1")->bOfficial);
    CHECK_FALSE(FindValue(rows, "v2")->bOfficial);
  }

  TEST_CASE("each place counts its own lines and headings")
  {
    const std::vector<GameDetailRow> rows = ReadGameDetails(c_strOld);
    int rgcHeadings[3] = {}, rgcLines[3] = {};
    for (const GameDetailRow& row : rows) {
      CHECK(row.cHeadingsAbove == rgcHeadings[(int)row.place]);
      CHECK(row.cLinesAbove == rgcLines[(int)row.place]);
      ++(row.bHeading ? rgcHeadings : rgcLines)[(int)row.place];
    }
  }

  TEST_CASE("a line that isn't known goes under Other")
  {
    const std::vector<GameDetailRow> rows = ReadGameDetails(c_strOld + "Something New: v23<p>Just words<p>");
    REQUIRE(rows.size() >= 3);
    CHECK(rows[rows.size() - 3].strLabel == "Other");
    CHECK(rows[rows.size() - 2].strLabel == "Something New");
    CHECK(rows[rows.size() - 2].strValue == "v23");
    CHECK(rows[rows.size() - 1].strValue == "Just words");
  }

  TEST_CASE("names with odd characters stay whole")
  {
    const std::vector<GameDetailRow> rows = ReadGameDetails("Game details<p>Name: 2 < 3: come <now> & play<p>");
    REQUIRE(rows.size() == 2);
    CHECK(rows[1].strValue == "2 < 3: come <now> & play");
    CHECK(ReadGameDetails("Game details<p>Eject Pods: yes<p>")[1].strValue == "Yes");
    CHECK(ReadGameDetails("").empty());
    CHECK(ReadGameDetails("Game details<p>Name: <p>").size() == 2); // no name
  }
}

TEST_SUITE("Player Pings in the new look")
{
  TEST_CASE("good, fair and poor have the limits of the old window's colors")
  {
    CHECK(GradePing(149) == PingGrade::Good);
    CHECK(GradePing(150) == PingGrade::Fair);
    CHECK(GradePing(299) == PingGrade::Fair);
    CHECK(GradePing(300) == PingGrade::Poor);
    CHECK(GradeLoss(4) == PingGrade::Good);
    CHECK(GradeLoss(5) == PingGrade::Fair);
    CHECK(GradeLoss(14) == PingGrade::Fair);
    CHECK(GradeLoss(15) == PingGrade::Poor);
  }

  TEST_CASE("the numbers stay in the old window's range")
  {
    CHECK(MakePlayerPing("a", 0, 0, false).ping == 10);
    CHECK(MakePlayerPing("a", 1000, 100, false).ping == 1000);
    CHECK(MakePlayerPing("a", 1000, 100, false).loss == 100);
    CHECK(MakePlayerPing("a", 0xffffffff, 0xffffffff, false).ping == 999);
    CHECK(MakePlayerPing("a", 0xffffffff, 0xffffffff, false).loss == 99);
  }

  TEST_CASE("we come first, then the best connection")
  {
    std::vector<PlayerPing> pings = {
      { "e", 300, 0, false }, { "d", 50, 9, false }, { "b", 50, 1, false }, { "a", 400, 20, true }, { "c", 50, 9, false },
    };
    SortPlayerPings(pings);
    CHECK(pings[0].bOwn);
    std::string strNames;
    for (const PlayerPing& ping : pings)
      strNames += ping.strName;
    CHECK(strNames == "abcde");
  }

  TEST_CASE("the average is of all players, rounded down as before")
  {
    const PlayerPing average = GetAveragePing({ { "a", 100, 1, true }, { "b", 201, 2, false } });
    CHECK(average.ping == 150);
    CHECK(average.loss == 1);
    CHECK(GetAveragePing({}).ping == 0);
  }
}

TEST_SUITE("The key list in the new look")
{
  // in the form of g_pCommandInfo in trekinput.cpp, with the axes at the end as the old window has them
  const std::vector<KeyListEntry> c_entries = {
    { "", false }, { "Chat", false }, { "", false },
    { "Start Chat", true }, { "Chat Page Up", true },
    { "", false }, { "Targeting", false }, { "", false },
    { "Target", true }, { "", false }, { "Target Flag", true }, { "Target Nearest flag", true }, { "", false }, { "Target Artifact", true },
    { "", false }, { "Joystick", false }, { "", false },
    { "Yaw", true }, { "Pitch", true },
  };

  TEST_CASE("every command is in one group, in its order")
  {
    const std::vector<KeyListGroup> groups = GroupKeyList(c_entries);
    REQUIRE(groups.size() == 3);
    CHECK(groups[0].strName == "Chat");
    CHECK(groups[1].strName == "Targeting");
    CHECK(groups[2].strName == "Joystick");
    std::vector<int> shown, wanted;
    for (const KeyListGroup& group : groups)
      for (int line : group.lines)
        if (line != c_emptyKeyLine)
          shown.push_back(line);
    for (int i = 0; i < (int)c_entries.size(); ++i)
      if (c_entries[i].bCommand)
        wanted.push_back(i);
    CHECK(shown == wanted);
  }

  TEST_CASE("empty lines stay only between the parts of a group")
  {
    const std::vector<KeyListGroup> groups = GroupKeyList(c_entries);
    CHECK(groups[0].lines == std::vector<int>{ 3, 4 });
    CHECK(groups[1].lines == std::vector<int>{ 8, c_emptyKeyLine, 10, 11, c_emptyKeyLine, 13 });
  }

  TEST_CASE("commands without a heading aren't lost, and a heading without commands doesn't show")
  {
    const std::vector<KeyListGroup> groups = GroupKeyList({ { "Fire", true }, { "Nothing", false }, { "", false } });
    REQUIRE(groups.size() == 1);
    CHECK(groups[0].lines == std::vector<int>{ 0 });
    CHECK(GroupKeyList({}).empty());
  }

  TEST_CASE("the arrow keys step over empty lines and stop at the ends")
  {
    const KeyListGroup group = GroupKeyList(c_entries)[1]; // 8, empty, 10, 11, empty, 13
    CHECK(MoveInKeyGroup(group, 0, 1) == 2);
    CHECK(MoveInKeyGroup(group, 2, -1) == 0);
    CHECK(MoveInKeyGroup(group, 3, 1) == 5);
    CHECK(MoveInKeyGroup(group, 5, 1) == 5);
    CHECK(MoveInKeyGroup(group, 0, -1) == 0);
    CHECK(MoveInKeyGroup(group, 0, 15) == 5);
    CHECK(MoveInKeyGroup(group, 5, -6) == 0);
  }

  TEST_CASE("the list scrolls only as far as it must to show the line")
  {
    // 36 rows, of which 16 show, so 20 are hidden
    CHECK(ScrollToKeyRow(0.0f, 15, 36, 16) == 0.0f);
    CHECK(ScrollToKeyRow(0.0f, 16, 36, 16) == doctest::Approx(1 / 20.0f));
    CHECK(ScrollToKeyRow(0.5f, 12, 36, 16) == doctest::Approx(0.5f));
    CHECK(ScrollToKeyRow(0.5f, 9, 36, 16) == doctest::Approx(9 / 20.0f));
    CHECK(ScrollToKeyRow(0.0f, 35, 36, 16) == 1.0f);
    CHECK(ScrollToKeyRow(1.0f, 0, 36, 16) == 0.0f);
    CHECK(ScrollToKeyRow(0.7f, 3, 10, 16) == 0.0f); // all of it shows
  }
}
