// Helium Run engine tests: a console program that calls the engine's and the base library's own code.
// It runs headless: no window, no graphics card, no network. Any doctest option works, e.g. EngineTests.exe -ts="Matrix*".
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest/doctest.h"

#include <DeviceLogReport.h>

#include <windows.h>
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <fstream>
#include <string>
#include <vector>

// Any window of this program that can be seen counts, whichever thread opened it
static BOOL CALLBACK CountVisibleWindow(HWND hwnd, LPARAM lParam)
{
  DWORD dwProcess = 0;
  GetWindowThreadProcessId(hwnd, &dwProcess);
  if (dwProcess == GetCurrentProcessId() && IsWindowVisible(hwnd))
    ++*(int*)lParam;
  return TRUE;
}

// Reads logs of the game's launch option -d3dlog instead of testing: see README.md. Returns -1 if that wasn't asked for.
static int ReadDeviceLogs(int argc, wchar_t* argv[])
{
  const std::wstring option = argc > 1 ? argv[1] : L"";
  const bool summary = option == L"-logsummary", compare = option == L"-logcompare", frames = option == L"-logframes";
  if (!summary && !compare && !frames)
    return -1;
  if (argc != (summary ? 3 : 4))
  {
    printf("Use -logsummary <log>, -logcompare <log> <log> or -logframes <log> <log>.\n");
    return 2;
  }
  std::ifstream a(argv[2], std::ios::binary), b;
  if (!summary)
    b.open(argv[3], std::ios::binary);
  if (!a || !b)
  {
    printf("A log can't be opened.\n");
    return 2;
  }
  if (summary)
  {
    printf("%s", SummarizeDeviceLog(a).c_str());
    return 0;
  }
  const DeviceLogComparison result = compare ? CompareDeviceLogs(a, b) : CompareDeviceLogFrames(a, b);
  printf("%s", result.strReport.c_str());
  return result.bSame ? 0 : 1;
}

int wmain(int argc, wchar_t* argv[])
{
  // A crash must end the run with an error, never wait at a dialog
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

  const int read = ReadDeviceLogs(argc, argv);
  if (read != -1)
    return read;

  std::vector<std::string> args;
  for (int i = 0; i < argc; i++)
  {
    const int cb = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, NULL, 0, NULL, NULL);
    std::string arg(cb > 0 ? cb - 1 : 0, '\0');
    if (cb > 1)
      WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, &arg[0], cb, NULL, NULL);
    args.push_back(arg);
  }
  std::vector<const char*> argp;
  for (const std::string& arg : args)
    argp.push_back(arg.c_str());

  doctest::Context context((int)argp.size(), argp.data());
  const int result = context.run();

  int cVisibleWindows = 0;
  EnumWindows(CountVisibleWindow, (LPARAM)&cVisibleWindows);
  if (cVisibleWindows != 0)
  {
    printf("The engine tests must not open a window, but %d can be seen.\n", cVisibleWindows);
    return 1;
  }
  return result;
}
