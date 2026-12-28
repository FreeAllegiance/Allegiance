// The old names of CrashLog (crashlog.h), for AllegianceSecurity: the library asks for them, and its source, which is in a
// repository of its own and is built against this folder, may include this file. Nothing else should.
#pragma once

#include "crashlog.h"

class StackTracer
{
public:
    static LONG ExceptionFilter(EXCEPTION_POINTERS* pcrash);
    static void OutputStackTraceToDebugF();
};
