// =============================================================================
//  OSHTRO — TestFramework.h
//  Minimal self-contained test runner (no external dependency, works offline
//  on every platform). Every CHECK prints the measured value, so the test log
//  is itself the evidence requested by the specification.
// =============================================================================
#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace oshtro::test
{
struct TestCase
{
    std::string group;
    std::string name;
    std::function<void()> fn;
};

std::vector<TestCase>& registry();
void reportCheck (bool ok, const char* expr, const char* file, int line, const std::string& detail);
void log (const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__ ((format (printf, 1, 2)))
#endif
    ;

struct Registrar
{
    Registrar (const char* group, const char* name, std::function<void()> fn) { registry().push_back ({ group, name, std::move (fn) }); }
};

std::string fmt (const char* f, ...)
#if defined(__GNUC__)
    __attribute__ ((format (printf, 1, 2)))
#endif
    ;
} // namespace oshtro::test

#define OSHTRO_CAT2(a, b) a##b
#define OSHTRO_CAT(a, b) OSHTRO_CAT2 (a, b)
#define TEST_CASE(group, name)                                                                                        \
    static void OSHTRO_CAT (test_fn_, __LINE__)();                                                                     \
    static ::oshtro::test::Registrar OSHTRO_CAT (test_reg_, __LINE__) (group, name, &OSHTRO_CAT (test_fn_, __LINE__)); \
    static void OSHTRO_CAT (test_fn_, __LINE__)()

/** CHECK(condition, "printf-style detail", args...) — detail is always logged. */
#define CHECK(cond, ...) ::oshtro::test::reportCheck ((cond), #cond, __FILE__, __LINE__, ::oshtro::test::fmt (__VA_ARGS__))
