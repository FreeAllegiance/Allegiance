// The training pointers of the Modern flying screen (R5-11B): their words, where the line and the words go, and which style a training mission has.
// The rules are in src/Inc/trainingpointers.h and src/Inc/hudstyles.h, and the client draws the pointers (src/WinTrek/indicator.cpp).
#include "hudstyles.h"
#include "trainingpointers.h"
#include "doctest/doctest.h"

#include <cmath>

TEST_SUITE("Training pointers") {
  TEST_CASE("The words are Classic's, in the case of the picture") {
    CHECK(GetPointerWords("THROTTLE GAUGE") == "Throttle gauge");
    CHECK(GetPointerWords("SPEED (meters per second)") == "Speed (meters per second)");
    CHECK(GetPointerWords("RETICULE") == "Reticule");
    CHECK(GetPointerWords("") == "");
  }

  TEST_CASE("Keys and HUD keep their capitals") {
    CHECK(GetPointerWords("TARGET HUD") == "Target HUD");
    CHECK(GetPointerWords("PUSH Q AND E TO ROLL LEFT AND RIGHT") == "Push Q and E to roll left and right");
    CHECK(GetPointerWords("PUSH R TO RELOAD") == "Push R to reload");
    CHECK(GetPointerWords("PRESS 6 OR MOUSE BUTTON 5 TO TARGET CENTER") == "Press 6 or mouse button 5 to target center");
  }

  TEST_CASE("The words come after the line, on the side that it goes to") {
    const PointerLayout right = GetPointerLayout({ 500, 400, 520, 380 }, 100, 23, 1024, 768, 1.0f);
    CHECK(right.xBox == 549.0f);
    CHECK(right.xEnd == right.xBox);
    CHECK(std::fabs(right.yBox + 11.5f - 380.0f) <= 0.5f);

    const PointerLayout left = GetPointerLayout({ 500, 400, 480, 420 }, 100, 23, 1024, 768, 1.0f);
    CHECK(left.xBox == 351.0f);
    CHECK(left.xEnd == left.xBox + 100.0f);
    CHECK(std::fabs(left.yBox + 11.5f - 420.0f) <= 0.5f);
  }

  TEST_CASE("The words stay in the window, and the line doesn't turn back") {
    for (const float x : { 0.0f, 30.0f, 512.0f, 1000.0f, 1024.0f }) {
      for (const float y : { 0.0f, 20.0f, 760.0f }) {
        for (const float side : { -1.0f, 1.0f }) {
          const PointerPlace place{ x, y, x + side * 20.0f, y + 20.0f };
          const PointerLayout layout = GetPointerLayout(place, 230, 40, 1024, 768, 1.0f);
          CHECK(layout.xBox >= 0.0f);
          CHECK(layout.xBox + 230.0f <= 1024.0f);
          CHECK(layout.yBox >= 0.0f);
          CHECK(layout.yBox + 40.0f <= 768.0f);
          CHECK(side * (layout.xEnd - place.xBend) >= 0.0f);
        }
      }
    }
  }

  TEST_CASE("The marks in the middle get a dot beside them, and a line up to the left") {
    for (const auto& size : { std::make_pair(1024.0f, 768.0f), std::make_pair(1366.0f, 768.0f), std::make_pair(2560.0f, 1440.0f) }) {
      const float x = size.first / 2.0f, y = size.second / 2.0f;
      const PointerPlace motion = GetPointerAtMiddle(9.5f, size.first, size.second);
      const PointerPlace reticule = GetPointerAtMiddle(19.7f, size.first, size.second);
      CHECK(std::hypot(motion.x - x, motion.y - y) > 9.5f * GetAimScale(size.first, size.second));
      CHECK(std::hypot(reticule.x - x, reticule.y - y) > 19.7f * GetAimScale(size.first, size.second));
      for (const PointerPlace& place : { motion, reticule }) {
        CHECK(place.xBend < place.x);
        CHECK(place.yBend < place.y);
        CHECK(place.yBend > 0.0f);
      }
    }
  }

  TEST_CASE("The design is for 1024 by 768, as in the scripts") {
    CHECK(GetPointerScale(1024, 768) == doctest::Approx(1.0f));
    CHECK(GetPointerScale(1366, 768) == doctest::Approx(1.0f));
    CHECK(GetPointerScale(2560, 1440) == doctest::Approx(1.874f).epsilon(0.001));
  }

  TEST_CASE("An instruction stays where Classic has it, unless a panel is there") {
    CHECK(GetInstructionTop(nullptr, 40, 768) == 556.0f);
    const PointerPlace free{ 512, 490, 512, 640 };
    CHECK(GetInstructionTop(&free, 40, 768) == 556.0f);
    const PointerPlace highTips{ 512, 490, 512, 580 };
    CHECK(GetInstructionTop(&highTips, 40, 768) == 540.0f);
    const PointerPlace lowGauges{ 1280, 1026, 1280, 1115 };
    CHECK(GetInstructionTop(&lowGauges, 68, 1440) == 1026.0f);
    const PointerPlace noRoom{ 512, 600, 512, 610 };
    CHECK(GetInstructionTop(&noRoom, 40, 768) == 600.0f);     // under the gauges first
  }

  TEST_CASE("A training mission keeps Modern, and has Classic for every other style") {
    CHECK(GetTrainingHudStyle(hudModern) == hudModern);
    for (int style = hudClassic; style < hudModern; ++style)
      CHECK(GetTrainingHudStyle(style) == hudClassic);
    CHECK(GetTrainingHudStyle(7) == hudClassic);
  }
}
