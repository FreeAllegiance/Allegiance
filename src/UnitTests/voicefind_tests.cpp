#include "voicefind.h"
#include "doctest/doctest.h"

TEST_SUITE("Quick chat search")
{
  TEST_CASE("search starts on")
  {
    CHECK(c_bVoiceFind);
  }

  TEST_CASE("search ignores case and keeps line order")
  {
    const std::vector<VoiceLine> lines = {
      {"Attack bombers.", ""}, {"Defend bombers.", ""}, {"Need bombers.", ""},
      {"Inbound enemy bomber!", ""}, {"No.", ""}
    };
    const auto hits = FindVoiceLines(lines, "BoMb");
    REQUIRE(hits.size() == 4);
    const int starts[] = {7, 7, 5, 14};
    for (int i = 0; i < 4; ++i)
    {
      CHECK(hits[i].index == i);
      CHECK(hits[i].start == starts[i]);
    }
  }

  TEST_CASE("search skips group names and takes the first match per line")
  {
    CHECK(FindVoiceLines({{"Yes", "Bomb"}}, "bomb").empty());
    const auto hits = FindVoiceLines({{"Bomb bomb", ""}}, "bomb");
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].index == 0);
    CHECK(hits[0].start == 0);
  }

  TEST_CASE("equal lines in different groups both appear")
  {
    const auto hits = FindVoiceLines({{"Yes", "Orders"}, {"Yes", "Replies"}}, "yes");
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].index == 0);
    CHECK(hits[1].index == 1);
  }

  TEST_CASE("empty input, no match or search off gives no hits")
  {
    const std::vector<VoiceLine> lines = {{"Attack bombers.", ""}};
    CHECK(FindVoiceLines(lines, "").empty());
    CHECK(FindVoiceLines(lines, "defend").empty());
    CHECK(FindVoiceLines({}, "bomb").empty());
    CHECK(FindVoiceLines(lines, "bomb", false).empty());
  }

  TEST_CASE("the whole phrase must be together")
  {
    const auto hits = FindVoiceLines({{"Inbound enemy bomber!", ""}, {"Enemy heavy bomber", ""}}, "enemy bomb");
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].index == 0);
    CHECK(hits[0].start == 8);
  }

  TEST_CASE("pages move four rows and stop at either end")
  {
    CHECK(c_voiceRows == 4);
    CHECK(VoicePage(0, 1, 9) == 4);
    CHECK(VoicePage(4, 1, 9) == 8);
    CHECK(VoicePage(8, 1, 9) == 8);
    CHECK(VoicePage(8, -1, 9) == 4);
    CHECK(VoicePage(0, -1, 9) == 0);
    CHECK(VoicePage(0, 1, 0) == 0);
    CHECK(VoicePage(0, 1, 4) == 0);
  }

  TEST_CASE("Enter and numbers pick rows on the current page")
  {
    CHECK(VoicePick(4, 13, 9) == 4);
    CHECK(VoicePick(4, '1', 9) == 4);
    CHECK(VoicePick(4, '4', 9) == 7);
    CHECK(VoicePick(8, 13, 9) == 8);
    CHECK(VoicePick(8, '1', 9) == 8);
  }

  TEST_CASE("empty rows, bad pages and other keys pick nothing")
  {
    CHECK(VoicePick(0, 13, 0) == -1);
    CHECK(VoicePick(-1, '2', 9) == -1);
    CHECK(VoicePick(9, 13, 9) == -1);
    CHECK(VoicePick(4, '0', 9) == -1);
    CHECK(VoicePick(4, '5', 9) == -1);
    CHECK(VoicePick(4, 'a', 9) == -1);
    CHECK(VoicePick(8, '2', 9) == -1);
    CHECK(VoicePick(8, '3', 9) == -1);
    CHECK(VoicePick(8, '4', 9) == -1);
  }

  TEST_CASE("printable ASCII adds to the query except digits")
  {
    for (int ch = 32; ch <= 126; ++ch)
    {
      CAPTURE(ch);
      std::string expected = "a";
      if (ch < '0' || ch > '9')
        expected += char(ch);
      REQUIRE(EditVoiceQuery("a", ch) == expected);
    }
  }

  TEST_CASE("Backspace removes one letter and other controls leave the query alone")
  {
    CHECK(EditVoiceQuery("ab", 8) == "a");
    CHECK(EditVoiceQuery("", 8).empty());
    CHECK(EditVoiceQuery("ab", 13) == "ab");
    CHECK(EditVoiceQuery("ab", 27) == "ab");
    CHECK(EditVoiceQuery("ab", 127) == "ab");
  }

  TEST_CASE("a full query still takes Backspace")
  {
    CHECK(c_voiceLetters == 48);
    const std::string full(48, 'a');
    const auto query = EditVoiceQuery(full, 'b');
    CHECK(query == full);
    CHECK(EditVoiceQuery(query, 8) == std::string(47, 'a'));
  }
}
