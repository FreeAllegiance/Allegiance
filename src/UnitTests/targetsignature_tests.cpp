// The current signature of the target (14).
#include "targetsignature.h"
#include "doctest/doctest.h"
#include <limits>

TEST_SUITE("Target signature")
{
  const TargetSight inSight = { true, true, true, true, true };

  TEST_CASE("a target in sight shows its signature by default")
  {
    CHECK(c_bTargetSignature);
    CHECK(ShowsTargetSignature(inSight));
    CHECK(GetTargetSignature(inSight, 1.75f, 1) == "Signature 175%");
  }

  TEST_CASE("the percent accounts for the side factor and rounds halves up")
  {
    CHECK(GetTargetSignature(inSight, 2.2f, 2) == "Signature 110%");
    CHECK(GetTargetSignature(inSight, 0.125f, 1) == "Signature 13%");
  }

  TEST_CASE("a signature of zero still shows")
  {
    CHECK(GetTargetSignature(inSight, 0, 1) == "Signature 0%");
  }

  TEST_CASE("all five facts are needed to show the signature")
  {
    TargetSight sight = inSight;
    SUBCASE("no target") { sight.hasTarget = false; }
    SUBCASE("outside the scene") { sight.inScene = false; }
    SUBCASE("hidden") { sight.visible = false; }
    SUBCASE("we cannot see it") { sight.canSee = false; }
    SUBCASE("out of date") { sight.current = false; }

    CHECK_FALSE(ShowsTargetSignature(sight));
    CHECK(GetTargetSignature(sight, 1.75f, 1).empty());
  }

  TEST_CASE("losing sight clears the signature and regaining sight shows the new one")
  {
    TargetSight sight = inSight;
    CHECK(GetTargetSignature(sight, 1.75f, 1) == "Signature 175%");
    sight.current = false;
    CHECK(GetTargetSignature(sight, 1.75f, 1).empty());
    sight.current = true;
    CHECK(GetTargetSignature(sight, 0.5f, 1) == "Signature 50%");
  }

  TEST_CASE("bad signatures and side factors give no text")
  {
    CHECK(GetTargetSignature(inSight, 1.75f, 0).empty());
    CHECK(GetTargetSignature(inSight, 1.75f, -1).empty());
    CHECK(GetTargetSignature(inSight, -1, 1).empty());

    const float infinity = std::numeric_limits<float>::infinity();
    const float nonfinite[] = { infinity, -infinity, std::numeric_limits<float>::quiet_NaN() };
    for (float value : nonfinite) {
      CHECK(GetTargetSignature(inSight, value, 1).empty());
      CHECK(GetTargetSignature(inSight, 1.75f, value).empty());
    }
  }

  TEST_CASE("off hides the signature even with the target in sight")
  {
    CHECK_FALSE(ShowsTargetSignature(inSight, false));
    CHECK(GetTargetSignature(inSight, 1.75f, 1, false).empty());
  }
}
