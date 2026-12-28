// Money in messages and on the new screens. The rule is in src/Inc/moneytext.h.
#include "moneytext.h"
#include "doctest/doctest.h"

TEST_SUITE("Money text")
{
  TEST_CASE("a comma after every three digits, from the right")
  {
    CHECK(GetMoneyText(0) == "$0");
    CHECK(GetMoneyText(999) == "$999");
    CHECK(GetMoneyText(1000) == "$1,000");
    CHECK(GetMoneyText(20000) == "$20,000");
    CHECK(GetMoneyText(123456) == "$123,456");
    CHECK(GetMoneyText(1000000) == "$1,000,000");
  }

  TEST_CASE("the minus comes before the dollar sign, and never a comma right after it")
  {
    CHECK(GetMoneyText(-5) == "-$5");
    CHECK(GetMoneyText(-100) == "-$100");
    CHECK(GetMoneyText(-1000) == "-$1,000");
    CHECK(GetMoneyText(-2147483648LL) == "-$2,147,483,648");
  }
}
