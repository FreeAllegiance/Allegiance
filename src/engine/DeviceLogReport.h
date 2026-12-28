#pragma once

#include <istream>
#include <string>

//////////////////////////////////////////////////////////////////////////////
//
// What a log of LoggingDevice9.h says. These only read text, so they need no Direct3D.
// EngineTests.exe runs them on a file: see src/EngineTests/README.md.
//
//////////////////////////////////////////////////////////////////////////////

// The combinations of settings that something was drawn with. For each: triangle, line or point, the formats drawn to, the
// smoothing, and the settings that differ from the most common value. DirectX 12 needs about one pipeline for each. Samplers are
// counted apart, as they aren't part of a pipeline there.
std::string SummarizeDeviceLog(std::istream& log);

struct DeviceLogComparison {
    bool        bSame;
    std::string strReport;
};

// Compares the two logs line by line. True only if they are the same.
DeviceLogComparison CompareDeviceLogs(std::istream& logA, std::istream& logB);

// Compares what one frame drew: the last whole frame of A with every whole frame of B. The frames may come at different times
// in the two runs, so the numbers in names, and the places in buffers, are left out. What the buffers and pictures hold isn't, and
// neither is any setting. True if A's frame is in B.
DeviceLogComparison CompareDeviceLogFrames(std::istream& logA, std::istream& logB);
