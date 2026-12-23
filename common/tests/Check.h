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
} // namespace check

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b) CHECK_CAT2(a, b)
#define TEST_CASE(name)                                                                                                \
    static void CHECK_CAT(testFn, __LINE__)();                                                                         \
    static check::Registrar CHECK_CAT(testReg, __LINE__)(name, &CHECK_CAT(testFn, __LINE__));                          \
    static void CHECK_CAT(testFn, __LINE__)()

// CHECK_EQ works out both values twice, in an order that differs between compilers: give it nothing that changes
// anything.
#define CHECK(expr) check::Report(static_cast<bool>(expr), #expr, __FILE__, __LINE__, std::string())
#define CHECK_EQ(a, b) check::Report((a) == (b), #a " == " #b, __FILE__, __LINE__, check::Values((a), (b)))
#define REQUIRE(expr)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!CHECK(expr))                                                                                              \
            return;                                                                                                    \
    } while (0)

#endif
