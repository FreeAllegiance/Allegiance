#include "typingbox.h"
#include "doctest/doctest.h"

TEST_SUITE("Typing box")
{
  TEST_CASE("the typing box starts on")
  {
    CHECK(c_bTypingBox);
  }

  TEST_CASE("typing fits the 1920 by 1080 cockpit")
  {
    const FlightBox box = GetTypingBox(1920, 1080, true, true);
    CHECK(box.x == 620);
    CHECK(box.y == 82);
    CHECK(box.width == 680);
    CHECK(box.height == 232);
  }

  TEST_CASE("typing fits the 960 by 540 cockpit")
  {
    const FlightBox box = GetTypingBox(960, 540, true, true);
    CHECK(box.x == 310);
    CHECK(box.y == 41);
    CHECK(box.width == 340);
    CHECK(box.height == 116);
  }

  TEST_CASE("typing stays centered at 2560 by 1080")
  {
    const FlightBox box = GetTypingBox(2560, 1080, true, true);
    CHECK(box.x == 940);
  }

  TEST_CASE("the typing box needs the switch, flight, plain text and room")
  {
    FlightBox box = {};
    SUBCASE("off") { box = GetTypingBox(1920, 1080, true, true, false); }
    SUBCASE("outside flight") { box = GetTypingBox(1920, 1080, false, true); }
    SUBCASE("outside plain text") { box = GetTypingBox(1920, 1080, true, false); }
    SUBCASE("zero width") { box = GetTypingBox(0, 1080, true, true); }
    CHECK(box.x == 0);
    CHECK(box.y == 0);
    CHECK(box.width == 0);
    CHECK(box.height == 0);
  }

  TEST_CASE("typing shows the last five lines")
  {
    CHECK(c_typingRows == 5);
    CHECK(FirstTypingLine(0) == 0);
    CHECK(FirstTypingLine(4) == 0);
    CHECK(FirstTypingLine(5) == 0);
    CHECK(FirstTypingLine(6) == 1);
    CHECK(FirstTypingLine(20) == 15);
  }

  TEST_CASE("the four buttons choose who gets the text")
  {
    CHECK(TypingChoice(1, true, true) == TalkTo::team);
    CHECK(TypingChoice(2, true, true) == TalkTo::everyone);
    CHECK(TypingChoice(3, true, true) == TalkTo::wing);
    CHECK(TypingChoice(4, true, true) == TalkTo::leaders);
  }

  TEST_CASE("without a wing only button three leaves the recipient alone")
  {
    CHECK(TypingChoice(1, true, false) == TalkTo::team);
    CHECK(TypingChoice(2, true, false) == TalkTo::everyone);
    CHECK(TypingChoice(3, true, false) == TalkTo::other);
    CHECK(TypingChoice(4, true, false) == TalkTo::leaders);
  }

  TEST_CASE("invalid or inactive buttons leave the recipient alone")
  {
    CHECK(TypingChoice(0, true, true) == TalkTo::other);
    CHECK(TypingChoice(5, true, true) == TalkTo::other);
    for (int button = 1; button <= 4; ++button)
    {
      CAPTURE(button);
      CHECK(TypingChoice(button, false, true) == TalkTo::other);
      CHECK(TypingChoice(button, true, true, false) == TalkTo::other);
    }
  }

  TEST_CASE("only plain text with words can pass the extra send gate for leaders")
  {
    CHECK(AllowsLeaderText(true, true, true, false, false));
    CHECK_FALSE(AllowsLeaderText(false, true, true, false, false));
    CHECK_FALSE(AllowsLeaderText(true, false, true, false, false));
    CHECK_FALSE(AllowsLeaderText(true, true, false, false, false));
    CHECK_FALSE(AllowsLeaderText(true, true, true, true, false));
    CHECK_FALSE(AllowsLeaderText(true, true, true, false, true));
    CHECK_FALSE(AllowsLeaderText(true, true, true, false, false, false));
  }
}

TEST_SUITE("Typing line")
{
  TEST_CASE("typing hints start on")
  {
    CHECK(c_bTypingHints);
  }

  TEST_CASE("Quick chat with a recipient asks the player to pick a line")
  {
    const TypingLine line = ReadTypingLine(TypingKind::quick, "Team 1", "", "");
    CHECK(line.to == "To Team 1:");
    CHECK(line.text == "Pick a line");
  }

  TEST_CASE("a ship picked for an order needs a target")
  {
    const TypingLine line = ReadTypingLine(TypingKind::target, ".Miner4", "", "");
    CHECK(line.to == "To .Miner4:");
    CHECK(line.text == "Right-click a target");
  }

  TEST_CASE("Quick chat and target hints ignore the verb and typed words")
  {
    const TypingLine quick = ReadTypingLine(TypingKind::quick, "Team 1", "attack", "here|");
    CHECK(quick.to == "To Team 1:");
    CHECK(quick.text == "Pick a line");
    const TypingLine target = ReadTypingLine(TypingKind::target, ".Miner4", "attack", "here|");
    CHECK(target.to == "To .Miner4:");
    CHECK(target.text == "Right-click a target");
  }

  TEST_CASE("turning hints off leaves the team and ship boxes empty")
  {
    const TypingLine quick = ReadTypingLine(TypingKind::quick, "Team 1", "attack", "here|", false);
    CHECK(quick.to == "To Team 1:");
    CHECK(quick.text.empty());
    const TypingLine target = ReadTypingLine(TypingKind::target, ".Miner4", "attack", "here|", false);
    CHECK(target.to == "To .Miner4:");
    CHECK(target.text.empty());
  }

  TEST_CASE("Quick chat without a recipient shows only its name")
  {
    for (bool on : {true, false})
    {
      CAPTURE(on);
      const TypingLine line = ReadTypingLine(TypingKind::quick, "", "attack", "here|", on);
      CHECK(line.to == "Quick chat");
      CHECK(line.text.empty());
    }
  }

  TEST_CASE("chat keeps exactly what was typed")
  {
    for (bool on : {true, false})
    {
      CAPTURE(on);
      for (const char* typed : {"  he|llo ", "", "|"})
      {
        CAPTURE(typed);
        const TypingLine line = ReadTypingLine(TypingKind::chat, "Team 1", "attack", typed, on);
        CHECK(line.to == "To Team 1:");
        CHECK(line.text == typed);
      }
    }
  }

  TEST_CASE("a command adds a space only when it has a verb")
  {
    for (bool on : {true, false})
    {
      CAPTURE(on);
      const TypingLine command = ReadTypingLine(TypingKind::command, "Team 1", "attack", "here|", on);
      CHECK(command.to == "To Team 1:");
      CHECK(command.text == "attack here|");
      const TypingLine words = ReadTypingLine(TypingKind::command, "Team 1", "", "here|", on);
      CHECK(words.to == "To Team 1:");
      CHECK(words.text == "here|");
    }
  }

  TEST_CASE("a shell command shows only what was typed")
  {
    for (bool on : {true, false})
    {
      CAPTURE(on);
      const TypingLine line = ReadTypingLine(TypingKind::shell, "Team 1", "attack", "/help|", on);
      CHECK(line.to.empty());
      CHECK(line.text == "/help|");
    }
  }
}
