# Every place that calls Direct3D 9

`RenderBackend.h` is the doorway between the game and the graphics card. This table matches each place that calls Direct3D 9 to the
entry that takes its place, and says with which piece of work it moves behind the doorway.

After moving or adding a call, change
the table with the code. Line numbers are for finding the place and get out of date; only how many there are is checked.

**A place** is a call of a Direct3D 9 object, of D3DX, or of one of the engine's classes in front of them (`CD3DDevice9`,
`CVRAMManager`, `CVBIBManager`, `CVertexGenerator`).

**Not in the table:**
- `LoggingDevice9.cpp`, the stand-in of `-d3dlog`. It passes every call on, so it has one of each. It stays between BackendDX9 and
  Direct3D.
- Tests, and `src/render12`.
- The intro movie (`ddstream.cpp`, `ddvideo.cpp`): DirectDraw, not Direct3D 9. The new movie player replaces it.

**Moves with:**

| | |
|---|---|
| 5 | **Done.** Work item 5: the picture loader took D3DX's place, so nothing below moves with it. What puts its pictures into textures moved with 8 |
| 7 | **Done.** Work item 7: meshes and one-frame vertices are in `BackendDX9.cpp`. `CVBIBManager` passes on what its callers ask, until they move |
| 8 | **Done.** Work item 8: textures are in `BackendDX9.cpp`. `CVRAMManager` passes on what its callers ask, until they move |
| 9 | **Done.** Work item 9: targets, the drawing area, the cut-off, clears and fills are in `BackendDX9.cpp`. `CVRAMManager` passes on what its callers ask, until they move. `ReadTarget` comes with the recorder |
| ships | Drawing meshes, with the settings and lighting for it |
| shapes | Shapes the processor makes: decals, lines, points, flat pictures in the 3D view |
| text | Letters |
| interface | Buttons and old screens |
| outside | Code outside the engine |
| recorder | Saved pictures and the frame recorder |
| screen | **Done.** DX-09B, DX-09B2 and DX-09B3: starting, sizes, frames, brightness, a lost card and what a card can do are in `BackendDX9Screen.cpp`, with `DeviceModesDX9.cpp` as a part of it. The game asks for them with `GetScreen` in `GameScreen.h`, which also tells what was chosen. `CD3DDevice9` passes on what code outside the engine asks, until that moves |

**Entry:** "none" means that the game needs no such call: it keeps its own settings (`ScreenSettings`), for example. "Inside the
backend" means that only the backend needs to know.

## Behind the doorway one day

### `src/engine/BackendDX9.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::IsHardwareVP` | 32, 124, 254 | inside the backend | 7 |
| `Release` | 43, 45 | `Stop` | 7 |
| `Release` | 55 | `Resize` | 7 |
| `CreateVertexBuffer` | 127 | `CreateVertices` | 7 |
| `CreateIndexBuffer` | 129 | `CreateIndices` | 7 |
| `Lock` | 147, 147 | `CreateVertices`, `CreateIndices` | 7 |
| `Unlock` | 154 | `CreateVertices` | 7 |
| `Unlock` | 156 | `CreateIndices` | 7 |
| `CD3DDevice9::SetStreamSource` | 197 | `DrawMesh` | 7 |
| `CD3DDevice9::SetIndices` | 198 | `DrawMesh` | 7 |
| `CreateVertexBuffer` | 236 | `CreateFrameSpace` | 7 |
| `CreateVertexBuffer` | 256 | `OpenFrameVertices` | 7 |
| `Lock` | 267 | `OpenFrameVertices` | 7 |
| `Unlock` | 277 | `CloseFrameVertices` | 7 |
| `CD3DDevice9::SetStreamSource` | 283 | `DrawFrameVertices` | 7 |
| `GetLevelDesc` | 399 | `GetTextureInfo` | 8 |
| `CreateTexture` | 462, 467, 884 | `CreateTexture` | 8 |
| `GetLevelDesc` | 474, 520 | `CreateTexture` | 8 |
| `CD3DDevice9::GetMipFilter` | 482 | `CreateTexture` | 8 |
| `SetAutoGenFilterType` | 482 | `CreateTexture` | 8 |
| `CreateTexture` | 552 | `CreateTarget` | 8 |
| `Release` | 569 | `Resize` | 8 |
| `Release` | 589 | `ReleaseTexture` | 8 |
| `LockRect` | 616 | `OpenTexture` | 8 |
| `UnlockRect` | 638 | `CloseTexture` | 8 |
| `GenerateMipSubLevels` | 640 | `CloseTexture` | 8 |
| `GetSurfaceLevel` | 678, 704, 706 | `OpenTexture` | 8 |
| `LockRect` | 692 | `OpenTexture` | 8 |
| `UnlockRect` | 698 | `CloseTexture` | 8 |
| `Release` | 714, 716 | `CloseTexture` | 8 |
| `GetRenderTarget` | 734 | `PushTarget` | 9 |
| `CD3DDevice9::IsAntiAliased` | 739 | `PushTarget` | 9 |
| `CD3DDevice9::SetRTDepthStencil` | 740 | `PushTarget` | 9 |
| `GetSurfaceLevel` | 746 | `PushTarget` | 9 |
| `SetRenderTarget` | 747, 754 | `PushTarget` | 9 |
| `Release` | 748, 756 | `PushTarget` | 9 |
| `CD3DDevice9::SetViewport` | 760 | `PushTarget` | 9 |
| `CD3DDevice9::Clear` | 764 | `PushTarget` | 9 |
| `SetRenderTarget` | 778 | `PopTarget` | 9 |
| `GetDesc` | 782 | `PopTarget` | 9 |
| `CD3DDevice9::SetViewport` | 784 | `PopTarget` | 9 |
| `Release` | 786 | `PopTarget` | 9 |
| `CD3DDevice9::IsAntiAliased` | 788 | `PopTarget` | 9 |
| `CD3DDevice9::SetBackBufferDepthStencil` | 789 | `PopTarget` | 9 |
| `CD3DDevice9::SetViewport` | 811 | `SetDrawingArea` | 9 |
| `CD3DDevice9::GetViewport` | 817 | `GetState` | 9 |
| `CD3DDevice9::SetScissorRect` | 832 | `SetCutOff` | 9 |
| `CD3DDevice9::SetRenderState` | 834 | `SetCutOff` | 9 |
| `CD3DDevice9::Clear` | 843 | `Clear` | 9 |
| `GetSurfaceLevel` | 855 | `FillTarget` | 9 |
| `CD3DDevice9::ColorFill` | 856 | `FillTarget` | 9 |
| `Release` | 863 | `FillTarget` | 9 |
| `GetDeviceCaps` | 927, 964 | inside the backend | 8 |
| `GetSurfaceLevel` | 943 | `CreateTexture` | 8 |
| `Release` | 946, 950, 976 | `CreateTexture` | 8 |
| `LockRect` | 974, 997, 1016 | `CreateTexture`, `OpenTexture` | 8 |
| `UnlockRect` | 981, 1003, 1026 | `CreateTexture`, `CloseTexture` | 8 |
| `GetDesc` | 990, 1009, 1011 | `GetTextureInfo` | 8 |

### `src/engine/BackendDX9Screen.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `Direct3DCreate9` | 111 | `CanSmooth` | screen |
| `CheckDeviceMultiSampleType` | 114 | `CanSmooth` | screen |
| `Release` | 116 | `CanSmooth` | screen |
| `RegisterSoftwareDevice` | 31 | `Start` | screen |
| `CheckDeviceType` | 46 | `Start` | screen |
| `CheckDeviceFormat` | 64, 342 | `Start` | screen |
| `CheckDeviceFormat` | 643 | `HasTextureFormat` | screen |
| `CD3DDevice9::GetDeviceSetupString` | 649 | `GetCardName` | screen |
| `Direct3DCreate9` | 187 | `Start` | screen |
| `GetAdapterIdentifier` | 259, 326 | `Start` | screen |
| `CreateDevice` | 276, 284, 291, 298, 387, 391 | `Start` | screen |
| `GetDeviceCaps` | 324 | `Start` | screen |
| `GetAvailableTextureMem` | 356 | `Start` | screen |
| `GetDepthStencilSurface` | 436 | `Start`, `Resize` | screen |
| `CreateDepthStencilSurface` | 443 | `Start`, `Resize` | screen |
| `CVBIBManager::Shutdown` | 466 | `Stop` | screen |
| `CVRAMManager::Shutdown` | 467 | `Stop` | screen |
| `Release` | 470, 474, 478, 481 | `Stop` | screen |
| `SetFVF` | 491 | `Stop`, `Resize` | screen |
| `SetIndices` | 492 | `Stop`, `Resize` | screen |
| `SetStreamSource` | 493 | `Stop`, `Resize` | screen |
| `SetPixelShader` | 494 | `Stop`, `Resize` | screen |
| `SetVertexDeclaration` | 495 | `Stop`, `Resize` | screen |
| `SetVertexShader` | 496 | `Stop`, `Resize` | screen |
| `EvictManagedResources` | 497 | `Stop`, `Resize` | screen |
| `CVRAMManager::EvictDefaultPoolResources` | 561 | `Resize` | screen |
| `CVBIBManager::EvictDefaultPoolResources` | 562 | `Resize` | screen |
| `Release` | 567, 571 | `Resize` | screen |
| `CVRAMManager::SetEnableMipMapGeneration` | 594 | `Resize` | screen |
| `Reset` | 600 | `Resize` | screen |
| `TestCooperativeLevel` | 625 | `GetCardState` | screen |
| `SetGammaRamp` | 631 | `SetBrightness` | screen |
| `BeginScene` | 677 | `BeginFrame` | screen |
| `GetAvailableTextureMem` | 681 | inside the backend | screen |
| `EndScene` | 692 | `EndFrame` | screen |
| `CD3DDevice9::SaveFramePicture` | 701 | `ShowFrame` | screen |
| `Present` | 702 | `ShowFrame` | screen |
| `Clear` | 707 | `Clear` | screen |

### `src/engine/D3DDevice9.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `SetDepthStencilSurface` | 340 | `PopTarget` | 9 |
| `SetDepthStencilSurface` | 354 | `PushTarget` | 9 |
| `SetRenderState` | 434 | `Start`, `Resize` | ships |
| `SetTextureStageState` | 560 | `Start`, `Resize` | ships |
| `SetSamplerState` | 594 | `Start`, `Resize` | ships |
| `SetRenderState` | 698 | `SetSetting` | ships |
| `SetTextureStageState` | 737 | `SetSetting` | ships |
| `SetSamplerState` | 778 | `SetSetting` | ships |
| `SetTransform` | 817, 822, 827 | `SetMatrix` | ships |
| `SetMaterial` | 885 | `SetLighting` | ships |
| `SetLight` | 917 | `SetLighting` | ships |
| `LightEnable` | 953 | `SetLighting` | ships |
| `SetFVF` | 995 | `DrawMesh`, `DrawFrameVertices`, `DrawNow` | ships |
| `SetTexture` | 1028 | `SetTexture` | 8 |
| `GetTexture` | 1041 | `GetState` | text |
| `SetViewport` | 1054 | `SetDrawingArea` | 9 |
| `SetScissorRect` | 1062 | `SetCutOff` | 9 |
| `GetViewport` | 1075 | `GetState` | 9 |
| `SetIndices` | 1088 | `DrawMesh` | ships |
| `GetIndices` | 1101 | none: nobody uses it | ships |
| `SetStreamSource` | 1114 | `DrawMesh`, `DrawFrameVertices` | ships |
| `GetStreamSource` | 1127 | none: nobody uses it | ships |
| `DrawPrimitive` | 1170 | `DrawFrameVertices` | shapes |
| `DrawIndexedPrimitive` | 1194 | `DrawMesh` | ships |
| `DrawIndexedPrimitiveUP` | 1221 | `DrawNow` | shapes |
| `DrawPrimitiveUP` | 1245 | `DrawNow` | shapes |
| `ColorFill` | 1259 | `FillTarget` | 9 |
| `Clear` | 1273 | `Clear` | 9 |

### `src/engine/D3DDevice9.h`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `GetBackBuffer` | 346 | `ReadTarget` | recorder |

### `src/engine/DeviceModesDX9.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `Direct3DCreate9` | 130 | `GetChoices` | screen |
| `RegisterSoftwareDevice` | 146, 148 | `GetChoices` | screen |
| `GetAdapterCount` | 160 | `GetChoices` | screen |
| `Release` | 195 | `GetChoices` | screen |
| `GetAdapterIdentifier` | 695 | `GetChoices` | screen |
| `GetAdapterDisplayMode` | 696 | `GetChoices` | screen |
| `GetAdapterMonitor` | 703 | `GetChoices` | screen |
| `GetDeviceCaps` | 715, 718, 721 | `GetChoices` | screen |
| `GetAdapterModeCount` | 729 | `GetChoices` | screen |
| `EnumAdapterModes` | 736 | `GetChoices` | screen |
| `CheckDeviceType` | 752, 762, 769, 790, 799 | `GetChoices` | screen |
| `CheckDeviceFormat` | 817, 826 | `GetChoices` | screen |
| `CheckDepthStencilMatch` | 835, 845, 854 | `GetChoices` | screen |
| `CheckDeviceMultiSampleType` | 871, 878 | `GetChoices` | screen |

### `src/engine/FrameCapture.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `GetBackBuffer` | 18 | `ReadTarget` | recorder |
| `GetDesc` | 21 | `ReadTarget` | recorder |
| `CreateRenderTarget` | 25 | `ReadTarget` | recorder |
| `StretchRect` | 29 | `ReadTarget` | recorder |
| `CreateOffscreenPlainSurface` | 33 | `ReadTarget` | recorder |
| `GetRenderTargetData` | 37 | `ReadTarget` | recorder |
| `LockRect` | 41 | `ReadTarget` | recorder |
| `UnlockRect` | 64 | `ReadTarget` | recorder |

### `src/engine/GameScreen.cpp`

What the game chose, read from where `CD3DDevice9` keeps it for the older code. A second renderer needs a place of its own for it.

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::GetDeviceSetupParams` | 15, 40, 52, 70, 95, 108, 116 | none: `GameScreen` | outside |
| `CD3DDevice9::GetCurrentMode` | 16 | none: `GameScreen` | outside |
| `CD3DDevice9::GetCurrentResolution` | 18 | none: `GameScreen` | outside |
| `CD3DDevice9::IsDeviceValid` | 22 | none: `GameScreen` | outside |
| `CD3DDevice9::IsInScene` | 23 | none: `GameScreen` | outside |
| `CD3DDevice9::IsWindowed` | 24 | none: `GameScreen` | outside |
| `CD3DDevice9::GetMaxTextureSize` | 29 | none: `GameScreen` | outside |

### `src/engine/VertexGenerator.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVBIBManager::AllocateDynamicVertexBuffer` | 64 | `CreateFrameSpace` | interface |
| `CVRAMManager::GetOriginalDimensions` | 95 | `GetTextureInfo` | 8 |
| `CVBIBManager::LockDynamicVertexBuffer` | 97, 187 | `OpenFrameVertices` | interface |
| `CVBIBManager::UnlockDynamicVertexBuffer` | 155, 228 | `CloseFrameVertices` | interface |
| `CVBIBManager::SetVertexStream` | 159, 232 | `DrawFrameVertices` | interface |

### `src/engine/VRAMManager.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::GetDevCaps` | 117, 141 | inside the backend | 8 |
| `SetTexture` | 321, 325 | `SetTexture` | 8 |
| `CD3DDevice9::GetDevFlags` | 484 | inside the backend | 8 |

## The engine in front of it

### `src/engine/button.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::GetOriginalDimensions` | 61 | `GetTextureInfo` | 8 |
| `CVRAMManager::SetTexture` | 313 | `SetTexture` | interface |
| `CVertexGenerator::GetPredefinedDynamicBuffer` | 329 | `DrawFrameVertices` | interface |
| `CVBIBManager::LockDynamicVertexBuffer` | 330 | `OpenFrameVertices` | interface |
| `CVBIBManager::UnlockDynamicVertexBuffer` | 351 | `CloseFrameVertices` | interface |
| `CVBIBManager::SetVertexStream` | 352 | `DrawFrameVertices` | interface |
| `CD3DDevice9::SetRenderState` | 353 | `SetSetting` | interface |
| `CD3DDevice9::SetFVF` | 354 | `DrawFrameVertices` | interface |
| `CD3DDevice9::DrawPrimitive` | 355 | `DrawFrameVertices` | interface |

### `src/engine/context.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::SetRenderState` | 363, 364, 365, 366, 367, 368, 1014, 1018, 1131 | `SetSetting` | ships |
| `CVRAMManager::SetTexture` | 716, 935 | `SetTexture` | shapes |
| `CD3DDevice9::SetSamplerState` | 739, 740, 741 | `SetSetting` | shapes |
| `CD3DDevice9::SetRenderState` | 743, 954 | `SetSetting` | shapes |
| `CVertexGenerator::GetPredefinedDynamicBuffer` | 838 | `DrawFrameVertices` | ships |
| `CVBIBManager::LockDynamicVertexBuffer` | 840 | `OpenFrameVertices` | ships |
| `CVBIBManager::UnlockDynamicVertexBuffer` | 904 | `CloseFrameVertices` | ships |
| `CVRAMManager::SetTexture` | 990 | `SetTexture` | ships |
| `CD3DDevice9::GetMagFilter` | 991 | none: `ScreenSettings` | ships |
| `CD3DDevice9::SetSamplerState` | 991, 992, 993 | `SetSetting` | ships |
| `CD3DDevice9::GetMinFilter` | 992 | none: `ScreenSettings` | ships |
| `CD3DDevice9::GetMipFilter` | 993 | none: `ScreenSettings` | ships |
| `CD3DDevice9::IsAntiAliased` | 994, 1129 | none: `ScreenSettings` | ships |

### `src/engine/device3d.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::SetTransform` | 530, 553, 576, 2673 | `SetMatrix` | ships |
| `CD3DDevice9::SetRenderState` | 664, 679, 680, 683, 703, 729, 730, 754, 775, 776, 778, 818, 879, 880, 904 | `SetLighting` | ships |
| `CD3DDevice9::SetMaterial` | 687, 731, 777, 881 | `SetLighting` | ships |
| `CD3DDevice9::SetLight` | 700, 751, 814, 815, 901 | `SetLighting` | ships |
| `CD3DDevice9::LightEnable` | 701, 702, 752, 753, 816, 817, 902, 903 | `SetLighting` | ships |
| `CVBIBManager::SetVertexAndIndexStreams` | 2669 | `DrawMesh` | ships |
| `CD3DDevice9::SetFVF` | 2671 | `DrawMesh` | ships |
| `CD3DDevice9::DrawIndexedPrimitive` | 2676 | `DrawMesh` | ships |
| `CD3DDevice9::SetRenderState` | 2697 | `SetSetting` | shapes |
| `CVBIBManager::SetVertexStream` | 2699 | `DrawFrameVertices` | shapes |
| `CD3DDevice9::SetFVF` | 2701 | `DrawFrameVertices` | shapes |
| `CD3DDevice9::DrawPrimitive` | 2703 | `DrawFrameVertices` | shapes |

### `src/engine/engine.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::SetEnableMipMapGeneration` | 948 | `Resize` | 8 |

### `src/engine/enginewindow.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::Initialise` | 252 | `Start` | 8 |
| `CVBIBManager::Initialise` | 255 | `Start` | 7 |
| `CVertexGenerator::Initialise` | 259 | `CreateFrameSpace` | 7 |
| `CD3DDevice9::SetRenderState` | 1016, 1029 | `SetSetting` | interface |

### `src/engine/font.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::LockTexture` | 131 | `OpenTexture` | 8 |
| `CVRAMManager::UnlockTexture` | 218 | `CloseTexture` | 8 |
| `CD3DDevice9::SetSamplerState` | 503, 504, 690, 691 | `SetSetting` | text |
| `CD3DDevice9::SetRenderState` | 506, 511, 513, 514, 666, 667, 693, 694, 696, 832 | `SetSetting` | text |
| `CD3DDevice9::GetRenderState` | 509 | `GetState` | text |
| `CVertexGenerator::GetPredefinedDynamicBuffer` | 532, 712 | `DrawFrameVertices` | text |
| `CVBIBManager::LockDynamicVertexBuffer` | 535, 715 | `OpenFrameVertices` | text |
| `CVBIBManager::UnlockDynamicVertexBuffer` | 647, 821 | `CloseFrameVertices` | text |
| `CD3DDevice9::GetTexture` | 651 | `GetState` | text |
| `CVRAMManager::SetTexture` | 653, 824 | `SetTexture` | text |
| `CVBIBManager::SetVertexStream` | 654, 825 | `DrawFrameVertices` | text |
| `CD3DDevice9::SetFVF` | 655, 826 | `DrawFrameVertices` | text |
| `CD3DDevice9::DrawPrimitive` | 656, 827 | `DrawFrameVertices` | text |
| `CD3DDevice9::SetTexture` | 661 | `SetTexture` | text |
| `Release` | 663 | `GetState` | text |

### `src/engine/frameimage.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::LockTextureToRead` | 54 | `OpenTexture`, to read | 8 |
| `CVRAMManager::LockTexture` | 128 | `OpenTexture` | 8 |
| `CVRAMManager::UnlockTexture` | 62, 164 | `CloseTexture` | 8 |

### `src/engine/geometry.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVBIBManager::AddVerticesToBuffer` | 201, 220 | `CreateVertices` | ships |
| `CVBIBManager::AddIndicesToBuffer` | 207, 226, 247, 266, 287, 306 | `CreateIndices` | ships |
| `CVBIBManager::AddLegacyVerticesToBuffer` | 241, 260 | `CreateVertices` | ships |
| `CVBIBManager::AddLegacyLitVerticesToBuffer` | 281, 300 | `CreateVertices` | ships |

### `src/engine/RasterD3D9.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::SetRenderState` | 75, 248, 259, 279, 280, 281, 288, 289, 290, 297, 298, 299, 305, 306, 307, 317, 318, 319, 332, 336, 340, 344, 356, 360, 364, 383, 388 | `SetSetting` | ships |
| `CVRAMManager::SetTexture` | 131, 230, 234 | `SetTexture` | shapes |
| `CD3DDevice9::SetTextureStageState` | 277, 278, 285, 286, 287, 294, 295, 296, 303, 304, 322, 323, 324 | `SetSetting` | ships |
| `CD3DDevice9::SetSamplerState` | 395, 396, 400, 401 | `SetSetting` | ships |
| `CD3DDevice9::SetFVF` | 470, 485, 500, 509, 522, 535, 548, 564, 578 | `DrawNow` | shapes |
| `CD3DDevice9::DrawIndexedPrimitiveUP` | 471, 486, 510, 523, 549, 565 | `DrawNow` | shapes |
| `CD3DDevice9::DrawPrimitiveUP` | 501, 536, 579 | `DrawNow` | shapes |

### `src/engine/shrinkbatch.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `Release` | 95 | as `HoldTexture` | 8 |
| `CVRAMManager::FillTexture` | 92 | `OpenTexture` | 8 |
| `CVRAMManager::GetTextureDesc` | 134 | `GetTextureInfo` | 8 |
| `CVRAMManager::HoldTexture` | 185 | none: a released texture is left out | 8 |
| `AddRef` | 142 | as `HoldTexture` | 8 |

### `src/engine/surface.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::AllocateHandle` | 118, 154, 311 | `CreateTexture` | 8 |
| `CVRAMManager::CreateTexture` | 124 | `CreateTexture` | 8 |
| `CVRAMManager::GetTextureFormat` | 134, 164, 320, 507 | `GetTextureInfo` | 8 |
| `CVRAMManager::CreateRenderTarget` | 160 | `CreateTarget` | 8 |
| `CD3DDevice9::GetCurrentMode` | 197 | none: `ScreenSettings` | 8 |
| `CVRAMManager::CreateTextureFromFile` | 312 | `CreateTexture` | 8 |
| `CD3DDevice9::GetDevFlags` | 377 | inside the backend | 8 |
| `CVRAMManager::LockTexture` | 384, 404, 432, 916, 1243 | `OpenTexture` | 8 |
| `CVRAMManager::LockTextureToRead` | 925 | `OpenTexture`, to read | 8 |
| `CVRAMManager::UnlockTexture` | 390, 418, 490, 1014, 1015, 1284 | `CloseTexture` | 8 |
| `CVRAMManager::ResizeTexture` | 510 | `CreateTexture`, `OpenTexture` | 8 |
| `CVRAMManager::ReleaseHandle` | 516, 523, 587, 633 | `ReleaseTexture` | 8 |
| `CD3DDevice9::GetDeviceSetupParams` | 541 | none: `ScreenSettings` | 8 |
| `CD3DDevice9::IsInScene` | 856, 1221 | none: the game knows | interface |
| `CVertexGenerator::GenerateUITexturedVertices` | 867 | `OpenFrameVertices` | interface |
| `CD3DDevice9::SetRenderState` | 872, 1164, 1228 | `SetSetting` | interface |
| `CVRAMManager::SetTexture` | 873, 1170, 1227 | `SetTexture` | interface |
| `CD3DDevice9::SetFVF` | 874, 1229 | `DrawFrameVertices` | interface |
| `CD3DDevice9::DrawPrimitive` | 875, 1230 | `DrawFrameVertices` | interface |
| `CVertexGenerator::GetPredefinedDynamicBuffer` | 878, 1233 | `DrawFrameVertices` | interface |
| `CVRAMManager::GetOriginalDimensions` | 1114 | `GetTextureInfo` | 8 |
| `CVRAMManager::GetActualDimensions` | 1115 | `GetTextureInfo` | 8 |
| `CD3DDevice9::SetFVF` | 1166 | `DrawNow` | interface |
| `CD3DDevice9::SetStreamSource` | 1168 | `DrawNow` | interface |
| `CD3DDevice9::DrawPrimitiveUP` | 1172 | `DrawNow` | interface |
| `CVRAMManager::FillRenderTarget` | 1217 | `FillTarget` | 9 |
| `CVertexGenerator::GenerateFillVerticesD3DColor` | 1225 | `OpenFrameVertices` | interface |

### `src/engine/toppane.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CVRAMManager::PushRenderTarget` | 149 | `PushTarget` | 9 |
| `CVRAMManager::PopRenderTarget` | 173 | `PopTarget` | 9 |

## Outside the engine

### `src/mdlc/mdlc.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::UpdateCurrentMode` | 285 | none: `ScreenSettings` | outside |
| `CD3DDevice9::Initialise` | 288 | `Start` | outside |
| `CD3DDevice9::CreateD3D9` | 289 | `Start` | outside |
| `CD3DDevice9::CreateDevice` | 290 | `Start` | outside |
| `CVRAMManager::Initialise` | 293 | `Start` | outside |
| `CVBIBManager::Initialise` | 294 | `Start` | outside |
| `CVertexGenerator::Initialise` | 295 | `CreateFrameSpace` | outside |

### `src/mdledit/mdledit.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::GetDeviceSetupParams` | 532, 533, 535, 537 | none: `ScreenSettings` | outside |
| `CD3DDevice9::GetCurrentMode` | 534, 536 | none: `ScreenSettings` | outside |
| `CD3DDevice9::UpdateCurrentMode` | 1672 | none: `ScreenSettings` | outside |

### `src/WinTrek/localtest.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::SavePicture` | 2521 | `ReadTarget` | recorder |

### `src/WinTrek/radarimage.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::SetRenderState` | 273, 278, 1442, 1491 | `SetSetting` | outside |
| `CD3DDevice9::SetSamplerState` | 1192, 1193, 1194, 1498, 1499, 1500 | `SetSetting` | outside |

### `src/WinTrek/trekapp.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::LogCallsTo` | 719 | none: a launch option of BackendDX9 | recorder |
| `CD3DDevice9::SavePicturesTo` | 722 | `ReadTarget` | recorder |
| `CD3DDevice9::UpdateCurrentMode` | 802 | none: `ScreenSettings` | outside |

### `src/WinTrek/WinTrek.cpp`

| Call | Lines | Entry | Moves with |
|---|---|---|---|
| `CD3DDevice9::GetDeviceSetupParams` | 2453, 2721, 2756, 2757, 2759, 2761, 6917, 6921, 6926 | none: `ScreenSettings` | outside |
| `CD3DDevice9::ResetDevice` | 2459, 2516, 3091 | `Resize` | outside |
| `CD3DDevice9::IsWindowed` | 2728, 2735, 2901, 3090, 3493, 3501 | none: `ScreenSettings` | outside |
| `CD3DDevice9::GetCurrentMode` | 2758, 2760 | none: `ScreenSettings` | outside |
