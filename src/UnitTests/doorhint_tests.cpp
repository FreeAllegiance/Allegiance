#include "doorhint.h"
#include "doctest/doctest.h"

TEST_SUITE("Which aleph the chosen exit faces")
{
  TEST_CASE("the hint uses the number on the button")
  {
    CHECK(GetDoorHint(1, 3, { { 1.0f, "Wasp" } }) == "Exit 2 faces the aleph to Wasp");
  }

  TEST_CASE("the aleph closest to the launch direction wins")
  {
    CHECK(GetDoorHint(0, 2, { { 0.90f, "Wasp" }, { 0.98f, "Vega" } }) == "Exit 1 faces the aleph to Vega");
  }

  TEST_CASE("the first aleph wins a tie")
  {
    CHECK(GetDoorHint(5, 6, { { 0.95f, "Wasp" }, { 0.95f, "Vega" } }) == "Exit 6 faces the aleph to Wasp");
    CHECK(GetDoorHint(5, 6, { { 0.95f, "Vega" }, { 0.95f, "Wasp" } }) == "Exit 6 faces the aleph to Vega");
  }

  TEST_CASE("an aleph can be exactly 30 degrees away but no farther")
  {
    CHECK(GetDoorHint(0, 2, { { c_doorFacing, "Wasp" } }) == "Exit 1 faces the aleph to Wasp");
    CHECK(GetDoorHint(0, 2, { { 0.8660f, "Wasp" } }).empty());
    CHECK(GetDoorHint(0, 2, { { -1.0f, "Wasp" } }).empty());
  }

  TEST_CASE("only alephs with a sector name count")
  {
    CHECK(GetDoorHint(0, 2, { { 1.0f, "" }, { 0.90f, "Wasp" } }) == "Exit 1 faces the aleph to Wasp");
    CHECK(GetDoorHint(0, 2, { { 1.0f, "" }, { 0.90f, "" } }).empty());
    CHECK(GetDoorHint(0, 2, {}).empty());
  }

  TEST_CASE("there is no hint for a missing exit or a base with no choice")
  {
    CHECK(GetDoorHint(-1, 3, { { 1.0f, "Wasp" } }).empty());
    CHECK(GetDoorHint(3, 3, { { 1.0f, "Wasp" } }).empty());
    CHECK(GetDoorHint(0, 0, { { 1.0f, "Wasp" } }).empty());
    CHECK(GetDoorHint(0, 1, { { 1.0f, "Wasp" } }).empty());
  }

  TEST_CASE("the hint can be switched off")
  {
    CHECK(GetDoorHint(1, 3, { { 1.0f, "Wasp" } }, false).empty());
  }
}
