// Who is an administrator of a server: the Steam ID on a line of admins.txt (ReadAdminLine in src/FedSrv/serverrules.h).
#include "../FedSrv/pch.h"
#include "../FedSrv/serverrules.h"
#include "doctest/doctest.h"

TEST_SUITE("Administrators")
{
  TEST_CASE("an ID, alone or with a name after it")
  {
    const uint64_t steamID = 76561197960265729ull;
    CHECK(ReadAdminLine("76561197960265729") == steamID);
    CHECK(ReadAdminLine("76561197960265729\n") == steamID);
    CHECK(ReadAdminLine("  76561197960265729 Example\r\n") == steamID);
    CHECK(ReadAdminLine("76561197960265729; Example") == steamID);
    CHECK(ReadAdminLine("\xEF\xBB\xBF" "76561197960265729\n") == steamID);
  }

  TEST_CASE("anything else names nobody")
  {
    CHECK(ReadAdminLine("") == 0);
    CHECK(ReadAdminLine("\n") == 0);
    CHECK(ReadAdminLine("; 76561197960265729") == 0);
    CHECK(ReadAdminLine("Example 76561197960265729") == 0);
    CHECK(ReadAdminLine("0") == 0);
    CHECK(ReadAdminLine("7656119796026572") == 0);
    CHECK(ReadAdminLine("765611979602657290") == 0);
    CHECK(ReadAdminLine("76561197960265729x") == 0);
    CHECK(ReadAdminLine("99999999999999999") == 0);
    CHECK(ReadAdminLine("-6561197960265729") == 0);
    CHECK(ReadAdminLine("103582791460031578") == 0); // a Steam group
  }
}
