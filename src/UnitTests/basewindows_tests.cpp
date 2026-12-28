#include "basewindows.h"
#include "doctest/doctest.h"

TEST_SUITE("Large panels in base")
{
  TEST_CASE("Teams can open large over the live sector by default")
  {
    CHECK(c_bBaseWindows);
    CHECK(LargeBaseWindow(true, false, false, true, true, false, false) == BaseWindow::Teams);
  }

  TEST_CASE("large Teams shows only Teams")
  {
    CHECK(BaseWindowShown(BaseWindow::Teams, true));
    CHECK_FALSE(BaseWindowShown(BaseWindow::Teams, false));
  }

  TEST_CASE("Investments can open large over the live sector")
  {
    CHECK(LargeBaseWindow(true, false, false, false, false, true, true) == BaseWindow::Investments);
  }

  TEST_CASE("large Investments shows only Investments")
  {
    CHECK(BaseWindowShown(BaseWindow::Investments, false));
    CHECK_FALSE(BaseWindowShown(BaseWindow::Investments, true));
  }

  TEST_CASE("when both are open, Teams comes first even when small")
  {
    CHECK(LargeBaseWindow(true, false, false, true, true, true, true) == BaseWindow::Teams);
    CHECK(LargeBaseWindow(true, false, false, true, true, true, false) == BaseWindow::Teams);
    CHECK(LargeBaseWindow(true, false, false, true, false, true, true) == BaseWindow::None);
  }

  TEST_CASE("a closed panel cannot open large and two small panels stay small")
  {
    CHECK(LargeBaseWindow(true, false, false, false, true, false, false) == BaseWindow::None);
    CHECK(LargeBaseWindow(true, false, false, false, false, false, true) == BaseWindow::None);
    CHECK(LargeBaseWindow(true, false, false, true, false, true, false) == BaseWindow::None);
  }

  TEST_CASE("Setup, Teleport and a hangar without the live sector block both large panels")
  {
    CHECK(LargeBaseWindow(true, true, false, true, true, true, true) == BaseWindow::None);
    CHECK(LargeBaseWindow(true, false, true, true, true, true, true) == BaseWindow::None);
    CHECK(LargeBaseWindow(false, false, false, true, true, true, true) == BaseWindow::None);
  }

  TEST_CASE("with the switch off neither panel opens large")
  {
    CHECK(LargeBaseWindow(true, false, false, true, true, false, false, false) == BaseWindow::None);
    CHECK(LargeBaseWindow(true, false, false, false, false, true, true, false) == BaseWindow::None);
    CHECK_FALSE(BaseWindowShown(BaseWindow::None, true));
    CHECK_FALSE(BaseWindowShown(BaseWindow::None, false));
  }
}
