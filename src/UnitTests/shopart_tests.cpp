#include "shopart.h"
#include "doctest/doctest.h"

static void CheckNoShopArt(const ShopArt& art)
{
  CHECK(art.key.empty());
  CHECK(art.width == 0);
  CHECK(art.height == 0);
  CHECK(art.gap == 0);
}

TEST_SUITE("Shop pictures")
{
  TEST_CASE("a hull choice leaves room for the picture and a gap")
  {
    const ShopArt art = GetShopArt("FIG05", true, true);
    CHECK(art.key == "ifig05bmp");
    CHECK(art.width == 48);
    CHECK(art.height == 18);
    CHECK(art.gap == 4);
  }

  TEST_CASE("a part choice takes the same 52 units")
  {
    const ShopArt art = GetShopArt("ACS01", false, true);
    CHECK(art.key == "lacs01bmp");
    CHECK(art.width == 48);
    CHECK(art.height == 18);
    CHECK(art.gap == 4);
    CHECK(art.width + art.gap == 52);
  }

  TEST_CASE("a part in a slot keeps punctuation and uses the slot's box")
  {
    const ShopArt art = GetShopArt("A_B-9", false, false);
    CHECK(art.key == "la_b-9bmp");
    CHECK(art.width == 0);
    CHECK(art.height == 0);
    CHECK(art.gap == 0);
  }

  TEST_CASE("hull details use their own box")
  {
    const ShopArt art = GetShopArt("fig05", true, false);
    CHECK(art.key == "ifig05bmp");
    CHECK(art.width == 0);
    CHECK(art.height == 0);
    CHECK(art.gap == 0);
  }

  TEST_CASE("an empty model takes no room even in a list")
  {
    CheckNoShopArt(GetShopArt("", true, true));
    CheckNoShopArt(GetShopArt("", false, true));
  }

  TEST_CASE("turning pictures off leaves no space for hulls or parts")
  {
    CheckNoShopArt(GetShopArt("FIG05", true, true, false));
    CheckNoShopArt(GetShopArt("ACS01", false, true, false));
  }

  TEST_CASE("pictures are on by default")
  {
    CHECK(c_bShopArt);
    CHECK(GetShopArt("FIG05", true, true).width == 48);
  }
}
