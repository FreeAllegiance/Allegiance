// What the log says when a guarded part of the game crashes: what went wrong, where, and the calls before it.
//
//     __try { ... }
//     __except (CrashLog::Keep(GetExceptionInformation())) { CrashLog::Write(); }
//
// The addresses are places in the program file, to look up in the map file of that build. When the program's symbols are on
// this PC, the names of the first ones follow. Keep only fills a buffer, because a crash may leave little stack or a broken heap.
#pragma once

#include <windows.h>

namespace CrashLog
{
    // Notes down the crash. Always answers "handle it here" (EXCEPTION_EXECUTE_HANDLER).
    LONG Keep(EXCEPTION_POINTERS* pcrash);

    // Puts the last crash that this thread kept in the log.
    void Write();

    // The same text, without the names.
    const char* GetText();
}
