#include "hudcard.h"
#include "doctest/doctest.h"

TEST_SUITE("HUD part card")
{
  TEST_CASE("the card opens to the right at the top of the part")
  {
    const CardBox card = PlaceHudCard({ 18, 120, 300, 360 }, 1920, 1080);
    CHECK(card.x == doctest::Approx(338));
    CHECK(card.y == doctest::Approx(120));
    CHECK(card.width == doctest::Approx(400));
    CHECK(card.height == doctest::Approx(520));
  }

  TEST_CASE("near the bottom right the card opens to the left and moves up")
  {
    const CardBox card = PlaceHudCard({ 1600, 900, 300, 100 }, 1920, 1080);
    CHECK(card.x == doctest::Approx(1180));
    CHECK(card.y == doctest::Approx(560));
    CHECK(card.width == doctest::Approx(400));
    CHECK(card.height == doctest::Approx(520));
  }

  TEST_CASE("when neither side fits and the gaps are equal the right wins")
  {
    const CardBox card = PlaceHudCard({ 300, 20, 1320, 100 }, 1920, 1080);
    CHECK(card.x == doctest::Approx(1520));
    CHECK(card.y == doctest::Approx(20));
  }

  TEST_CASE("at half size the card and the gap shrink by half")
  {
    const CardBox card = PlaceHudCard({ 9, 60, 150, 180 }, 960, 540);
    CHECK(card.x == doctest::Approx(169));
    CHECK(card.y == doctest::Approx(60));
    CHECK(card.width == doctest::Approx(200));
    CHECK(card.height == doctest::Approx(260));
  }

  TEST_CASE("the smaller scale sets both lengths and the gap")
  {
    const CardBox narrow = PlaceHudCard({ 9, 60, 150, 180 }, 960, 1080);
    const CardBox wide = PlaceHudCard({ 9, 60, 150, 180 }, 1920, 540);
    CHECK(narrow.x == doctest::Approx(169));
    CHECK(narrow.width == doctest::Approx(200));
    CHECK(narrow.height == doctest::Approx(260));
    CHECK(wide.x == doctest::Approx(169));
    CHECK(wide.width == doctest::Approx(200));
    CHECK(wide.height == doctest::Approx(260));
  }

  TEST_CASE("a screen with no size gives four zeros")
  {
    const CardBox card = PlaceHudCard({ 18, 120, 300, 360 }, 0, 0);
    CHECK(card.x == doctest::Approx(0));
    CHECK(card.y == doctest::Approx(0));
    CHECK(card.width == doctest::Approx(0));
    CHECK(card.height == doctest::Approx(0));
  }

  TEST_CASE("other buttons give the normal size")
  {
    CHECK(CardSizePercent(0) == 75);
    CHECK(CardSizePercent(1) == 100);
    CHECK(CardSizePercent(2) == 125);
    CHECK(CardSizePercent(-1) == 100);
    CHECK(CardSizePercent(3) == 100);
  }

  TEST_CASE("only an exact size picks a button")
  {
    CHECK(CardSizeButton(75) == 0);
    CHECK(CardSizeButton(100) == 1);
    CHECK(CardSizeButton(125) == 2);
    CHECK(CardSizeButton(74) == -1);
    CHECK(CardSizeButton(99) == -1);
    CHECK(CardSizeButton(126) == -1);
  }

  TEST_CASE("only a shown current idle part can open the card")
  {
    CHECK(c_bPartCard);
    CHECK(CanOpenHudCard(true, false, false, false));
    CHECK_FALSE(CanOpenHudCard(false, false, false, false));
    CHECK_FALSE(CanOpenHudCard(true, true, false, false));
    CHECK_FALSE(CanOpenHudCard(true, false, true, false));
    CHECK_FALSE(CanOpenHudCard(true, false, false, true));
    CHECK_FALSE(CanOpenHudCard(true, false, false, false, false));
  }
}
