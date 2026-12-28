#pragma once

struct IDirect3DDevice9;

// Gives the engine (CD3DDevice9) a device to use, for tests. The caller keeps the reference. Null takes it away again.
void UseEngineDevice(IDirect3DDevice9* pdevice, bool bHardwareVertices);

// What the engine does once it has a device, for tests that draw: every setting starts at its default. bSmoothed gives it the second
// depth buffer, for targets, that it has with smoothing on: only the back buffer is smoothed. UseEngineDevice(null) switches that off.
void StartEngineDrawing(bool bSmoothed);
