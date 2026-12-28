#include "crashlog.h"
#include "StackTracer.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <mutex>

#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

#include "zassert.h"

namespace
{
    const int c_cCalls = 200; // so that the first calls of a deep crash are there too
    const int c_cNames = 12;

    struct Crash
    {
        char szText[4096];
        size_t nLength;
        uintptr_t calls[c_cCalls + 1]; // the crash itself first, if it was in our program
        int cCalls;
    };
    thread_local Crash t_crash;

    void Add(Crash& crash, const char* szFormat, ...)
    {
        va_list args;
        va_start(args, szFormat);
        const int n = vsnprintf(crash.szText + crash.nLength, sizeof(crash.szText) - crash.nLength, szFormat, args);
        va_end(args);
        if (n > 0 && crash.nLength + n < sizeof(crash.szText))
            crash.nLength += n;
        else
            crash.szText[crash.nLength] = 0; // full: without the piece that didn't fit
    }

    const char* GetKind(DWORD code)
    {
        switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:      return "access violation";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "outside an array";
        case EXCEPTION_BREAKPOINT:            return "breakpoint";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:    return "division by zero, with fractions";
        case EXCEPTION_FLT_INVALID_OPERATION: return "invalid calculation";
        case EXCEPTION_ILLEGAL_INSTRUCTION:   return "illegal instruction";
        case EXCEPTION_IN_PAGE_ERROR:         return "a page of memory couldn't be read";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "division by zero";
        case EXCEPTION_PRIV_INSTRUCTION:      return "forbidden instruction";
        case EXCEPTION_STACK_OVERFLOW:        return "stack overflow";
        case 0xE06D7363:                      return "C++ exception";
        }
        return "other";
    }

    struct Code
    {
        uintptr_t start;
        uintptr_t end;
        uintptr_t module;

        bool Holds(uintptr_t address) const { return address >= start && address < end; }
    };

    // The part of our own program file that holds its instructions.
    Code GetCode()
    {
        const uintptr_t module = (uintptr_t)GetModuleHandle(nullptr);
        const auto pdos = (const IMAGE_DOS_HEADER*)module;
        const auto pnt = (const IMAGE_NT_HEADERS*)(module + pdos->e_lfanew);
        const uintptr_t start = module + pnt->OptionalHeader.BaseOfCode;
        return { start, start + pnt->OptionalHeader.SizeOfCode, module };
    }

    // Every value on the stack that points right behind a call instruction of our own program. Some are left over from earlier calls.
    void AddCalls(Crash& crash, const Code& code, const CONTEXT& context)
    {
#if defined(_WIN64)
        const auto pstack = (const uintptr_t*)context.Rsp;
#else
        const auto pstack = (const uintptr_t*)context.Esp;
#endif
        MEMORY_BASIC_INFORMATION region;
        if (!VirtualQuery(pstack, &region, sizeof(region)) || region.State != MEM_COMMIT)
            return;
        const auto pend = (const uintptr_t*)((uintptr_t)region.BaseAddress + region.RegionSize);

        int cFound = 0;
        for (auto p = pstack; p + 1 <= pend && cFound < c_cCalls; ++p) {
            const uintptr_t address = *p;
            if (address < code.start + 7 || !code.Holds(address))
                continue;
            const auto pafter = (const uint8_t*)address;
            // call with a 4-byte distance, or through a register or memory in 6, 3 or 2 bytes
            if (pafter[-5] != 0xE8 && pafter[-6] != 0xFF && pafter[-3] != 0xFF && pafter[-2] != 0xFF)
                continue;
            Add(crash, " +%x", (unsigned int)(address - code.module));
            crash.calls[crash.cCalls++] = address;
            ++cFound;
        }
    }

    // The names of the first calls, when the program's symbols are on this PC.
    void WriteNames(const Crash& crash)
    {
        static std::mutex s_mutex; // dbghelp serves one thread at a time
        std::lock_guard<std::mutex> lock(s_mutex);

        const HANDLE hprocess = GetCurrentProcess();
        SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
        if (!SymInitialize(hprocess, nullptr, TRUE))
            return;
        for (int i = 0; i < crash.cCalls && i < c_cNames; ++i) {
            alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
            const auto psymbol = (SYMBOL_INFO*)buffer;
            psymbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            psymbol->MaxNameLen = 256;
            if (!SymFromAddr(hprocess, crash.calls[i], nullptr, psymbol))
                continue;
            IMAGEHLP_LINE64 line = { sizeof(IMAGEHLP_LINE64) };
            DWORD column = 0;
            if (SymGetLineFromAddr64(hprocess, crash.calls[i], &column, &line))
                debugf("  %s, %s line %u\n", psymbol->Name, line.FileName, (unsigned int)line.LineNumber);
            else
                debugf("  %s\n", psymbol->Name);
        }
        SymCleanup(hprocess);
    }
}

LONG CrashLog::Keep(EXCEPTION_POINTERS* pcrash)
{
    Crash& crash = t_crash;
    crash.nLength = 0;
    crash.cCalls = 0;
    crash.szText[0] = 0;

    const EXCEPTION_RECORD& record = *pcrash->ExceptionRecord;
    const uintptr_t where = (uintptr_t)record.ExceptionAddress;
    const Code code = GetCode();
    if (code.Holds(where)) {
        Add(crash, "Crash at +%x", (unsigned int)(where - code.module));
        crash.calls[crash.cCalls++] = where;
    } else {
        Add(crash, "Crash at %p outside our program", (const void*)where);
    }
    Add(crash, ", %s (%08x)", GetKind(record.ExceptionCode), (unsigned int)record.ExceptionCode);
    if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2)
        Add(crash, " %s %p", record.ExceptionInformation[0] == 0 ? "reading" : record.ExceptionInformation[0] == 1 ? "writing" : "running", (const void*)record.ExceptionInformation[1]);
    Add(crash, ", calls:");
    AddCalls(crash, code, *pcrash->ContextRecord);
    return EXCEPTION_EXECUTE_HANDLER;
}

const char* CrashLog::GetText()
{
    return t_crash.szText;
}

void CrashLog::Write()
{
    // in pieces, as one line of the log holds about 500 letters
    const Crash& crash = t_crash;
    for (size_t i = 0; i < crash.nLength; i += 400)
        debugf("%.400s\n", crash.szText + i);
    WriteNames(crash);
}

// The old names, for AllegianceSecurity.lib. See StackTracer.h.

LONG StackTracer::ExceptionFilter(EXCEPTION_POINTERS* pcrash)
{
    return CrashLog::Keep(pcrash);
}

void StackTracer::OutputStackTraceToDebugF()
{
    CrashLog::Write();
}
