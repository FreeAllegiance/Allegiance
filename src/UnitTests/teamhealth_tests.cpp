#include "teamhealth.h"
#include "doctest/doctest.h"

TEST_SUITE("Teams health")
{
  TEST_CASE("team health starts on")
  {
    CHECK(c_bTeamHealth);
  }

  TEST_CASE("a current friendly hull rounds to the nearest percent, halves up")
  {
    CHECK(TeamHull(true, true, 0.8f) == 80);
    CHECK(TeamHull(true, true, 0.375f) == 38);
  }

  TEST_CASE("an empty hull shows zero and a hull above full shows 100")
  {
    CHECK(TeamHull(true, true, 0.0f) == 0);
    CHECK(TeamHull(true, true, 1.2f) == 100);
  }

  TEST_CASE("the hull is hidden for other sides, out of view or with team health off")
  {
    CHECK(TeamHull(false, true, 0.8f) == -1);
    CHECK(TeamHull(true, false, 0.8f) == -1);
    CHECK(TeamHull(true, true, 0.8f, false) == -1);
  }

  TEST_CASE("a drop in hull shows a hit for three seconds")
  {
    CHECK(TeamHit(60, 35, 0));
    CHECK(TeamHit(60, 35, 1500));
    CHECK(TeamHit(60, 35, 2999));
    CHECK_FALSE(TeamHit(60, 35, 3000));
  }

  TEST_CASE("an unknown, steady or rising hull and a negative age show no hit")
  {
    CHECK_FALSE(TeamHit(-1, 35, 0));
    CHECK_FALSE(TeamHit(35, -1, 0));
    CHECK_FALSE(TeamHit(35, 35, 0));
    CHECK_FALSE(TeamHit(35, 60, 0));
    CHECK_FALSE(TeamHit(60, 35, -1));
  }

  TEST_CASE("the side summary lists bases, kills and research running")
  {
    CHECK(TeamFigures(3, 12, 1) == "3 bases, 12 kills, 1 research running");
  }

  TEST_CASE("the summary uses singulars, skips unknown research and shows zero counts")
  {
    CHECK(TeamFigures(1, 1, -1) == "1 base, 1 kill");
    CHECK(TeamFigures(0, 0, 0) == "0 bases, 0 kills, 0 research running");
  }
}
