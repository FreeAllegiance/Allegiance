#pragma once

// While one of these exists, all memory from new starts as zeros, in the engine too. For code that reads members it never filled in,
// which would otherwise do something else in each run.
class ClearedMemory {
public:
    ClearedMemory();
    ~ClearedMemory();
};
