// Colors of new screens: which script a new screen gets its colors from, with the choice "Original" off and on.
// The rule is in src/Inc/uicolors.h and the client calls it for every script it loads (src/ui/UiEngine.cpp).
#include "uicolors.h"
#include "doctest/doctest.h"

TEST_SUITE("Colors of new screens")
{
  TEST_CASE("off: every script is the one that was asked for")
  {
    CHECK(GetScriptForColors(false, "global/colors.lua") == "global/colors.lua");
    CHECK(GetScriptForColors(false, "global/global.lua") == "global/global.lua");
    CHECK(GetScriptForColors(false, "global/colors_original.lua") == "global/colors_original.lua");
    CHECK(GetScriptForColors(false, "") == "");
  }

  TEST_CASE("on: only the script with the colors is another one")
  {
    CHECK(GetScriptForColors(true, "global/colors.lua") == "global/colors_original.lua");
    CHECK(GetScriptForColors(true, "global/colors_original.lua") == "global/colors_original.lua");
    CHECK(GetScriptForColors(true, "global/global.lua") == "global/global.lua");
    CHECK(GetScriptForColors(true, "menubase/hangar.lua") == "menubase/hangar.lua");
    CHECK(GetScriptForColors(true, "other/global/colors.lua") == "other/global/colors.lua");
    CHECK(GetScriptForColors(true, "") == "");
  }
}
