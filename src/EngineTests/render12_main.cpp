// The 64-bit DirectX 12 test program (tools\render12-tests-64bit.cmd). It has its own main because main.cpp needs the engine, which
// has no 64-bit version. As there: no window, and a crash ends the run with an error.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest/doctest.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

// Any window of this program that can be seen counts, whichever thread opened it
static BOOL CALLBACK CountVisibleWindow(HWND hwnd, LPARAM lParam)
{
  DWORD dwProcess = 0;
  GetWindowThreadProcessId(hwnd, &dwProcess);
  if (dwProcess == GetCurrentProcessId() && IsWindowVisible(hwnd))
    ++*(int*)lParam;
  return TRUE;
}

int main(int argc, char* argv[])
{
  // A crash must end the run with an error, never wait at a dialog
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

  const int result = doctest::Context(argc, argv).run();

  int cVisibleWindows = 0;
  EnumWindows(CountVisibleWindow, (LPARAM)&cVisibleWindows);
  if (cVisibleWindows != 0)
  {
    printf("The DirectX 12 tests must not open a window, but %d can be seen.\n", cVisibleWindows);
    return 1;
  }
  return result;
}
