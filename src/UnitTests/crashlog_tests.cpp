// What the log says about a crash. The code is in src/zlib/crashlog.cpp.
#include "crashlog.h"
#include "doctest/doctest.h"

#include <malloc.h>
#include <string>
#include <thread>

namespace
{
  // __try can't be in a function with C++ objects, so each crash has a small one of its own
  __declspec(noinline) void WriteTo(volatile int* p) { *p = 1; }

  bool CrashWriting(size_t address)
  {
    __try { WriteTo((volatile int*)address); }
    __except (CrashLog::Keep(GetExceptionInformation())) { return true; }
    return false;
  }

  bool CrashWith(DWORD code)
  {
    __try { RaiseException(code, 0, 0, nullptr); }
    __except (CrashLog::Keep(GetExceptionInformation())) { return true; }
    return false;
  }

#pragma warning(suppress : 4717) // it calls itself without an end on purpose
  __declspec(noinline) int Deeper(volatile int n) { volatile char fill[4096]; fill[0] = (char)n; return Deeper(n + 1) + fill[0]; }

  bool CrashDeep()
  {
    __try { return Deeper(0) == 0; }
    __except (CrashLog::Keep(GetExceptionInformation())) { _resetstkoflw(); return true; }
  }

  bool Has(const std::string& text, const char* sz) { return text.find(sz) != std::string::npos; }
}

TEST_SUITE("Crash log")
{
  TEST_CASE("where in our program, what kind, which address, and the calls before it")
  {
    REQUIRE(CrashWriting(0x10));
    const std::string text = CrashLog::GetText();
    INFO(text);
    CHECK(text.rfind("Crash at +", 0) == 0);
    CHECK(Has(text, "access violation (c0000005) writing "));
    CHECK(Has(text, "10, calls: +"));
  }

  TEST_CASE("a crash inside Windows says so, and still lists our calls")
  {
    REQUIRE(CrashWith(EXCEPTION_INT_DIVIDE_BY_ZERO));
    const std::string text = CrashLog::GetText();
    INFO(text);
    CHECK(Has(text, "outside our program, division by zero (c0000094), calls: +"));
  }

  TEST_CASE("an unknown kind keeps its number")
  {
    REQUIRE(CrashWith(0xE0001234));
    CHECK(Has(CrashLog::GetText(), "other (e0001234)"));
  }

  TEST_CASE("a new crash replaces the one before, and each thread has its own")
  {
    REQUIRE(CrashWith(0xE0001234));
    REQUIRE(CrashWriting(0x20));
    CHECK_FALSE(Has(CrashLog::GetText(), "e0001234"));

    std::string other;
    std::thread([&other] { CrashWith(0xE0005678); other = CrashLog::GetText(); }).join();
    CHECK(Has(other, "e0005678"));
    CHECK_FALSE(Has(CrashLog::GetText(), "e0005678"));
  }

  TEST_CASE("a stack overflow, with little stack left and more calls than fit")
  {
    bool bCaught = false;
    std::string text;
    std::thread([&] { bCaught = CrashDeep(); text = CrashLog::GetText(); }).join();
    REQUIRE(bCaught);
    CHECK(Has(text, "stack overflow (c00000fd), calls: +"));
    CHECK(text.size() < 4096);
    CrashLog::Write(); // and writing it with the names doesn't crash either
  }
}
