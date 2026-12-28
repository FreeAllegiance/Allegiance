// Helium Run unit tests: the program starts here, not at the server's main, which is linked in but never called.
// It runs headless: no window, no server, no network. Any doctest option works, e.g. UnitTests.exe -ts="Pilot upgrades*".
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest/doctest.h"

#include <windows.h>
#include <crtdbg.h>
#include <stdlib.h>
#include <string>
#include <vector>

int wmain(int argc, wchar_t* argv[])
{
  // A crash must end the run with an error, never wait at a dialog
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

  // The server code under test reads this. Each test that needs it sets it itself.
  SetEnvironmentVariableA("HELIUM_LOCAL_SERVER", NULL);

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
  return context.run();
}
