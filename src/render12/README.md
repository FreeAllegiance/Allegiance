# The DirectX 12 renderer

A library of its own: it includes nothing from the game, and **the game doesn't link it yet**. For now it draws only offscreen, on
WARP, Microsoft's software graphics card. It never lists, opens or uses a real card, and never opens a window.

| File | What it is |
|---|---|
| `Render12.h` | All a user of the library sees: make a texture or a target, clear, draw, read a picture back |
| `Render12.cpp` | The DirectX 12 behind it |
| `Memory.h`, `Memory.cpp` | Where textures and buffers get their memory: shared blocks, handed out by AMD's allocator, or with `Options::plainMemory` straight from Windows. Only `Memory.cpp` knows which |
| `D3D12MemoryAllocator/` | AMD's D3D12 Memory Allocator, unmodified |
| `shaders/flat.hlsl` | The shaders, for shapes already flattened to screen positions |

## Build and test

- **32-bit:** the library is built with `EngineTests.exe`, which runs its tests as the suite "DirectX 12".
- **64-bit:** build `VS2022\Render12Tests.vcxproj` for x64 and run `Render12Tests.exe`. It doesn't need the game's build. The engine has no 64-bit version, so this program holds only the DirectX 12 tests.

The projects are `VS2022\Render12.vcxproj`, for both, and `VS2022\Render12Tests.vcxproj`, for 64-bit only. The second isn't in
`Allegiance.sln`, whose 64-bit settings are the game's.

## Shaders

The build compiles them with Microsoft's DXC into headers that `Render12.cpp` includes, so no shader is ever compiled on a player's
PC. To add one, write its function in a `.hlsl` file and add a `ShaderVariant` line to `Render12.vcxproj`. A mistake in a shader, or a
warning, stops the build.

## Letters

DirectX 9 has a pixel's middle at a whole number, DirectX 12 at .5. Everything but letters is moved half a pixel to make up for it
(`Placement::Shifted`). Letters must stay on whole pixels, or 4x edge smoothing changes them, so their **texture** is moved back half a
texel instead (`Placement::WholePixels`). With neither, the game's sharp letters are drawn from the wrong texels.

## Packages

Both are pinned in `VS2022\packages.config` and come from nuget.org.

| Package | License | Shipped? |
|---|---|---|
| `Microsoft.Direct3D.DXC` 1.10.2611.19 | LLVM license; one header, unused here, is MIT | No. Only the compiled shaders would be |
| `Microsoft.Direct3D.WARP` 1.0.23 | Microsoft's own terms. They allow shipping `d3d10warp.dll` only, if players agree to terms that protect Microsoft | No, only the tests use it |

Microsoft wants its `d3d10warp.dll` in a folder below the program's, not beside it, and loaded by its full path. If Windows'
Developer Mode is off it must also be newer than the one in Windows. If it doesn't load, the tests fail; they never fall back to
Windows' own.

## AMD's D3D12 Memory Allocator

Version 3.3.1, from https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator at commit
`effc7adce42a12b4fec956826baaff19d7e26b19`: `D3D12MemAlloc.cpp`, `D3D12MemAlloc.h` and its MIT license, `LICENSE.txt`. Don't edit them;
the folder's `.gitattributes` keeps them byte for byte. To check, `git hash-object --no-filters` gives
`b2426b51fd1f48af153bb65698388747619689d2`, `52532c704380472dff3a5aec2b55c64a8b1e38bc` and
`3d5a69a6f5695507ecc9c412c783ca60572bf878`. Once the game links this library, its license text must ship with the game.

## The debug layer

Microsoft's checker of DirectX 12 use runs in every drawing test **in 64-bit**, with its deeper check of what the shaders touch, and
any warning or error fails. It comes with Windows' optional Graphics Tools. Without them one test fails, saying so.

**In 32-bit it is off**, and the test report says so in the suite's name. Windows' own 32-bit debug layer (`d3d12SDKLayers.dll`
10.0.26100.1, seen December 22, 2026) crashes as soon as any texture is created, even in a bare program without this library. So after
changing anything here, run the 64-bit tests too: the 32-bit ones alone don't look for DirectX 12 mistakes. To try the
32-bit one again after a Windows update, change `c_debugLayer` in `src\EngineTests\render12_tests.cpp`.
