# Unit tests

`UnitTests.exe` checks game rules in C++, headless: no window, no server, no lobby, no network. It finishes in seconds.

- **Build:** after the game, `msbuild VS2022\Allegiance.sln /t:UnitTests /p:Configuration=FZRetail "/p:Platform=Any CPU"`. It ends up in
  `objsv143\FZRetail\UnitTests\UnitTests.exe`.
- **Run:** start it. It exits 0 only if every test passed. It takes doctest's options, such as `--test-suite="Pilot upgrades"`.

Some comments in the code name scripts in a `tools` folder, which play whole matches on a private server. They aren't in this
repository.

## How it works

The tests call the game's own code, not a copy. The exe is linked with every object file that the Server project compiled for
AllSrv.exe, and with the libraries the server uses, so a test runs exactly what ships. The server's `main` is linked in but never
called: the exe starts at `wmain` in `main.cpp`.

Source files that use server types include `..\FedSrv\pch.h` and are compiled as the Server project compiles FedSrv. A file that
uses an Igc class itself (such as `CshipIGC`) is compiled as the Igc project compiles Igc; see the per-file settings in the project.

## Adding tests

Add a `*_tests.cpp` file to the project, with one `TEST_SUITE` per rule, named the way the report should show it. Test only code
that runs without a live match: a function or class that needs a running server, a connection or Steam can't be built here. In
that case the smallest game-code change that would make it testable (usually moving the rule into a free function that takes
plain values) is a change of its own, in a separate commit.

## doctest

The framework is [doctest](https://github.com/doctest/doctest) 2.4.11, one header, vendored in `doctest\` with its MIT license
(`doctest\LICENSE.txt`). Nothing is downloaded at build time.
