# Engine tests

`EngineTests.exe` checks the engine (`src\engine`) and its base library (`src\zlib`), headless: no window, no graphics card, no
network. It is the engine's twin of `UnitTests.exe` (`src\UnitTests`), which checks the server's rules.

- **Build:** `msbuild VS2022\Allegiance.sln /t:EngineTests /p:Configuration=FZRetail "/p:Platform=Any CPU"`, set up as for the game
  (`VS2022\EngineTests.vcxproj`). It ends up in `objsv143\FZRetail\EngineTests\EngineTests.exe`.
- **Run:** start it from the top folder of the repository. It exits 0 only if every test passed. Some tests read pictures from the
  `Artwork` repository beside this one.

## Adding tests

Add a `*_tests.cpp` file here and to `VS2022\EngineTests.vcxproj`, with one `TEST_SUITE` per subject, named the way the report
should show it. Include engine headers by name (`<geometry.h>`) and `"doctest/doctest.h"`; doctest itself is shared with
`src\UnitTests`. Files are compiled with the Engine project's settings.

The engine has no Direct3D device here: `CD3DDevice9::Get()->Device()` is NULL. Code that decides something can be tested if it is a
function that takes plain values. Moving it into one is a game change, in a commit of its own.

The Direct3D and Steam libraries are loaded only if a test calls them. If a test leaves a window on the screen, the run fails.

`fakedevice9.h` is a pretend Direct3D device for code that is given one. It writes down every call it gets.

`enginedevice.h` gives the engine itself such a device. `meshcalls_tests.cpp` uses it to store and draw meshes and one-frame vertices,
and compares every call with `logs\meshcalls-*.txt`: the log of the same work by the code of commit e6279ed3, from before it moved into
`BackendDX9`. Only change those files if the calls are meant to change. The test leaves its own log beside the program, in
`logs\meshcalls-*-now.txt`, and `-logcompare` below shows where the two differ.

`texturecalls_tests.cpp` does the same for textures: making, filling, reading, shrinking and releasing them, the letters and an animated
button. Its logs, `logs\texturecalls*.txt`, are from the code of commit db89f797. Two things may differ from them: questions that change
nothing (such as `GetLevelDesc`), and the two times an animated button reads its own pictures back, which may be there or not.
`calllog.h` has what both tests share.

`texturecopy_tests.cpp` checks the copy in memory of a texture that will be read: always the same as the texture, and gone with it.

`targetcalls_tests.cpp` does it for drawing on a target, the drawing area, the cut-off, clears and fills, with smoothing off and on:
alone, and as the game draws a frame, down to a pane with a view of its own inside a cut-off inside a part of the screen. Its logs,
`logs\targetcalls*.txt`, are from the code of commit da4161b0, and nothing may differ. After each draw they have a line with all
settings. `clearmemory.h` makes it the same in every run: some of the engine's members are read before anything was put in them.

`screencalls_tests.cpp` does it for starting on every kind of card, changing the size and the settings, showing frames, a lost card,
brightness and the end. `fakedirect3d9.h` is the pretend Direct3D it starts with: while one exists, `Direct3DCreate9` returns it.
Without one, every test gets the real function. The logs, `logs\screencalls-*.txt`, are from the code of commit 00df3e1b.

`videosettings_tests.cpp` does it for what the game picks from a card's abilities before it starts. Its log, `logs\videosettings.txt`, is
from the code of commit f96a0b20.

`BackendFake` (`src\engine\BackendFake.h`) is a pretend renderer, for code that draws through `RenderBackend`.

## Reading a call log

The game's launch option `-d3dlog <file>` writes down every Direct3D call. `EngineTests.exe` reads such a file instead of testing:

- `EngineTests.exe -logsummary <log>` lists the combinations of settings that were drawn with, and how many there are by shape,
  formats and smoothing.
- `EngineTests.exe -logframes <log A> <log B>` compares what a frame drew: the last whole frame of A with each whole frame of B.
  Use this for two runs of a screen that stands still.
- `EngineTests.exe -logcompare <log A> <log B>` compares two logs line by line.

The comparisons return 0 for the same, 1 for different and 2 for a file that can't be opened.

The game's options:

- `-d3dlog <file>` logs the calls. Without it the game uses the real device directly.
- `-d3dpictures <start of file name>` saves the picture of a frame just before it is shown, as `<start><frame number>.bmp`.
- `-d3devery <frames>` is how often both do that: 60 without it, and 1 for every frame. The frames between are only logged as far
  as later ones need it. A log of every frame grows fast.

## DirectX 12 pictures

`render12_tests.cpp` draws small pictures with the DirectX 12 library (`src\render12`) on Microsoft's software graphics card, and
compares them with what they should be and with the saved ones in `pictures`. To save new ones, set `RENDER12_SAVE` to a folder and run
the tests; look at each before it replaces an old one. The same tests run in 64-bit with `tools\render12-tests-64bit.cmd`,
and only there with the DirectX 12 debug layer.

## Test pictures

`picture_tests.cpp` gives the same picture files to the picture loader (`src\engine\PictureLoader.h`, and `PictureTexture.h` for the
textures) and to D3DX, which the game used before, and compares what comes out. Only tests still use D3DX: these, and one in `devicelog_tests.cpp`. D3DX makes its textures with a Direct3D
device, so `d3dxpictures.cpp` makes one of the kind NULLREF: a part of `d3d9.dll` that keeps textures in memory and draws nothing,
with no window of ours and no graphics driver. If it can't be made, the tests fail.

The pictures are in `pictures\`, made by `pictures\make-pictures.py`, except the `render12_` ones. The build copies them beside the program.

To compare every picture in a folder of your own, which takes minutes:

    $env:HELIUM_PICTURES = 'D:\some\folder'
    objsv143\FZRetail\EngineTests\EngineTests.exe --no-skip --test-case="every picture in the folder*"

With the 956 pictures of `Artwork` in December 2026, 12 went over the limits, all of them shrunk to a few hundred pixels or less:
one step of 255 in 2% to 5% of the pixels, or two steps in the last, 1 x 1 small version. Unshrunk, all 956 were the same as with D3DX.

## Speed of the flying panels

`panelspeed_tests.cpp` times the panels of the Modern flying screen, and marks and names in space, with made-up values and without the game.
It is skipped unless `HELIUM_SPEED` is set, and is no pass or fail: it prints numbers. `memory` uses NULLREF, so that only our own processor
time counts; `card` uses the real graphics card with a window that is never shown, and also prints the card's time.

    $env:HELIUM_SPEED = 'card'          # or memory
    $env:HELIUM_SPEED_PROFILE = '1'     # also in which functions the time goes
    $env:HELIUM_SPEED_OUT = 'D:\some\folder'   # with card: pictures of the made-up flight, to compare before and after
    objsv143\FZRetail\EngineTests\EngineTests.exe -tc="speed of the flying panels"

It needs the `Artwork` folder beside the repository, or `HELIUM_ARTWORK`. Measure with nothing else running.
