// The parts of the older HUD styles that keep clear of the others, and the places where a moved part turns solid (src/Inc/oldparts.h).
#include "oldparts.h"
#include "doctest/doctest.h"

namespace {
  std::vector<NameArea> GetAll(const OldPartAreas& areas)
  {
    std::vector<NameArea> all = areas.parts;
    all.insert(all.end(), areas.first.begin(), areas.first.end());
    return all;
  }

  bool IsOver(const NameArea& box, const std::vector<NameArea>& areas)
  {
    for (const NameArea& area : areas) {
      if (box.xMin < area.xMax && area.xMin < box.xMax && box.yMin < area.yMax && area.yMin < box.yMax)
        return true;
    }
    return false;
  }
}

TEST_SUITE("The parts of the older HUD styles")
{
  TEST_CASE("the waiting-room text is under the chat, and over the round bars")
  {
    // 2560 x 1440 with 8 lines of 13, as on the picture where the third line touched the text
    const float chatBottom = GetOldChatBottom(8.0f, 13.0f);
    CHECK(chatBottom == 113.0f);
    CHECK(GetOldRoomTop(chatBottom, 90.0f, 1440.0f) == 121.0f);

    // with few lines there is room at the old place
    CHECK(GetOldRoomTop(GetOldChatBottom(1.0f, 13.0f), 90.0f, 1440.0f) == c_oldRoomTop);

    // the chat shows no more than 125 of its lines
    CHECK(GetOldChatBottom(10.0f, 18.0f) == 126.0f);

    // no lower than over the round bars in a small window, and never over its old place
    CHECK(GetOldRoomTop(126.0f, 150.0f, 768.0f) + 150.0f <= 768.0f / 2 - c_oldBarsRadius);
    CHECK(GetOldRoomTop(126.0f, 400.0f, 768.0f) == c_oldRoomTop);
  }

  TEST_CASE("news and a vote go under the waiting-room text")
  {
    // 8 lines of chat: the news start at 104 by themselves, and the vote ends at 207
    CHECK(GetOldMessagesDrop(211.0f, 8.0f, 1440.0f) == 115.0f);
    CHECK(GetOldMessagesDrop(60.0f, 8.0f, 1440.0f) == 0.0f);
    CHECK(GetOldMessagesDrop(211.0f, 8.0f, 768.0f) + 207.0f <= 768.0f / 2 - c_oldBarsRadius);
    CHECK(GetOldMessagesDrop(211.0f, 8.0f, 480.0f) == 0.0f);
  }

  TEST_CASE("the chat shows as many lines as fit")
  {
    CHECK(GetOldChatLinesIn(500.0f, 13.0f, 10) == 10);
    CHECK(GetOldChatLinesIn(128.0f, 13.0f, 10) == 10);
    CHECK(GetOldChatLinesIn(127.0f, 13.0f, 10) < 10);
    CHECK(GetOldChatLinesIn(0.0f, 13.0f, 10) == 1);
    CHECK(GetOldChatLinesIn(-50.0f, 13.0f, 10) == 1);
    CHECK(GetOldChatLinesIn(500.0f, 13.0f, 6) == 6);
    for (float height = 40.0f; height < 140.0f; height += 1.0f) {
      const int lines = GetOldChatLinesIn(height, 13.0f, 10);
      CAPTURE(height);
      CHECK((lines == 1 || GetOldChatBottom((float)lines, 13.0f) <= height));
    }
  }

  TEST_CASE("without an older part there is no place")
  {
    CHECK(GetAll(GetOldPartAreas(OldParts(), 2560.0f, 1440.0f)).empty());
  }

  TEST_CASE("each older part has its place inside of the window, and follows its move")
  {
    const auto only = [](const OldParts& parts, float width, float height) {
      const std::vector<NameArea> areas = GetAll(GetOldPartAreas(parts, width, height));
      REQUIRE(areas.size() == 1);
      CHECK(areas[0].xMin >= 0.0f);
      CHECK(areas[0].yMin >= 0.0f);
      CHECK(areas[0].xMax <= width);
      CHECK(areas[0].yMax <= height);
      CHECK(areas[0].xMin < areas[0].xMax);
      CHECK(areas[0].yMin < areas[0].yMax);
      return areas[0];
    };
    const float sizes[][2] = { { 1024.0f, 768.0f }, { 1920.0f, 1080.0f }, { 2560.0f, 1440.0f }, { 3840.0f, 2160.0f } };
    for (const auto& size : sizes) {
      const float width = size[0];
      const float height = size[1];
      CAPTURE(width);
      {
        OldParts parts;
        parts.bChat = true;
        parts.chatLines = 8.0f;
        parts.chatLineHeight = 13.0f;
        const float top = only(parts, width, height).yMin;
        parts.chatDrop = 60.0f;
        CHECK(only(parts, width, height).yMin == top + 60.0f);
      }
      {
        OldParts parts;
        parts.bTyping = true;
        const float top = only(parts, width, height).yMin;
        parts.typingRise = 50.0f;
        CHECK(only(parts, width, height).yMin == top - 50.0f);
      }
      {
        OldParts parts;
        parts.cNews = 1;
        const float one = only(parts, width, height).yMin;
        parts.cNews = 4;
        const NameArea four = only(parts, width, height);
        CHECK(four.yMin == one - 42.0f);
        parts.cNews = 0;
        parts.bVote = true;
        CHECK(only(parts, width, height).yMin > four.yMax);
      }
      {
        OldParts parts;
        parts.cTips = 3;
        const float top = only(parts, width, height).yMin;
        parts.tipsRise = 100.0f;
        CHECK(only(parts, width, height).yMin == top - 100.0f);
      }
      {
        OldParts parts;
        parts.bMap = true;
        CHECK(only(parts, width, height).xMax < width / 2);
      }
      {
        OldParts parts;
        parts.cWeaponRows = 0;
        const float top = only(parts, width, height).yMin;
        parts.cWeaponRows = 9;
        CHECK(only(parts, width, height).yMin == top - 9 * 18.0f);
        CHECK(only(parts, width, height).xMin > width / 2);
      }
      {
        OldParts parts;
        parts.bTeleport = true;
        const NameArea list = only(parts, width, height);   // teleportpanebmp is 342 x 217
        CHECK(list.xMax - list.xMin == 342.0f);
        CHECK(list.yMax - list.yMin == 217.0f);
        CHECK(list.yMax == height / 2 + 100.0f);
      }
      for (int look = hudClassic; look < hudModern; ++look) {
        CAPTURE(look);
        OldParts parts;
        parts.target = look;
        const NameArea target = only(parts, width, height);
        if (look == hudGlass)
          CHECK(target.yMax < height / 2);
        else
          CHECK(target.yMin > height / 2);

        OldParts bars;
        bars.bars = look;
        const NameArea whole = only(bars, width, height);
        bars.barsSize = 0.5f;
        const NameArea half = only(bars, width, height);
        CHECK(half.xMax - half.xMin == (whole.xMax - whole.xMin) / 2);
        CHECK(half.xMin + half.xMax == width);
      }
    }
  }

  TEST_CASE("over a part, but not over the space beside it")
  {
    OldParts parts;
    parts.bMap = true;
    parts.bChat = true;
    parts.chatLines = 8.0f;
    parts.chatLineHeight = 13.0f;
    const std::vector<NameArea> areas = GetAll(GetOldPartAreas(parts, 2560.0f, 1440.0f));
    const auto isOver = [&areas](float x, float y) {
      for (const NameArea& area : areas) {
        if (x > area.xMin && x < area.xMax && y > area.yMin && y < area.yMax)
          return true;
      }
      return false;
    };
    // on picture 10 of job 10c the map is from 49 to 247 and from 1263 to 1391
    CHECK(isOver(60.0f, 1270.0f));
    CHECK(isOver(240.0f, 1385.0f));
    CHECK_FALSE(isOver(300.0f, 1300.0f));
    CHECK_FALSE(isOver(100.0f, 1200.0f));
    // and the chat starts at 1123, under the top edge
    CHECK(isOver(1130.0f, 20.0f));
    CHECK_FALSE(isOver(1000.0f, 20.0f));
    CHECK_FALSE(isOver(1280.0f, 200.0f));
  }

  TEST_CASE("a moved part lies over an older one, but never over a text that the player needs now, or the list of places to teleport to")
  {
    const float width = 2560.0f, height = 1440.0f;
    OldParts shown;
    shown.bMap = true;
    shown.cWeaponRows = 9;
    const NameArea overMap = { 40, height - 200, 300, height - 20 };
    const NameArea inSpace = { 600, 900, 800, 1000 };

    // what the moved parts lie on, and which of them are solid
    struct Result { std::vector<bool> solid; bool bOver; };
    const auto place = [&](const OldParts& parts, const std::vector<NameArea>& moved) {
      const OldPartAreas areas = GetOldPartAreas(parts, width, height);
      OldPartOrder order;
      Result result;
      for (const NameArea& box : moved)
        result.solid.push_back(order.Add(areas, [&box](const std::vector<NameArea>& those) { return IsOver(box, those); }));
      result.bOver = order.AreMovedOver();
      return result;
    };
    CHECK_FALSE(place(shown, {}).bOver);
    CHECK_FALSE(place(shown, { inSpace }).bOver);
    CHECK_FALSE(place(shown, { inSpace }).solid[0]);
    CHECK(place(shown, { overMap }).bOver);
    CHECK(place(shown, { inSpace, overMap }).bOver);
    CHECK(place(shown, { inSpace, overMap }).solid == std::vector<bool>{ false, true });

    for (int text = 0; text < 4; ++text) {
      CAPTURE(text);
      OldParts parts = shown;
      parts.bTyping = text == 0;
      parts.cNews = text == 1 ? 2 : 0;
      parts.bVote = text == 2;
      parts.bTeleport = text == 3;
      const std::vector<NameArea> first = GetOldPartAreas(parts, width, height).first;
      REQUIRE(first.size() == 1);
      const NameArea overText = { first[0].xMin + 5, first[0].yMin - 10, first[0].xMax + 50, first[0].yMax - 5 };
      REQUIRE_FALSE(IsOver(overText, GetOldPartAreas(parts, width, height).parts));

      // solid behind it, so that it can be read, and under it
      CHECK(place(parts, { overText }).solid[0]);
      CHECK_FALSE(place(parts, { overText }).bOver);

      // it wins over an older part that is covered at the same time, by the same part or by another
      const NameArea overBoth = { 0, 0, width, height };
      CHECK_FALSE(place(parts, { overBoth }).bOver);
      CHECK_FALSE(place(parts, { overMap, overText }).bOver);
      CHECK_FALSE(place(parts, { overText, overMap }).bOver);
      CHECK(place(parts, { overText, overMap }).solid == std::vector<bool>{ true, true });

      // and as long as no part lies on it, it changes nothing
      CHECK(place(parts, { overMap }).bOver);
      CHECK(place(shown, { overMap, overText }).bOver);

      // A bar over a part comes to the front with the moved ones, so the text wins there too: for example that of a part right under it
      const auto withBar = [&](const OldParts& those, const std::vector<NameArea>& drawn) {
        const OldPartAreas areas = GetOldPartAreas(those, width, height);
        OldPartOrder order;
        order.Add(areas, [&](const std::vector<NameArea>& old) { return IsOver(overMap, old); });
        order.AddBar(areas, drawn);
        return order.AreMovedOver();
      };
      const NameArea barOnText = { first[0].xMin, first[0].yMax - 8, first[0].xMax, first[0].yMax + 12 };
      const NameArea barUnderText = { first[0].xMin, first[0].yMax - 1, first[0].xMax, first[0].yMax + 19 };
      CHECK_FALSE(withBar(parts, { barOnText }));
      CHECK_FALSE(withBar(parts, { inSpace, barOnText }));
      CHECK(withBar(parts, { barUnderText }));
      CHECK(withBar(parts, {}));                // no pointer, so no bars
      CHECK(withBar(shown, { barOnText }));     // the text is gone
      CHECK(withBar(parts, { overMap }));       // over an older part it may lie
    }
  }
}
