// Runs the tests: <program> [part of a name]
#include "Check.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace check
{
namespace
{
struct Case
{
    const char* name;
    TestFn fn;
};

std::vector<Case>& Cases()
{
    static std::vector<Case> cases;
    return cases;
}

int g_checks = 0;
int g_failed = 0;
const char* g_current = "";
} // namespace

Registrar::Registrar(const char* name, TestFn fn) { Cases().push_back({name, fn}); }

bool Report(bool ok, const char* expr, const char* file, int line, const std::string& detail)
{
    ++g_checks;
    if (!ok)
    {
        ++g_failed;
        std::printf("FAIL %s\n  %s:%d: %s%s%s\n", g_current, file, line, expr, detail.empty() ? "" : "  -> ",
                    detail.c_str());
    }
    return ok;
}
} // namespace check

int main(int argc, char** argv)
{
    using namespace check;
    int run = 0;
    for (const Case& c : Cases())
    {
        if (argc > 1 && !std::strstr(c.name, argv[1]))
            continue;
        g_current = c.name;
        c.fn();
        ++run;
    }
    std::printf("%d tests, %d checks, %d failed\n", run, g_checks, g_failed);
    // No test at all is a mistake in the name or in the build, not a pass.
    return run == 0 || g_failed ? 1 : 0;
}
