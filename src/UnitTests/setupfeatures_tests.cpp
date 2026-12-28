// The Features tab and Game details in the waiting room.
#include "setupfeatures.h"
#include "doctest/doctest.h"

TEST_SUITE("Waiting room features")
{
  TEST_CASE("all nine names and descriptions follow Game setup")
  {
    const auto rows = GetSetupFeatures(0);
    REQUIRE(rows.size() == 9u);
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      const FeatureInfo& info = GetFeatureInfo(i);
      CHECK(rows[i].name == info.szName);
      CHECK(rows[i].text == info.szText);
    }
  }

  TEST_CASE("five rows in the first column and four in the second")
  {
    const auto rows = GetSetupFeatures(0);
    REQUIRE(rows.size() == 9u);
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      CHECK(rows[i].column == (i < 5 ? 0 : 1));
      CHECK(rows[i].row == (i < 5 ? i : i - 5));
    }
  }

  TEST_CASE("only research is indented and off by default")
  {
    const auto rows = GetSetupFeatures(0);
    REQUIRE(rows.size() == 9u);
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      CHECK(rows[i].indent == (i == 2));
      CHECK(rows[i].on == (i != 2));
    }
  }

  TEST_CASE("Classic shows all nine off")
  {
    const auto rows = GetSetupFeatures(507);
    REQUIRE(rows.size() == 9u);
    for (const auto& row : rows)
      CHECK_FALSE(row.on);
  }

  TEST_CASE("research only shows on while shadows are on")
  {
    const auto research = GetSetupFeatures(4);
    const auto noShadows = GetSetupFeatures(6);
    REQUIRE(research.size() == 9u);
    REQUIRE(noShadows.size() == 9u);
    CHECK(research[2].on);
    CHECK_FALSE(noShadows[1].on);
    CHECK_FALSE(noShadows[2].on);
  }

  TEST_CASE("bit 3 changes only target signature and bit 31 changes nothing")
  {
    const auto noSignature = GetSetupFeatures(8);
    const auto unknown = GetSetupFeatures(1u << 31);
    REQUIRE(noSignature.size() == 9u);
    REQUIRE(unknown.size() == 9u);
    for (int i = 0; i < 9; ++i)
    {
      CAPTURE(i);
      const bool on = IsFeatureOn(0, GetFeatureInfo(i).feature);
      CHECK(noSignature[i].on == (on && i != 3));
      CHECK(unknown[i].on == on);
    }
  }

  TEST_CASE("Game details list all nine settings in screen order")
  {
    std::string defaults, classic;
    for (int i = 0; i < 9; ++i)
    {
      const std::string name = GetFeatureInfo(i).szName;
      defaults += name + (i == 2 ? ": Off<p>" : ": On<p>");
      classic += name + ": Off<p>";
    }
    CHECK(SetupFeatureDetails(0) == defaults);
    CHECK(SetupFeatureDetails(507) == classic);
  }

  TEST_CASE("disabled leaves the tab and details empty")
  {
    for (unsigned int changed : { 0u, 507u })
    {
      CAPTURE(changed);
      CHECK(GetSetupFeatures(changed, false).empty());
      CHECK(SetupFeatureDetails(changed, false).empty());
    }
  }
}
