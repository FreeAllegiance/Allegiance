// The score panel of the Modern flying screen: which two rows of a list show, and in what order. The rules are functions of plain values in
// src/Inc/scoreboard.h, and the client calls them.
#include "scoreboard.h"
#include "doctest/doctest.h"

namespace {
  ScoreEntry Other(int score, int cost = 0) {
    ScoreEntry entry;
    entry.score = score;
    entry.cost = cost;
    return entry;
  }
  ScoreEntry Mine(int score, int cost = 0) {
    ScoreEntry entry = Other(score, cost);
    entry.bMine = true;
    return entry;
  }
}

TEST_SUITE("Scoreboard") {
  TEST_CASE("I am best: I am first, and the other row is the best of the rest") {
    const ScorePick pick = PickScores({ Other(3), Mine(9), Other(7), Other(5) });
    CHECK(pick.first == 1);
    CHECK(pick.second == 2);
    CHECK(pick.rankSecond == 2);
  }

  TEST_CASE("I am third of four: the best is first, and mine says 3rd") {
    const ScorePick pick = PickScores({ Other(3), Other(12), Mine(5), Other(7) });
    CHECK(pick.first == 1);
    CHECK(pick.second == 2);
    CHECK(pick.rankSecond == 3);
    CHECK(GetRankText(pick.rankSecond) == "3rd");
  }

  TEST_CASE("A tie at the top is mine") {
    const ScorePick pick = PickScores({ Other(5), Mine(5) });
    CHECK(pick.first == 1);
    CHECK(pick.second == 0);
    CHECK(pick.rankSecond == 2);
  }

  TEST_CASE("All at zero: I am first, and the other row is the first of the others") {
    const ScorePick pick = PickScores({ Other(0), Other(0), Mine(0) });
    CHECK(pick.first == 2);
    CHECK(pick.second == 0);
    CHECK(pick.rankSecond == 2);
  }

  TEST_CASE("The same kills with fewer deaths rank higher") {
    CHECK(IsBetterScore(Other(4, 1), Other(4, 2)));
    CHECK_FALSE(IsBetterScore(Other(4, 2), Other(4, 1)));
    CHECK_FALSE(IsBetterScore(Other(4, 2), Other(4, 2)));
    const ScorePick pick = PickScores({ Mine(4, 2), Other(4, 1) });
    CHECK(pick.first == 1);
    CHECK(pick.second == 0);
  }

  TEST_CASE("More kills with more deaths rank higher") {
    CHECK(IsBetterScore(Other(5, 9), Other(4, 0)));
    const ScorePick pick = PickScores({ Other(4, 0), Mine(5, 9) });
    CHECK(pick.first == 1);
  }

  TEST_CASE("Only me: one row") {
    const ScorePick pick = PickScores({ Mine(2) });
    CHECK(pick.first == 0);
    CHECK(pick.second == -1);
  }

  TEST_CASE("Nobody: no row") {
    const ScorePick pick = PickScores({});
    CHECK(pick.first == -1);
    CHECK(pick.second == -1);
  }

  TEST_CASE("Without me: only the best") {
    const ScorePick pick = PickScores({ Other(2), Other(6) });
    CHECK(pick.first == 1);
    CHECK(pick.second == -1);
  }

  TEST_CASE("Rank texts") {
    CHECK(GetRankText(1) == "1st");
    CHECK(GetRankText(2) == "2nd");
    CHECK(GetRankText(3) == "3rd");
    CHECK(GetRankText(4) == "#4");
    CHECK(GetRankText(21) == "#21");
  }

  TEST_CASE("Counts say one or more") {
    CHECK(GetCountText(0, "kill") == "0 kills");
    CHECK(GetCountText(1, "kill") == "1 kill");
    CHECK(GetCountText(12, "death") == "12 deaths");
  }

  TEST_CASE("The time so far, and the time that is left") {
    CHECK(GetGameTimeText(false, 0) == "Time so far: 0:00");
    CHECK(GetGameTimeText(false, 725) == "Time so far: 12:05");
    CHECK(GetGameTimeText(false, 3600) == "Time so far: 60:00");
    CHECK(GetGameTimeText(false, -1) == "Game starting");
    CHECK(GetGameTimeText(true, 59) == "Time left: 0:59");
    CHECK(GetGameTimeText(true, -1) == "Game over");
  }

  TEST_CASE("Lines are the same only if all of them are") {
    ScoreLine line;
    line.strText = "Bios";
    line.strFigures[0] = "38% owned";
    ScoreLine other = line;
    CHECK(HasSameLines({ line }, { other }));
    CHECK_FALSE(HasSameLines({ line }, {}));
    other.strFigures[0] = "39% owned";
    CHECK_FALSE(HasSameLines({ line }, { other }));
    other = line;
    other.strRank = "1st";
    CHECK_FALSE(HasSameLines({ line }, { other }));
  }
}
