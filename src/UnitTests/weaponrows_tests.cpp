// Weapon rows: the texts on the right of the weapons panel, what shows there in each ready state, and when two lists have the same
// rows (R5-07). The rules are in src/Inc/weaponrows.h and the client calls them to read the ship (src/WinTrek/weaponrows.cpp).
#include "weaponrows.h"
#include "doctest/doctest.h"

#include <string>
#include <utility>
#include <vector>

namespace
{
  const char* GetContentName(WeaponRowContent content)
  {
    switch (content)
    {
      case WeaponRowContent::Nothing:     return "Nothing";
      case WeaponRowContent::Text:        return "Text";
      case WeaponRowContent::ArmingBar:   return "ArmingBar";
      case WeaponRowContent::MountingBar: return "MountingBar";
      default:                            return "?";
    }
  }

  // What shows in ready states 0 to 3, so a failed check shows all four
  std::string GetContents(WeaponRowKind kind)
  {
    std::string str;
    for (int readyState = 0; readyState <= 3; ++readyState)
      str += std::string(readyState > 0 ? ", " : "") + GetContentName(GetRowContent(kind, readyState));
    return str;
  }

  WeaponRow GetRow(const std::string& strKey, WeaponRowIcon icon, const std::string& strName, const std::string& strText)
  {
    WeaponRow row;
    row.strKey = strKey;
    row.icon = icon;
    row.strName = strName;
    row.strText = strText;
    return row;
  }

  std::vector<WeaponRow> GetShip()
  {
    return {
      GetRow("1", WeaponRowIcon::Weapon, "Gat Gun 1", GetWeaponText(660.0f, 5.0f, 10.0f)),
      GetRow("5", WeaponRowIcon::Missile, "Seeker 1", GetMissileText(3.0f, 1000.0f, 50.0f)),
      GetRow("6", WeaponRowIcon::Equipment, "Counter 1", GetCountText(8.0f))
    };
  }
}

TEST_SUITE("Weapon rows")
{
  // The text on the right

  TEST_CASE("a weapon shows range, damage and rate")
  {
    CHECK(GetWeaponText(660.0f, 5.0f, 10.0f) == "660m / 5 X 10");
  }

  TEST_CASE("a missile shows count, range and damage")
  {
    CHECK(GetMissileText(1.0f, 1000.0f, 50.0f) == "1 / 1000m / 50");
  }

  TEST_CASE("chaff and mines show the count")
  {
    CHECK(GetCountText(8.0f) == "8");
    CHECK(GetCountText(0.0f) == "0");
  }

  TEST_CASE("packs show the count with up to two digits, as the old panel does")
  {
    CHECK(GetPackCountText(1.0f) == "1");
    CHECK(GetPackCountText(12.0f) == "12");
    CHECK(GetPackCountText(0.5f) == "0.5");
    CHECK(GetPackCountText(1.52f) == "1.5");
  }

  TEST_CASE("a shield shows strength and recharge time")
  {
    CHECK(GetShieldText(248.0f, 0.0f) == "248 / 0 sec");
  }

  TEST_CASE("a cloak shows percent and time left")
  {
    CHECK(GetCloakText(64.0f, 17.0f) == "64% / 17 sec");
  }

  TEST_CASE("an afterburner shows speed and time left")
  {
    CHECK(GetAfterburnerText(154.0f, 13.0f) == "154mps / 13");
  }

  TEST_CASE("cash shows a dollar sign and the amount")
  {
    CHECK(GetCashText(300) == "$300");
  }

  TEST_CASE("a time left of -1 never runs out")
  {
    CHECK(GetCloakText(64.0f, -1.0f) == "64% / Inf. sec");
    CHECK(GetAfterburnerText(154.0f, -1.0f) == "154mps / Inf.");
  }

  TEST_CASE("a time left of 0 shows 0")
  {
    CHECK(GetCloakText(64.0f, 0.0f) == "64% / 0 sec");
    CHECK(GetAfterburnerText(154.0f, 0.0f) == "154mps / 0");
  }

  TEST_CASE("9.4 rounds to 9 and 9.5 to 10, in every text with whole numbers")
  {
    CHECK(GetRowNumber(9.4f) == "9");
    CHECK(GetRowNumber(9.5f) == "10");

    CHECK(GetWeaponText(9.4f, 9.5f, 9.4f) == "9m / 10 X 9");
    CHECK(GetWeaponText(9.5f, 9.4f, 9.5f) == "10m / 9 X 10");
    CHECK(GetMissileText(9.4f, 9.5f, 9.4f) == "9 / 10m / 9");
    CHECK(GetMissileText(9.5f, 9.4f, 9.5f) == "10 / 9m / 10");
    CHECK(GetCountText(9.4f) == "9");
    CHECK(GetCountText(9.5f) == "10");
    CHECK(GetShieldText(9.4f, 9.5f) == "9 / 10 sec");
    CHECK(GetShieldText(9.5f, 9.4f) == "10 / 9 sec");
    CHECK(GetCloakText(9.4f, 9.5f) == "9% / 10 sec");
    CHECK(GetCloakText(9.5f, 9.4f) == "10% / 9 sec");
    CHECK(GetAfterburnerText(9.4f, 9.5f) == "9mps / 10");
    CHECK(GetAfterburnerText(9.5f, 9.4f) == "10mps / 9");
  }

  // GetRowContent(kind, readyState): 0 in cargo, 1 mounting, 2 arming, 3 ready

  TEST_CASE("a weapon shows no arming bar")
  {
    CHECK(GetContents(WeaponRowKind::Weapon) == "Text, MountingBar, Nothing, Text");
  }

  TEST_CASE("a missile shows an arming bar")
  {
    CHECK(GetContents(WeaponRowKind::Missile) == "Text, MountingBar, ArmingBar, Text");
  }

  TEST_CASE("a cloak in cargo shows nothing")
  {
    CHECK(GetContents(WeaponRowKind::Cloak) == "Nothing, MountingBar, Nothing, Text");
  }

  TEST_CASE("a part with the default layout shows nothing when it is ready")
  {
    CHECK(GetContents(WeaponRowKind::Default) == "Text, MountingBar, Nothing, Nothing");
  }

  // HasSameRows(rows1, rows2)

  TEST_CASE("lists that differ only in a count are the same rows")
  {
    const std::vector<WeaponRow> before = GetShip();
    std::vector<WeaponRow> after = GetShip();
    CHECK(HasSameRows(before, after));

    after[1].strText = GetMissileText(2.0f, 1000.0f, 50.0f);
    REQUIRE(after[1].strText != before[1].strText);
    CHECK(HasSameRows(before, after));
    CHECK(HasSameRows(after, before));
  }

  TEST_CASE("lists with another name are not the same rows")
  {
    const std::vector<WeaponRow> before = GetShip();
    for (size_t i = 0; i < before.size(); ++i)
    {
      CAPTURE(i);
      std::vector<WeaponRow> after = GetShip();
      after[i].strName = "Gat Gun 2";
      CHECK_FALSE(HasSameRows(before, after));
      CHECK_FALSE(HasSameRows(after, before));
    }
  }

  TEST_CASE("lists in another order are not the same rows")
  {
    const std::vector<WeaponRow> before = GetShip();
    std::vector<WeaponRow> after = GetShip();
    std::swap(after[1], after[2]);
    CHECK_FALSE(HasSameRows(before, after));
    CHECK_FALSE(HasSameRows(after, before));
  }

  TEST_CASE("a list with a row more is not the same rows")
  {
    const std::vector<WeaponRow> before = GetShip();
    std::vector<WeaponRow> after = GetShip();
    after.push_back(GetRow("", WeaponRowIcon::Cargo, "Cash", GetCashText(300)));
    CHECK_FALSE(HasSameRows(before, after));
    CHECK_FALSE(HasSameRows(after, before));
  }
}
