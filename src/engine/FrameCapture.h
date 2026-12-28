#pragma once

#include <d3d9.h>

// How saving a picture went, for a log
struct FrameCaptureResult {
    HRESULT         hr;
    const char*     szCall;     // the last one tried, which is the one that failed if hr says so
    D3DSURFACE_DESC desc;       // of the back buffer
};

// Saves what is in the back buffer as a 32 bit .bmp, with its antialiasing resolved. Before Present that is the frame just drawn. After
// it, with antialiasing on, Direct3D promises nothing about the back buffer.
// Give it the real device, not the stand-in of LoggingDevice9.h, or its calls end up in the log.
bool SaveBackBuffer(IDirect3DDevice9* pdevice, const char* szFile, FrameCaptureResult& result);
