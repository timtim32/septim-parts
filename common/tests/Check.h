// A small test helper: TEST_CASE names a test, CHECK and REQUIRE test a condition, and Main.cpp runs every test or those
// whose name holds the program's argument.
#ifndef SEPTIM_PARTS_CHECK_H
#define SEPTIM_PARTS_CHECK_H

#include <sstream>
#include <string>

namespace check
{
using TestFn = void (*)();

struct Registrar
{
    Registrar(const char* name, TestFn fn);
};

// Records one result and returns it, so REQUIRE can leave the test.
bool Report(bool ok, const char* expr, const char* file, int line, const std::string& detail);

template <typename A, typename B> std::string Values(const A& a, const B& b)
{
    std::ostringstream s;
    s << a << " and " << b;
    return s.str();
}

// Each value is worked out once, before it comes here. A plain number may have another sign than what it is compared
// with, so the warning for that is off.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4018 4389)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
template <typename A, typename B> bool Same(const A& a, const B& b, const char* expr, const char* file, int line)
{
    return Report(a == b, expr, file, line, Values(a, b));
}
#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif
} // namespace check

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b) CHECK_CAT2(a, b)
#define TEST_CASE(name)                                                                                                \
    static void CHECK_CAT(testFn, __LINE__)();                                                                         \
    static check::Registrar CHECK_CAT(testReg, __LINE__)(name, &CHECK_CAT(testFn, __LINE__));                          \
    static void CHECK_CAT(testFn, __LINE__)()

#define CHECK(expr) check::Report(static_cast<bool>(expr), #expr, __FILE__, __LINE__, std::string())
#define CHECK_EQ(a, b) check::Same((a), (b), #a " == " #b, __FILE__, __LINE__)
#define REQUIRE(expr)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!CHECK(expr))                                                                                              \
            return;                                                                                                    \
    } while (0)

#endif
