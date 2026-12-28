// The live base: when it shows, what it asks the server to see, and where its camera hangs.
// The rules are in src/Inc/livebaserules.h, and src/WinTrek/livebase.cpp calls them.
#include "livebaserules.h"
#include "mapclick.h"
#include "doctest/doctest.h"

static LiveBaseFacts EverythingFor()
{
  LiveBaseFacts facts;
  facts.bSetting = true;
  facts.bNewHangar = true;
  facts.bConnected = true;
  return facts;
}

TEST_SUITE("The new map in flight and in the command view")
{
  static NewFlightMapFacts FlyingWithNewHangar()
  {
    NewFlightMapFacts facts;
    facts.bModernHUD = true;
    facts.bNewHangar = true;
    return facts;
  }

  TEST_CASE("with the Modern HUD and the new hangar, and nothing else is asked")
  {
    CHECK(HasNewFlightMap(FlyingWithNewHangar()));
    // What the hangar shows isn't among these three. With it, players of "Live window", "Sector map" and "Ship" would get the old map again
    static_assert(sizeof(NewFlightMapFacts) == 3 * sizeof(bool), "nothing that happens in base may change the map in flight");
  }

  TEST_CASE("not with another HUD style, with the classic hangar, or in a lesson")
  {
    NewFlightMapFacts facts = FlyingWithNewHangar();
    facts.bModernHUD = false;
    CHECK_FALSE(HasNewFlightMap(facts));
    facts = FlyingWithNewHangar();
    facts.bNewHangar = false;
    CHECK_FALSE(HasNewFlightMap(facts));
    facts = FlyingWithNewHangar();
    facts.bLesson = true;
    CHECK_FALSE(HasNewFlightMap(facts));
    CHECK_FALSE(HasNewFlightMap(NewFlightMapFacts()));
  }
}

TEST_SUITE("Live base: when it shows")
{
  TEST_CASE("only with the setting")
  {
    CHECK(ShowsLiveBase(EverythingFor()));
    LiveBaseFacts facts = EverythingFor();
    facts.bSetting = false;
    CHECK_FALSE(ShowsLiveBase(facts));
    CHECK_FALSE(ShowsLiveBase(LiveBaseFacts()));
  }

  TEST_CASE("not with the classic hangar, without a match or a lesson, after \"Hangar\", or when its script failed")
  {
    LiveBaseFacts facts = EverythingFor();
    facts.bNewHangar = false;
    CHECK_FALSE(ShowsLiveBase(facts));
    facts = EverythingFor();
    facts.bConnected = false;
    CHECK_FALSE(ShowsLiveBase(facts));
    facts = EverythingFor();
    facts.bHangarChosen = true;
    CHECK_FALSE(ShowsLiveBase(facts));
    facts = EverythingFor();
    facts.bFailed = true;
    CHECK_FALSE(ShowsLiveBase(facts));
  }

  TEST_CASE("in a lesson as in a match, although there is no server")
  {
    LiveBaseFacts facts = EverythingFor();
    facts.bConnected = false;
    facts.bLesson = true;
    CHECK(ShowsLiveBase(facts));
    facts.bSetting = false;
    CHECK_FALSE(ShowsLiveBase(facts));
    facts.bSetting = true;
    facts.bHangarChosen = true;
    CHECK_FALSE(ShowsLiveBase(facts));
  }
}

TEST_SUITE("Live base: asking for a view")
{
  const int c_none = c_noLiveSector;

  TEST_CASE("asks once, and not again when the answer is there")
  {
    LiveViewRequest view;
    CHECK(view.Update(c_none, 5, 0.1f) == 5);
    CHECK(view.Update(c_none, 5, 0.1f) == c_none);
    CHECK(view.Update(c_none, 5, 0.1f) == c_none);
    CHECK(view.Update(5, 5, 0.1f) == c_none);
    CHECK(view.Update(5, 5, 10.0f) == c_none);
  }

  TEST_CASE("nothing wanted, nothing asked")
  {
    LiveViewRequest view;
    CHECK(view.Update(c_none, c_none, 0.1f) == c_none);
    CHECK(view.Update(3, c_none, 0.1f) == c_none);
  }

  TEST_CASE("fast clicks: waits for the answer to the first, and ends at the last")
  {
    LiveViewRequest view;
    CHECK(view.Update(1, 2, 0.1f) == 2);
    CHECK(view.Update(1, 3, 0.1f) == c_none);
    CHECK(view.Update(1, 4, 0.1f) == c_none);
    CHECK(view.Update(2, 4, 0.1f) == 4);
    CHECK(view.Update(4, 4, 0.1f) == c_none);
  }

  TEST_CASE("back again before the answer came: the late answer is put right")
  {
    LiveViewRequest view;
    CHECK(view.Update(1, 2, 0.1f) == 2);
    CHECK(view.Update(1, 1, 0.1f) == c_none);
    CHECK(view.Update(2, 1, 0.1f) == 1);
    CHECK(view.Update(1, 1, 0.1f) == c_none);
  }

  TEST_CASE("no answer: asks again after a while")
  {
    LiveViewRequest view;
    CHECK(view.Update(c_none, 7, 0.0f) == 7);
    CHECK(view.Update(c_none, 7, LiveViewRequest::c_secondsPatience * 0.9f) == c_none);
    CHECK(view.Update(c_none, 7, LiveViewRequest::c_secondsPatience * 0.2f) == 7);
    CHECK(view.Update(c_none, 7, 0.1f) == c_none);
  }
}

TEST_SUITE("Live base: camera")
{
  const float c_pi = 3.14159265f;
  const LiveSphere base = { 1000.0f, 0.0f, 0.0f, 100.0f };

  TEST_CASE("farther from a larger base, within limits")
  {
    CHECK(GetLiveCameraDistance(10.0f) == doctest::Approx(300.0f));
    CHECK(GetLiveCameraDistance(100.0f) == doctest::Approx(650.0f));
    CHECK(GetLiveCameraDistance(200.0f) > GetLiveCameraDistance(100.0f));
    CHECK(GetLiveCameraDistance(5000.0f) == doctest::Approx(4000.0f));
  }

  TEST_CASE("comes in once, and then stays")
  {
    CHECK(GetLiveCameraArrival(0.0f) == doctest::Approx(1.35f));
    float last = GetLiveCameraArrival(0.0f);
    for (float seconds = 0.1f; seconds < c_liveCameraArriveSeconds; seconds += 0.1f)
    {
      CHECK(GetLiveCameraArrival(seconds) < last);
      last = GetLiveCameraArrival(seconds);
    }
    CHECK(GetLiveCameraArrival(c_liveCameraArriveSeconds) == doctest::Approx(1.0f));
    CHECK(GetLiveCameraArrival(1000.0f) == doctest::Approx(1.0f));
  }

  TEST_CASE("swings slowly to both sides and starts in the middle")
  {
    CHECK(GetLiveCameraSwing(0.0f) == doctest::Approx(0.0f));
    CHECK(GetLiveCameraSwing(c_liveCameraSwingSeconds * 0.25f) == doctest::Approx(c_liveCameraSwing));
    CHECK(GetLiveCameraSwing(c_liveCameraSwingSeconds * 0.75f) == doctest::Approx(-c_liveCameraSwing));
    for (float seconds = 0.0f; seconds < 200.0f; seconds += 0.5f)
    {
      CHECK(std::fabs(GetLiveCameraSwing(seconds)) <= c_liveCameraSwing);
      // less than one degree in a second
      CHECK(std::fabs(GetLiveCameraSwing(seconds + 1.0f) - GetLiveCameraSwing(seconds)) < c_pi / 180.0f);
    }
  }

  TEST_CASE("looks over the base at the middle of the sector")
  {
    CHECK(std::cos(ChooseLiveCameraAngle(base, c_liveCameraHeight, 650.0f, {}, 0.0f, 0.0f)) == doctest::Approx(1.0f));
    const LiveSphere other = { 0.0f, -3000.0f, 200.0f, 100.0f };
    CHECK(std::sin(ChooseLiveCameraAngle(other, c_liveCameraHeight, 650.0f, {}, 0.0f, 0.0f)) == doctest::Approx(-1.0f));
  }

  TEST_CASE("goes toward the side with the sun, and only follows it for a base in the middle")
  {
    CHECK(std::sin(ChooseLiveCameraAngle(base, c_liveCameraHeight, 650.0f, {}, 0.0f, 1.0f)) > 0.2f);
    const LiveSphere middle = { 0.0f, 0.0f, 0.0f, 100.0f };
    CHECK(std::sin(ChooseLiveCameraAngle(middle, c_liveCameraHeight, 650.0f, {}, 0.0f, 1.0f)) == doctest::Approx(1.0f));
  }

  TEST_CASE("nothing between it and the base, not even while it swings")
  {
    // a rock right in the best place, about halfway to the camera
    const std::vector<LiveSphere> others = { { 1300.0f, 0.0f, 120.0f, 80.0f } };
    REQUIRE(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, others));
    const float angle = ChooseLiveCameraAngle(base, c_liveCameraHeight, 650.0f, others, 0.0f, 0.0f);
    for (float swing : { -c_liveCameraSwing, 0.0f, c_liveCameraSwing })
      CHECK_FALSE(IsLiveCameraBlocked(base, angle + swing, c_liveCameraHeight, 650.0f, others));
    CHECK(std::cos(angle) > 0.0f); // and still at the outer side
  }

  TEST_CASE("something behind the base, far away or beside it doesn't count, and a rock around the camera does")
  {
    CHECK_FALSE(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, { { 700.0f, 0.0f, 0.0f, 80.0f } }));
    CHECK_FALSE(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, { { 1300.0f, 900.0f, 120.0f, 80.0f } }));
    CHECK_FALSE(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, { { 1010.0f, 60.0f, 0.0f, 50.0f } }));
    const float x = 1000.0f + 650.0f * std::cos(c_liveCameraHeight), z = 650.0f * std::sin(c_liveCameraHeight);
    CHECK(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, { { x + 100.0f, 0.0f, z, 200.0f } }));
  }

  TEST_CASE("rocks everywhere: still gives an angle")
  {
    std::vector<LiveSphere> others;
    for (int i = 0; i < 24; ++i)
      others.push_back({ 1000.0f + 400.0f * std::cos(i * c_pi / 12.0f), 400.0f * std::sin(i * c_pi / 12.0f), 150.0f, 200.0f });
    const float angle = ChooseLiveCameraAngle(base, c_liveCameraHeight, 650.0f, others, 0.0f, 0.0f);
    CHECK(angle >= 0.0f);
    CHECK(angle < 2.0f * c_pi);
  }

  TEST_CASE("the sun is where the card gets its light from")
  {
    // the light goes along -x, y, -z of the sector's direction
    CHECK(GetLiveSun(1.0f, 0.0f).x == doctest::Approx(1.0f));
    CHECK(GetLiveSun(0.0f, 1.0f).y == doctest::Approx(-1.0f));
  }

  TEST_CASE("the lit side is what we see, wherever the sun is")
  {
    for (int i = 0; i < 16; ++i)
    {
      const float at = i * c_pi / 8.0f;
      const LiveCameraPlace place = ChooseLiveCamera(base, c_liveCameraHeight, 650.0f, {}, { std::cos(at), std::sin(at) });
      CHECK(std::cos(place.angle - at) > 0.85f);
      CHECK(place.height == doctest::Approx(c_liveCameraHeight));
      CHECK(place.distance == doctest::Approx(650.0f));
    }
  }

  TEST_CASE("a sun right above or below leaves the side away from the middle")
  {
    CHECK(std::cos(ChooseLiveCamera(base, c_liveCameraHeight, 650.0f, {}, { 0.0f, 0.0f }).angle) == doctest::Approx(1.0f));
  }

  TEST_CASE("a small rock on the lit side: still that side, with a free view")
  {
    const std::vector<LiveSphere> others = { { 1300.0f, 0.0f, 120.0f, 40.0f } };
    const LiveCameraPlace place = ChooseLiveCamera(base, c_liveCameraHeight, 650.0f, others, { 1.0f, 0.0f });
    CHECK(std::cos(place.angle) > 0.6f);
    for (float swing : { -c_liveCameraSwing, 0.0f, c_liveCameraSwing })
      CHECK_FALSE(IsLiveCameraBlocked(base, place.angle + swing, place.height, place.distance, others));
  }

  TEST_CASE("a row of rocks on the lit side: looks over them instead of at the dark side")
  {
    std::vector<LiveSphere> others;
    for (int i = -5; i <= 5; ++i)
      others.push_back({ 1000.0f + 400.0f * std::cos(i * c_pi / 12.0f), 400.0f * std::sin(i * c_pi / 12.0f), 60.0f, 80.0f });
    REQUIRE(IsLiveCameraBlocked(base, 0.0f, c_liveCameraHeight, 650.0f, others));
    const LiveCameraPlace place = ChooseLiveCamera(base, c_liveCameraHeight, 650.0f, others, { 1.0f, 0.0f });
    CHECK(std::cos(place.angle) > 0.6f);
    CHECK(place.height > c_liveCameraHeight);
    for (float swing : { -c_liveCameraSwing, 0.0f, c_liveCameraSwing })
      CHECK_FALSE(IsLiveCameraBlocked(base, place.angle + swing, place.height, place.distance, others));
  }

  TEST_CASE("a rock in front of the edge of the base is in the way, and one beside the base isn't")
  {
    CHECK(IsLiveCameraBlocked(base, 0.0f, 0.0f, 650.0f, { { 1150.0f, 85.0f, 0.0f, 30.0f } }));
    CHECK_FALSE(IsLiveCameraBlocked(base, 0.0f, 0.0f, 650.0f, { { 1500.0f, 85.0f, 0.0f, 30.0f } }));
  }
}

TEST_SUITE("Live base: clicks on the map")
{
  TEST_CASE("a base of ours moves us, and everything else only changes the view")
  {
    CHECK(GetLiveMapClick(false, false, true, false) == LiveMapClick::Move);
    CHECK(GetLiveMapClick(false, false, false, false) == LiveMapClick::Look);
    CHECK(GetLiveMapClick(false, true, false, false) == LiveMapClick::Home);
    CHECK(GetLiveMapClick(false, true, true, false) == LiveMapClick::Home);
  }

  TEST_CASE("a click never takes someone out of a turret")
  {
    CHECK(GetLiveMapClick(false, false, true, true) == LiveMapClick::Look);
    CHECK(GetLiveMapClick(false, true, true, true) == LiveMapClick::Home);
  }

  TEST_CASE("nothing while we are moving")
  {
    for (bool bHome : { false, true })
      for (bool bBase : { false, true })
        CHECK(GetLiveMapClick(true, bHome, bBase, false) == LiveMapClick::None);
  }

  TEST_CASE("a map that only looks never moves us")
  {
    CHECK(GetLiveMapClick(false, false, true, false, true) == LiveMapClick::Look);
    CHECK(GetLiveMapClick(false, false, false, false, true) == LiveMapClick::Look);
    CHECK(GetLiveMapClick(false, true, true, false, true) == LiveMapClick::Home);
    CHECK(GetLiveMapClick(true, false, true, false, true) == LiveMapClick::None);
  }

  static LiveMapLine Line(const char* szLooking, const char* szPointed, LiveMapClick click)
  {
    LiveMapLine line;
    line.strHome = "Vega";
    line.strLooking = szLooking;
    line.strPointed = szPointed;
    line.click = click;
    line.bCanMove = true;
    return line;
  }

  TEST_CASE("the line says what a click does before it, while clicks move us")
  {
    CHECK(GetLiveMapLine(Line("", "", LiveMapClick::None)) == "Click your base to move, any other to look");
    CHECK(GetLiveMapLine(Line("", "Vega", LiveMapClick::Home)) == "You're here");
    CHECK(GetLiveMapLine(Line("", "Altair", LiveMapClick::Move)) == "Click to move to this base");
    CHECK(GetLiveMapLine(Line("", "Altair", LiveMapClick::Look)) == "Click to look at Altair");
    CHECK(GetLiveMapLine(Line("Altair", "", LiveMapClick::None)) == "Click Vega to go back to your base");
    CHECK(GetLiveMapLine(Line("Altair", "Vega", LiveMapClick::Home)) == "Click to go back to your base");
    CHECK(GetLiveMapLine(Line("Altair", "Altair", LiveMapClick::Look)) == "Looking at Altair");
    CHECK(GetLiveMapLine(Line("Altair", "Altair", LiveMapClick::Move)) == "Click to move to this base");

    LiveMapLine line = Line("", "Altair", LiveMapClick::Move);
    line.strLosesShip = "Bomber";
    CHECK(GetLiveMapLine(line) == "This base can't keep your Bomber");
    line = Line("", "Altair", LiveMapClick::Look);
    line.strWhyNoMove = "Your base there has no ship for you";
    CHECK(GetLiveMapLine(line) == "Your base there has no ship for you");
    line.strLooking = "Altair"; // it was clicked, and shows
    CHECK(GetLiveMapLine(line) == "Looking at Altair");
    line = Line("", "", LiveMapClick::None);
    line.bCanMove = false;
    CHECK(GetLiveMapLine(line) == "Click a sector to look at it");
  }

  TEST_CASE("and while they only look")
  {
    LiveMapLine line = Line("", "", LiveMapClick::None);
    line.bAtLook = true;
    CHECK(GetLiveMapLine(line) == "A click only looks. Click your own sector to move again.");
    line = Line("Altair", "Vega", LiveMapClick::Home);
    line.bAtLook = true;
    CHECK(GetLiveMapLine(line) == "Click your own sector to move again");
    line = Line("Altair", "Rigel", LiveMapClick::Look);
    line.bAtLook = true;
    CHECK(GetLiveMapLine(line) == "Click to look at Rigel");
    line = Line("Altair", "", LiveMapClick::None);
    line.bAtLook = true;
    line.bCanMove = false; // there is nothing to move to, so nothing about that
    CHECK(GetLiveMapLine(line) == "Click Vega to go back to your base");
  }

  TEST_CASE("the hint fits over the map")
  {
    CHECK(GetLiveMapHint("", "Vega", false, "", false, true) == "Click your base to move, any other to look");
    CHECK(GetLiveMapHint("", "Vega", true, "", false, true) == "Click to move to this base");
    CHECK(GetLiveMapHint("", "Vega", true, "Bomber", false, true) == "This base can't keep your Bomber");
    CHECK(GetLiveMapHint("Altair", "Vega", false, "", false, true) == "Click Vega to go back to your base");
    CHECK(GetLiveMapHint("Altair", "Vega", true, "", false, true) == "Click to move to this base");
    CHECK(GetLiveMapHint("", "Vega", true, "", true, true) == "Click a sector to look at it");
    CHECK(GetLiveMapHint("", "Vega", false, "", false, true).size() <= 42);
  }
}

TEST_SUITE("Live base: moving to another base")
{
  TEST_CASE("goes on while the game is locked, and arrives with the same ship")
  {
    LiveMoveTracker move;
    CHECK(move.Update(1, 10, false, 0.1f) == LiveMove::None);
    move.Start(2, 10);
    CHECK(move.IsGoing());
    CHECK(move.Update(1, 10, true, 0.1f) == LiveMove::Going);
    CHECK(move.Update(2, 10, true, 0.1f) == LiveMove::Going);
    CHECK(move.Update(2, 10, false, 0.1f) == LiveMove::Arrived);
    CHECK_FALSE(move.IsGoing());
    CHECK(move.Update(2, 10, false, 0.1f) == LiveMove::None);
  }

  TEST_CASE("a base that can't keep the ship: told after the new one is loaded out")
  {
    LiveMoveTracker move;
    move.Start(2, 10);
    CHECK(move.Update(2, 10, true, 0.1f) == LiveMove::Going);
    CHECK(move.Update(2, 11, true, 0.1f) == LiveMove::Going);
    CHECK(move.Update(2, 11, false, 0.1f) == LiveMove::LostShip);
    move.Start(3, 11);
    CHECK(move.Update(3, -1, false, 0.1f) == LiveMove::LostShip);
  }

  TEST_CASE("refused: still at the old base")
  {
    LiveMoveTracker move;
    move.Start(2, 10);
    CHECK(move.Update(1, 10, true, 0.1f) == LiveMove::Going);
    CHECK(move.Update(1, 10, false, 0.1f) == LiveMove::Failed);
    CHECK_FALSE(move.IsGoing());
  }

  TEST_CASE("slow once, and then it still arrives")
  {
    LiveMoveTracker move;
    move.Start(2, 10);
    CHECK(move.Update(1, 10, true, LiveMoveTracker::c_secondsQuiet * 0.9f) == LiveMove::Going);
    CHECK(move.Update(1, 10, true, LiveMoveTracker::c_secondsQuiet * 0.2f) == LiveMove::Slow);
    CHECK(move.Update(1, 10, true, LiveMoveTracker::c_secondsQuiet) == LiveMove::Going);
    CHECK(move.Update(2, 10, false, 0.1f) == LiveMove::Arrived);
    move.Start(3, 10);
    CHECK(move.Update(2, 10, true, 0.1f) == LiveMove::Going); // the next one starts counting again
  }

  TEST_CASE("what the line says")
  {
    const std::string to = "Outpost in Altair", from = "Garrison in Vega";
    CHECK(GetLiveMoveText(LiveMove::Going, to, from, "Scout", "Scout") == "Moving to Outpost in Altair...");
    CHECK(GetLiveMoveText(LiveMove::Arrived, to, from, "Scout", "Scout") == "You moved to Outpost in Altair with your Scout.");
    CHECK(GetLiveMoveText(LiveMove::Arrived, to, from, "", "") == "You moved to Outpost in Altair.");
    CHECK(GetLiveMoveText(LiveMove::LostShip, to, from, "Bomber", "Scout")
      == "You moved to Outpost in Altair, which can't keep your Bomber. Your ship now: Scout.");
    CHECK(GetLiveMoveText(LiveMove::LostShip, to, from, "Bomber", "")
      == "You moved to Outpost in Altair, which can't keep your Bomber. You have no ship now.");
    CHECK(GetLiveMoveText(LiveMove::Failed, to, from, "Scout", "Scout") == "You couldn't move. You are still at Garrison in Vega.");
    CHECK(GetLiveMoveText(LiveMove::None, to, from, "Scout", "Scout").empty());
  }
}

TEST_SUITE("Live base: while there is no view")
{
  TEST_CASE("quick answers show no line")
  {
    LiveViewWait wait;
    wait.Update(c_noLiveSector, 5, 0.1f);
    wait.Update(c_noLiveSector, 5, 0.3f);
    CHECK(wait.GetText("Vega") == "");
    wait.Update(5, 5, 0.3f);
    CHECK(wait.GetText("Vega") == "");
    CHECK_FALSE(wait.IsLong());
  }

  TEST_CASE("a slow answer does, until it is there")
  {
    LiveViewWait wait;
    wait.Update(c_noLiveSector, 5, 0.1f);
    wait.Update(c_noLiveSector, 5, 1.0f);
    CHECK(wait.GetText("Vega") == "Waiting for the view of Vega...");
    wait.Update(5, 5, 0.1f);
    CHECK(wait.GetText("Vega") == "");
  }

  TEST_CASE("no answer: says that the rest works")
  {
    LiveViewWait wait;
    wait.Update(3, 5, 0.1f);
    CHECK_FALSE(wait.IsLong());
    wait.Update(3, 5, LiveViewWait::c_secondsLong * 1.1f);
    CHECK(wait.IsLong());
    CHECK(wait.GetText("Vega") == "There is no view of Vega yet. You can launch, and everything else works too.");
  }

  TEST_CASE("another wish starts again")
  {
    LiveViewWait wait;
    wait.Update(3, 5, 0.1f);
    wait.Update(3, 5, 60.0f);
    CHECK(wait.IsLong());
    wait.Update(3, 4, 0.1f);
    CHECK_FALSE(wait.IsLong());
    CHECK(wait.GetText("Deneb") == "");
  }

  TEST_CASE("the server is asked more than once before that")
  {
    LiveViewRequest view;
    int cAsked = 0;
    for (float t = 0.0f; t < LiveViewWait::c_secondsLong; t += 0.1f)
      cAsked += view.Update(c_noLiveSector, 5, 0.1f) == 5;
    CHECK(cAsked == 3);
  }
}

TEST_SUITE("Live base: what the ship carries")
{
  static std::vector<LiveShipRow> Rows(size_t c)
  {
    std::vector<LiveShipRow> rows;
    for (size_t i = 0; i < c; ++i)
      rows.push_back({ "", "Part " + std::to_string(i + 1), "" });
    return rows;
  }

  TEST_CASE("rows that fit stay as they are")
  {
    CHECK(FitLiveShipRows(Rows(0), 10).empty());
    CHECK(FitLiveShipRows(Rows(10), 10) == Rows(10));
  }

  TEST_CASE("the last row counts the ones that don't fit")
  {
    const std::vector<LiveShipRow> rows = FitLiveShipRows(Rows(13), 10);
    REQUIRE(rows.size() == 10);
    CHECK(rows[8].strName == "Part 9");
    CHECK(rows[9].strName == "And 4 more"); // 10 to 13
  }

  TEST_CASE("cargo")
  {
    CHECK(GetLiveCargoText(0, 5) == "Empty");
    CHECK(GetLiveCargoText(3, 5) == "3 used, 2 free");
    CHECK(GetLiveCargoText(5, 5) == "Full");
  }
}

TEST_SUITE("Live base: taking another ship")
{
  static void Wait(LiveShipList& list, float seconds)
  {
    for (float t = 0.0f; t < seconds; t += 0.05f)
      list.Update(0.05f);
  }

  TEST_CASE("a double click on the ship opens the list and doesn't close it, and a later click does")
  {
    LiveShipList list;
    CHECK(list.OnClick()); // the first click ever, also right after the hangar opened
    CHECK(list.IsOpen());
    Wait(list, 0.2f);
    CHECK_FALSE(list.OnClick());
    CHECK(list.IsOpen());
    Wait(list, 0.5f);
    CHECK_FALSE(list.OnClick());
    CHECK_FALSE(list.IsOpen());
    CHECK(list.OnClick()); // opening it again never waits
  }

  TEST_CASE("the second click of a double click on a row stays in the place of the list, and later ones don't")
  {
    LiveShipList list;
    CHECK_FALSE(list.IsJustTaken());
    list.OnClick();
    CHECK_FALSE(list.IsJustTaken());
    Wait(list, 1.0f);
    list.OnTaken();
    CHECK_FALSE(list.IsOpen());
    CHECK(list.IsJustTaken());
    list.Close(); // the game is locked until the server has answered, which closes it too
    CHECK(list.IsJustTaken());
    list.Update(3.0f); // one long frame isn't enough
    CHECK(list.IsJustTaken());
    Wait(list, 0.6f);
    CHECK_FALSE(list.IsJustTaken());
  }

  TEST_CASE("Escape closes the list at once, and then nothing keeps the clicks")
  {
    LiveShipList list;
    list.OnClick();
    list.Close();
    CHECK_FALSE(list.IsOpen());
    CHECK_FALSE(list.IsJustTaken());
  }

  TEST_CASE("goes on while the game is locked, and ends once with the answer")
  {
    LiveShipTracker change;
    CHECK(change.Update(false, 0.1f) == LiveShipChange::None);
    change.Start();
    CHECK(change.IsGoing());
    CHECK(change.Update(true, 0.1f) == LiveShipChange::Going);
    change.OnAnswer(true);
    CHECK(change.Update(false, 0.1f) == LiveShipChange::Done);
    CHECK_FALSE(change.IsGoing());
    CHECK(change.Update(false, 0.1f) == LiveShipChange::None);
  }

  TEST_CASE("without all of its parts, and without an answer")
  {
    LiveShipTracker change;
    change.Start();
    change.OnAnswer(false);
    CHECK(change.Update(false, 0.1f) == LiveShipChange::Incomplete);
    change.Start(); // the last answer isn't for this one
    CHECK(change.Update(false, 0.1f) == LiveShipChange::Failed);
  }

  TEST_CASE("an answer to something else, such as a launch, counts for nothing")
  {
    LiveShipTracker change;
    change.OnAnswer(true);
    CHECK(change.Update(false, 0.1f) == LiveShipChange::None);
    change.Start();
    CHECK(change.Update(true, 0.1f) == LiveShipChange::Going);
  }

  TEST_CASE("training has no server, so nothing is locked and the answer is there at once")
  {
    LiveShipTracker change;
    change.Start();
    change.OnAnswer(true);
    CHECK(change.Update(false, 0.1f) == LiveShipChange::Done);
  }

  TEST_CASE("slow once, and then it still ends")
  {
    LiveShipTracker change;
    change.Start();
    int cSlow = 0;
    for (float t = 0.0f; t < 10.0f; t += 0.1f)
      cSlow += change.Update(true, 0.1f) == LiveShipChange::Slow;
    CHECK(cSlow == 1);
    change.OnAnswer(true);
    CHECK(change.Update(false, 0.1f) == LiveShipChange::Done);
  }

  TEST_CASE("what the line says")
  {
    CHECK(GetLiveShipChangeText(LiveShipChange::Going, "Bomber", "", false) == "Getting the Bomber...");
    CHECK(GetLiveShipChangeText(LiveShipChange::Going, "Bomber", "", true) == "Launching with the Bomber...");
    CHECK(GetLiveShipChangeText(LiveShipChange::Done, "Bomber", "Bomber", false) == "Your ship now: Bomber.");
    CHECK(GetLiveShipChangeText(LiveShipChange::Incomplete, "Bomber", "Bomber", true)
      == "This base didn't have all of the Bomber. Look at Ship and parts. You haven't launched.");
    CHECK(GetLiveShipChangeText(LiveShipChange::Failed, "Bomber", "Scout", false) == "You couldn't change your ship. You still have the Scout.");
    CHECK(GetLiveShipChangeText(LiveShipChange::Failed, "Bomber", "", true) == "You couldn't change your ship. You haven't launched.");
  }
}

TEST_SUITE("Live base: warnings")
{
  TEST_CASE("none, then one, and it stays a while after it is over")
  {
    LiveWarningChooser chooser;
    CHECK(chooser.Update({}, 0.1f).idSector == c_noLiveSector);
    CHECK(chooser.Update({ { 4, 20 } }, 0.1f).idSector == 4);
    CHECK(chooser.Update({}, LiveWarningChooser::c_secondsStays * 0.9f).idSector == 4);
    CHECK(chooser.Update({}, LiveWarningChooser::c_secondsStays * 0.2f).idSector == c_noLiveSector);
  }

  TEST_CASE("the worst shows first")
  {
    LiveWarningChooser chooser;
    const LiveWarning& warning = chooser.Update({ { 1, 20 }, { 2, 22 }, { 3, 21 } }, 0.1f);
    CHECK(warning.idSector == 2);
    CHECK(warning.threat == 22);
  }

  TEST_CASE("an equal one elsewhere doesn't take its place, and a worse one does")
  {
    LiveWarningChooser chooser;
    CHECK(chooser.Update({ { 4, 20 } }, 0.1f).idSector == 4);
    CHECK(chooser.Update({ { 1, 20 }, { 4, 20 } }, 60.0f).idSector == 4);
    CHECK(chooser.Update({ { 1, 21 }, { 4, 20 } }, 0.1f).idSector == 1);
  }

  TEST_CASE("one that comes and goes doesn't blink")
  {
    LiveWarningChooser chooser;
    CHECK(chooser.Update({ { 4, 20 } }, 0.1f).idSector == 4);
    for (int i = 0; i < 20; ++i)
    {
      CHECK(chooser.Update({}, 1.0f).idSector == 4);
      CHECK(chooser.Update({ { 4, 20 } }, 1.0f).idSector == 4);
    }
  }

  TEST_CASE("after it is over, the next one shows")
  {
    LiveWarningChooser chooser;
    CHECK(chooser.Update({ { 4, 20 } }, 0.1f).idSector == 4);
    CHECK(chooser.Update({ { 1, 20 } }, LiveWarningChooser::c_secondsStays * 0.5f).idSector == 4);
    CHECK(chooser.Update({ { 1, 20 } }, LiveWarningChooser::c_secondsStays * 0.6f).idSector == 1);
  }

  TEST_CASE("its text follows its own sector")
  {
    LiveWarningChooser chooser;
    CHECK(chooser.Update({ { 4, 20 } }, 0.1f).threat == 20);
    CHECK(chooser.Update({ { 4, 22 } }, 0.1f).threat == 22);
    CHECK(chooser.Update({ { 4, 21 } }, 0.1f).threat == 21);
  }

  TEST_CASE("the button does what a click on the map does")
  {
    CHECK(GetLiveWarningButton(LiveMapClick::Move, false) == "Go there");
    CHECK(GetLiveWarningButton(LiveMapClick::Look, false) == "Look");
    CHECK(GetLiveWarningButton(LiveMapClick::Home, true) == "Back to base");
    CHECK(GetLiveWarningButton(LiveMapClick::Home, false) == "");
    CHECK(GetLiveWarningButton(LiveMapClick::None, false) == "");
  }
}

TEST_SUITE("Live base: the text of a warning")
{
  TEST_CASE("names the base when there is only one it can be")
  {
    CHECK(GetLiveWarningText("Station at risk", "Outpost", "Altair") == "Outpost in Altair is at risk");
    CHECK(GetLiveWarningText("Station at risk of capture", "Outpost", "Altair") == "Outpost in Altair is at risk of capture");
    CHECK(GetLiveWarningText("Station at risk", "", "Altair") == "Station at risk in Altair");
  }

  TEST_CASE("anything else keeps the game's words")
  {
    CHECK(GetLiveWarningText("Miner at risk", "Outpost", "Altair") == "Miner at risk in Altair");
    CHECK(GetLiveWarningText("Enemy bomber spotted", "", "Vega") == "Enemy bomber spotted in Vega");
  }
}

TEST_SUITE("Live base: launching from another base")
{
  typedef std::vector<int> Ids;

  TEST_CASE("how far the sectors are")
  {
    // 1 - 2 - 3 - 4, a shorter way 1 - 5 - 4, and 6 on its own
    const std::map<int, int> jumps = GetLiveJumps(1, { { 1, 2 }, { 3, 2 }, { 3, 4 }, { 1, 5 }, { 4, 5 }, { 6, 6 } });
    CHECK(jumps.at(1) == 0);
    CHECK(jumps.at(2) == 1);
    CHECK(jumps.at(3) == 2);
    CHECK(jumps.at(4) == 2);
    CHECK(jumps.at(5) == 1);
    CHECK(jumps.count(6) == 0);
    CHECK(GetLiveJumps(1, {}).size() == 1);
  }

  TEST_CASE("none, and never one that can't keep our ship")
  {
    LiveLaunchBases launch;
    CHECK(launch.Update({}).empty());
    CHECK(launch.Update({ { 10, 0, 1, false } }).empty());
    CHECK(launch.Update({ { 10, 13, 1, false }, { 11, 0, 4, true } }) == Ids({ 11 }));
  }

  TEST_CASE("those in danger come first, then the closest")
  {
    LiveLaunchBases launch;
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true }, { 12, 13, 5, true }, { 13, 0, 1, true } }) == Ids({ 12, 10 }));
    launch.Clear();
    CHECK(launch.Update({ { 10, 0, 3, true }, { 11, 0, 1, true }, { 12, 0, 2, true } }) == Ids({ 11, 12 }));
  }

  TEST_CASE("a button keeps its base when another one gets into danger")
  {
    LiveLaunchBases launch;
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true }, { 12, 0, 3, true } }) == Ids({ 10, 11 }));
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true }, { 12, 15, 3, true } }) == Ids({ 10, 11 }));
    launch.Clear(); // we moved
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true }, { 12, 15, 3, true } }) == Ids({ 12, 10 }));
  }

  TEST_CASE("only the button of a lost base changes")
  {
    LiveLaunchBases launch;
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true }, { 12, 0, 3, true } }) == Ids({ 10, 11 }));
    CHECK(launch.Update({ { 11, 0, 2, true }, { 12, 0, 3, true } }) == Ids({ 12, 11 }));
    CHECK(launch.Update({ { 11, 0, 2, false }, { 12, 0, 3, true } }) == Ids({ 12 }));
    CHECK(launch.Update({ { 11, 0, 2, true }, { 12, 0, 3, true } }) == Ids({ 12, 11 }));
  }

  TEST_CASE("with no other base left for it, the second moves up")
  {
    LiveLaunchBases launch;
    CHECK(launch.Update({ { 10, 0, 1, true }, { 11, 0, 2, true } }) == Ids({ 10, 11 }));
    CHECK(launch.Update({ { 11, 0, 2, true } }) == Ids({ 11 }));
  }

  TEST_CASE("how it is there")
  {
    CHECK(GetLiveBaseStateText("") == "Quiet");
    CHECK(GetLiveBaseStateText("Station at risk") == "At risk");
    CHECK(GetLiveBaseStateText("Station at risk of capture") == "At risk of capture");
    CHECK(GetLiveBaseStateText("Miner at risk") == "Miner at risk");
  }

  TEST_CASE("says that we didn't launch, when that is so")
  {
    CHECK(GetLiveNoLaunchText(LiveMove::Failed, true) == " You haven't launched.");
    CHECK(GetLiveNoLaunchText(LiveMove::LostShip, false) == " You haven't launched.");
    CHECK(GetLiveNoLaunchText(LiveMove::Arrived, false) == " Your parts changed, so you haven't launched.");
    CHECK(GetLiveNoLaunchText(LiveMove::Arrived, true) == "");
    CHECK(GetLiveNoLaunchText(LiveMove::Slow, false) == "");
  }

  TEST_CASE("launches only from the base we asked for and with the same ship and parts")
  {
    CHECK(MayLaunchAfterMove(LiveMove::Arrived, true));
    CHECK_FALSE(MayLaunchAfterMove(LiveMove::Arrived, false));
    for (LiveMove move : { LiveMove::None, LiveMove::Going, LiveMove::Slow, LiveMove::LostShip, LiveMove::Failed })
    {
      CHECK_FALSE(MayLaunchAfterMove(move, true));
      CHECK_FALSE(MayLaunchAfterMove(move, false));
    }
  }

  static void Wait(LiveLaunchGuard& guard, const Ids& ids, float seconds)
  {
    for (float t = 0.0f; t < seconds; t += 0.05f)
      guard.Update(ids, 0.05f);
  }

  TEST_CASE("a button works when it has had its base for a moment")
  {
    LiveLaunchGuard guard;
    CHECK(guard.GetStation(0) == -1);
    CHECK(guard.IsLaunchSure()); // the large one works from the start
    guard.Update({ 10, 11 }, 0.05f);
    CHECK(guard.GetStation(0) == -1);
    CHECK(guard.IsLaunchSure());
    Wait(guard, { 10, 11 }, 0.6f);
    CHECK(guard.GetStation(0) == 10);
    CHECK(guard.GetStation(1) == 11);
    CHECK(guard.GetStation(2) == -1);
  }

  TEST_CASE("a click on a button that just got another base does nothing, and the other one still works")
  {
    LiveLaunchGuard guard;
    Wait(guard, { 10, 11 }, 1.0f);
    guard.Update({ 12, 11 }, 0.05f);
    CHECK(guard.GetStation(0) == -1);
    CHECK(guard.GetStation(1) == 11);
    CHECK(guard.IsLaunchSure());
    Wait(guard, { 12, 11 }, 0.6f);
    CHECK(guard.GetStation(0) == 12);
  }

  TEST_CASE("when a button comes or goes, none of them works for a moment, because they all move. The large one only when it gets wider")
  {
    LiveLaunchGuard guard;
    Wait(guard, { 10, 11 }, 1.0f);
    guard.Update({ 10 }, 0.05f);
    CHECK(guard.GetStation(0) == -1);
    CHECK_FALSE(guard.IsLaunchSure());
    Wait(guard, { 10 }, 0.6f);
    CHECK(guard.GetStation(0) == 10);
    CHECK(guard.IsLaunchSure());
    guard.Update({ 10, 11 }, 0.05f);
    CHECK(guard.GetStation(0) == -1);
    CHECK(guard.IsLaunchSure()); // what is left of it was its own before
  }

  TEST_CASE("one long frame isn't enough")
  {
    LiveLaunchGuard guard;
    Wait(guard, { 10 }, 1.0f);
    guard.Update({ 12 }, 0.05f);
    guard.Update({ 12 }, 5.0f);
    CHECK(guard.GetStation(0) == -1);
  }

  TEST_CASE("the button in a warning works when it has been in its place for a moment")
  {
    const auto fnWait = [](LiveWarningGuard& guard, const char* sz, float seconds) {
      for (float t = 0.0f; t < seconds; t += 0.05f)
      {
        guard.Update(0.05f);
        guard.Show(sz);
      }
    };
    LiveWarningGuard guard;
    fnWait(guard, "", 5.0f);        // no warning for a long time
    guard.Show("Outpost in Altair is at risk\nGo there");
    CHECK_FALSE(guard.IsSure());    // that click was for what was there before
    fnWait(guard, "Outpost in Altair is at risk\nGo there", 0.4f);
    CHECK_FALSE(guard.IsSure());
    fnWait(guard, "Outpost in Altair is at risk\nGo there", 0.2f);
    CHECK(guard.IsSure());
    guard.Show("Outpost in Altair is at risk\nGo there\nLooking at Vega");   // that moves it
    CHECK_FALSE(guard.IsSure());
    guard.Update(5.0f);             // one long frame isn't enough
    CHECK_FALSE(guard.IsSure());
  }
}

// src/Inc/mapclick.h, which src/WinTrek/sectormappanel.cpp calls
TEST_SUITE("The live base's map: what the mouse finds")
{
  // Two sectors next to each other with their names under them, and one without room for its name
  static const std::vector<MapSectorSpot> c_spots = {
    { 1, 100, 100, 10, true, 70, 115, 130, 130 },
    { 2, 200, 100, 10, true, 140, 115, 260, 130 },
    { 3, 300, 300, 10, false, 0, 0, 0, 0 },
  };

  TEST_CASE("its ring, and a little room around it")
  {
    CHECK(FindMapSector(c_spots, 100, 100, 12) == 1);
    CHECK(FindMapSector(c_spots, 100, 78, 12) == 1);    // 12 over the ring
    CHECK(FindMapSector(c_spots, 100, 77, 12) == -1);
  }

  TEST_CASE("its name, also at the far end")
  {
    CHECK(FindMapSector(c_spots, 258, 120, 12) == 2);
    CHECK(FindMapSector(c_spots, 270, 120, 12) == 2);
    CHECK(FindMapSector(c_spots, 273, 120, 12) == -1);
    CHECK(FindMapSector(c_spots, 72, 125, 12) == 1);
  }

  TEST_CASE("between two names, the nearer one")
  {
    CHECK(FindMapSector(c_spots, 134, 120, 12) == 1);
    CHECK(FindMapSector(c_spots, 136, 120, 12) == 2);
    // as near to both names: the sector whose middle is nearer
    CHECK(FindMapSector(c_spots, 135, 120, 12) == 1);
  }

  TEST_CASE("a hidden name doesn't count, although its place is empty")
  {
    CHECK(FindMapSector(c_spots, 0, 0, 12) == -1);
    CHECK(FindMapSector(c_spots, 300, 320, 12) == 3);
  }

  TEST_CASE("nothing without sectors")
  {
    CHECK(FindMapSector({}, 0, 0, 12) == -1);
  }
}

TEST_SUITE("The large map: its first line")
{
  TEST_CASE("how many sectors the team has seen, and what a click does")
  {
    CHECK(GetLargeMapHint(1, 1) == "The only sector your team knows so far");
    CHECK(GetLargeMapHint(2, 2) == "The 2 sectors your team knows. Click one to keep its details below");
    CHECK(GetLargeMapHint(24, 24) == "The 24 sectors your team knows. Click one to keep its details below");
  }

  TEST_CASE("with sectors that the team doesn't know yet, how many it knows")
  {
    CHECK(GetLargeMapHint(9, 5) == "Your team knows 5 of the 9 sectors. Click one to keep its details below");
    CHECK(GetLargeMapHint(2, 1) == "Your team knows 1 of the 2 sectors. Click one to keep its details below");
  }
}

TEST_SUITE("The live base's map in the command view: its first line")
{
  static CommandMapFacts In(bool bInBase, const char* szPointed)
  {
    CommandMapFacts facts;
    facts.strShown = "Vega";
    facts.strPointed = szPointed;
    facts.bInBase = bInBase;
    return facts;
  }

  TEST_CASE("which sector shows, or where the ship is")
  {
    CHECK(GetCommandMapHint(In(true, "")) == "Currently viewing: Vega");
    CHECK(GetCommandMapHint(In(false, "")) == "Current location: Vega");
  }

  TEST_CASE("over another sector, what a click there does")
  {
    CHECK(GetCommandMapHint(In(true, "Altair")) == "Click to look at Altair");
    CHECK(GetCommandMapHint(In(false, "Altair")) == "Click to fly to Altair on autopilot");
  }

  TEST_CASE("while ripcording it chooses the goal, and in someone else's ship it only gives the order")
  {
    CommandMapFacts facts = In(false, "Altair");
    facts.bRipcording = true;
    CHECK(GetCommandMapHint(facts) == "Click to ripcord to Altair");
    facts.bRipcording = false;
    facts.bAboard = true;
    CHECK(GetCommandMapHint(facts) == "Click to make Altair your order");
  }

  TEST_CASE("once the click has given the order, that the ship flies there")
  {
    CommandMapFacts facts = In(false, "Altair");
    facts.bFlyingThere = true;
    CHECK(GetCommandMapHint(facts) == "Flying to Altair on autopilot");
    facts.strPointed = "";
    CHECK(GetCommandMapHint(facts) == "Current location: Vega");
  }
}

TEST_SUITE("The live base's map in flight: which sectors get a name first")
{
  typedef std::vector<int> Order;
  // 0 - 1 - 2 - 3, and 4 next to 1
  static const std::vector<std::pair<int, int>> c_links = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 4, 1 } };

  TEST_CASE("ours, its neighbours and then the others")
  {
    CHECK(GetMapNameOrder(5, c_links, 1, -1, false) == Order{ 1, 0, 2, 4, 3 });
    CHECK(GetMapNameOrder(5, c_links, 3, -1, false) == Order{ 3, 2, 0, 1, 4 });
  }

  TEST_CASE("without room for all, only ours, its neighbours and the one under the mouse")
  {
    CHECK(GetMapNameOrder(5, c_links, 3, -1, true) == Order{ 3, 2 });
    CHECK(GetMapNameOrder(5, c_links, 3, 0, true) == Order{ 3, 2, 0 });
    CHECK(GetMapNameOrder(5, c_links, 3, 2, true) == Order{ 3, 2 });
  }

  TEST_CASE("on the maps in base, where links don't count, ours and then the others")
  {
    CHECK(GetMapNameOrder(4, {}, 2, -1, false) == Order{ 2, 0, 1, 3 });
  }

  TEST_CASE("without a sector of our own no sector is a neighbour")
  {
    CHECK(GetMapNameOrder(3, c_links, -1, -1, true) == Order{});
    CHECK(GetMapNameOrder(3, c_links, -1, -1, false) == Order{ 0, 1, 2 });
  }
}

TEST_SUITE("Live base: the whole sector between the panels")
{
  static const float c_radius = 7500.0f, c_focus = 2.1445f;   // of the grid and of the game's camera

  // Where the edge of the sector shows, with the camera that PlaceLiveView in src/WinTrek/WinTrek.cpp makes of the fit. tilt is 0 for
  // straight down. The depth is how far it reaches into the chat, which is at the bottom left.
  static LiveViewSpace GetEdge(const LiveViewFit& fit, float width, float height, float tilt, const LiveViewSpace* pchat = nullptr, float* pdepth = nullptr)
  {
    const float unit = fit.distance / c_focus, s = std::sin(tilt), c = std::cos(tilt), above = unit * (fit.y + fit.lift);
    const float x = -unit * fit.x, y = -fit.distance * s - above * c, z = fit.distance * c - above * s;
    LiveViewSpace edge = { 1e6f, 1e6f, -1e6f, -1e6f };
    for (int i = 0; i < 720; ++i)
    {
      const float angle = i * 3.14159265f / 360.0f;
      const float dx = c_radius * std::cos(angle) - x, dy = c_radius * std::sin(angle) - y, dz = -z;
      const float deep = dy * s - dz * c;
      const float right = width / 2.0f * (1.0f + c_focus * dx / deep), down = height / 2.0f - width / 2.0f * c_focus * (dy * c + dz * s) / deep;
      edge = { std::min(edge.left, right), std::min(edge.top, down), std::max(edge.right, right), std::max(edge.bottom, down) };
      if (pchat && right < pchat->right && down > pchat->top)
        *pdepth = std::max(*pdepth, std::min(pchat->right - right, down - pchat->top));
    }
    return edge;
  }

  TEST_CASE("no panel covers it, in any window, slanted, from above and nearly from the side")
  {
    const float sizes[][2] = { { 2560, 1440 }, { 1920, 1080 }, { 1600, 1000 }, { 1280, 1024 }, { 1024, 768 }, { 3440, 1440 } };
    for (const auto& size : sizes)
    {
      const LiveViewSpace space = GetLiveViewSpace(size[0], size[1]);
      for (float tilt : { 0.0f, 0.7854f, 1.3f })
      {
        CAPTURE(size[0]);
        CAPTURE(tilt);
        const LiveViewSpace edge = GetEdge(FitLiveView(space, size[0], size[1], c_radius, std::cos(tilt), c_focus), size[0], size[1], tilt);
        const float little = size[0] * 0.004f;
        CHECK(edge.left >= space.left - little);
        CHECK(edge.top >= space.top - little);
        CHECK(edge.right <= space.right + little);
        CHECK(edge.bottom <= space.bottom + little);
        // and it is as large as that lets it be
        CHECK((edge.right - edge.left > (space.right - space.left) * 0.95f || edge.bottom - edge.top > (space.bottom - space.top) * 0.95f));
      }
    }
  }

  TEST_CASE("the space is between the order buttons, the map and what you brought home")
  {
    const LiveViewSpace space = GetLiveViewSpace(1366.0f, 768.0f);
    CHECK(space.left == doctest::Approx(16 + 287 + 12));
    CHECK(space.right == doctest::Approx(1366 - 16 - 344 - 12));
    CHECK(space.bottom == doctest::Approx(768 - 16 - 98 - 8 - 42 - 6));
  }

  TEST_CASE("the investments and the teams cover none of it either")
  {
    const float sizes[][2] = { { 2560, 1440 }, { 1920, 1080 }, { 1600, 1000 }, { 1280, 1024 }, { 1024, 768 }, { 3440, 1440 } };
    for (const auto& size : sizes)
    {
      const bool bNarrow = size[0] < size[1] * 1.5f;
      const float scale = std::min(size[0] / (bNarrow ? 1024.0f : 1366.0f), size[1] / 768.0f), margin = (bNarrow ? 14.0f : 16.0f) * scale;
      const float left = size[0] - margin - c_livePanelWidth * scale, bottom = margin + c_livePanelHeight * scale;   // of the panel
      const LiveViewSpace all = GetLiveViewSpace(size[0], size[1]), space = GetLiveViewSpace(size[0], size[1], 1.0f);
      CHECK(space.left == doctest::Approx(bNarrow ? margin + (316 + 12) * scale : all.left));     // beside the chat, or beside the map
      CHECK(space.bottom <= all.bottom);
      for (float tilt : { 0.0f, 0.7854f, 1.3f })
      {
        CAPTURE(size[0]);
        CAPTURE(tilt);
        const LiveViewSpace edge = GetEdge(FitLiveView(space, size[0], size[1], c_radius, std::cos(tilt), c_focus), size[0], size[1], tilt);
        const float little = size[0] * 0.004f;
        const float inexact = size[0] * 0.012f;     // the fit is, far from the middle of the window
        const bool bBesideOrUnder = edge.right <= left + little || edge.top >= bottom - little;
        CHECK(bBesideOrUnder);
        CHECK(edge.left >= space.left - inexact);
        CHECK(edge.bottom <= space.bottom + inexact);
      }
    }
  }

  // get_chat_top in livebase.lua: the chat ends under the order buttons and beside the oval that the sector is in without a panel
  static float GetChatTop(float width, float height, float chatRight)
  {
    const bool bNarrow = width < height * 1.5f;
    const float scale = std::min(width / (bNarrow ? 1024.0f : 1366.0f), height / 768.0f), margin = (bNarrow ? 14.0f : 16.0f) * scale;
    const LiveViewSpace space = GetLiveViewSpace(width, height);
    const float across = std::min(std::max((space.left + space.right - chatRight * 2.0f) / (space.right - space.left), 0.0f), 1.0f);
    const float oval = (space.top + space.bottom) / 2.0f + (space.bottom - space.top) / 2.0f * std::sqrt(1.0f - across * across);
    return std::max(margin + (27 + 28 + 64 + 4 + 8 + 326 - 6) * scale, oval);
  }

  TEST_CASE("a chat with as many lines as fit touches none of it, alone and beside the investments and the teams")
  {
    const float sizes[][2] = { { 2560, 1440 }, { 1920, 1080 }, { 1366, 768 }, { 1600, 1000 }, { 1500, 1000 }, { 1280, 1024 }, { 1024, 768 }, { 3440, 1440 } };
    for (const auto& size : sizes)
    {
      const bool bNarrow = size[0] < size[1] * 1.5f;
      const float scale = std::min(size[0] / (bNarrow ? 1024.0f : 1366.0f), size[1] / 768.0f);
      for (float chat : { 0.6f, 1.0f })     // the player's size for it
      {
        const float right = ((bNarrow ? 14.0f : 16.0f) + (bNarrow ? 316.0f : 388.0f) * chat) * scale;
        const LiveViewSpace box = { 0.0f, GetChatTop(size[0], size[1], right), right, size[1] };
        for (float panel : { 0.0f, 1.0f })
        {
          for (float tilt : { 0.0f, 0.3f, 0.7854f, 1.1f, 1.3f })
          {
            CAPTURE(size[0]);
            CAPTURE(size[1]);
            CAPTURE(chat);
            CAPTURE(panel);
            CAPTURE(tilt);
            float depth = 0.0f;
            GetEdge(FitLiveView(GetLiveViewSpace(size[0], size[1], panel), size[0], size[1], c_radius, std::cos(tilt), c_focus), size[0], size[1], tilt, &box, &depth);
            CHECK(depth < 2.0f * scale);
          }
        }
      }
    }
  }

  TEST_CASE("the sector makes room for the investments and the teams little by little, and comes back")
  {
    float share = 0.0f, right = GetLiveViewSpace(2560.0f, 1440.0f).right;
    int cFrames = 0;
    for (; share < 1.0f && cFrames < 1000; ++cFrames)
    {
      share = MoveLivePanelShare(share, true, 1.0f / 60.0f);
      const float now = GetLiveViewSpace(2560.0f, 1440.0f, share).right;
      CHECK(now <= right);
      CHECK(right - now < 60.0f);         // pixels in one frame
      right = now;
    }
    CHECK(cFrames == doctest::Approx(c_livePanelSeconds * 60.0f).epsilon(0.1));
    CHECK(MoveLivePanelShare(share, true, 1.0f) == 1.0f);
    CHECK(MoveLivePanelShare(share, false, c_livePanelSeconds / 2.0f) == doctest::Approx(0.5f));
    CHECK(MoveLivePanelShare(share, false, 10.0f) == 0.0f);
    CHECK(MoveLivePanelShare(0.5f, true, -1.0f) == 0.5f);   // the clock went back
    CHECK(GetLiveViewSpace(2560.0f, 1440.0f, 0.0f).right == GetLiveViewSpace(2560.0f, 1440.0f).right);
  }

  TEST_CASE("zooming in goes from the whole sector to the base")
  {
    CHECK(GetLiveViewShare(32000.0f, 32000.0f) == doctest::Approx(1.0f));
    CHECK(GetLiveViewShare(20000.0f, 32000.0f) == doctest::Approx(0.5f));
    CHECK(GetLiveViewShare(8000.0f, 32000.0f) == doctest::Approx(0.0f));
    CHECK(GetLiveViewShare(100.0f, 32000.0f) == 0.0f);
  }
}
