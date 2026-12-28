#include "clearmemory.h"

#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <new>

namespace {
    std::atomic<int> g_cCleared(0);
}

ClearedMemory::ClearedMemory() { ++g_cCleared; }
ClearedMemory::~ClearedMemory() { --g_cCleared; }

// These take the place of the ordinary ones in the whole program, and otherwise do the same.
void* operator new(size_t cb)
{
    for (;;) {
        void* p = g_cCleared ? calloc(1, cb ? cb : 1) : malloc(cb ? cb : 1);
        if (p)
            return p;
        const std::new_handler handler = std::get_new_handler();
        if (!handler)
            throw std::bad_alloc();
        handler();
    }
}

void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
