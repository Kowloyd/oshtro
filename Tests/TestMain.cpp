// =============================================================================
//  OSHTRO — TestMain.cpp
//  Usage: oshtro_tests [group-filter]
// =============================================================================
#include "TestFramework.h"

#include <chrono>
#include <cstdarg>
#include <cstring>
#include <exception>

namespace oshtro::test
{
namespace
{
int gChecks = 0, gFailures = 0, gCaseFailures = 0;
}

std::vector<TestCase>& registry()
{
    static std::vector<TestCase> r;
    return r;
}

std::string fmt (const char* f, ...)
{
    char buf[1024];
    va_list args;
    va_start (args, f);
    std::vsnprintf (buf, sizeof (buf), f, args);
    va_end (args);
    return buf;
}

void log (const char* f, ...)
{
    va_list args;
    va_start (args, f);
    std::printf ("      ");
    std::vprintf (f, args);
    std::printf ("\n");
    va_end (args);
}

void reportCheck (bool ok, const char* expr, const char* file, int line, const std::string& detail)
{
    ++gChecks;
    if (! ok) ++gFailures, ++gCaseFailures;
    std::printf ("    [%s] %s", ok ? "PASS" : "FAIL", detail.c_str());
    if (! ok) std::printf ("\n           expression: %s  (%s:%d)", expr, file, line);
    std::printf ("\n");
}
} // namespace oshtro::test

int main (int argc, char** argv)
{
    using namespace oshtro::test;
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int cases = 0, failedCases = 0;
    const auto t0 = std::chrono::steady_clock::now();

    for (auto& tc : registry())
    {
        if (filter != nullptr && tc.group.find (filter) == std::string::npos && tc.name.find (filter) == std::string::npos)
            continue;
        ++cases;
        gCaseFailures = 0;
        std::printf ("\n=== [%s] %s\n", tc.group.c_str(), tc.name.c_str());
        try { tc.fn(); }
        catch (const std::exception& e) { reportCheck (false, "exception", __FILE__, __LINE__, std::string ("exception: ") + e.what()); }
        catch (...) { reportCheck (false, "exception", __FILE__, __LINE__, "unknown exception"); }
        if (gCaseFailures > 0) ++failedCases;
    }

    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("\n==================================================================\n");
    std::printf (" TEST CASES: %d   FAILED CASES: %d   CHECKS: %d   FAILED CHECKS: %d   (%.1f s)\n",
                 cases, failedCases, gChecks, gFailures, secs);
    std::printf (" RESULT: %s\n", gFailures == 0 ? "ALL TESTS PASSED" : "FAILURES PRESENT");
    std::printf ("==================================================================\n");
    return gFailures == 0 ? 0 : 1;
}
