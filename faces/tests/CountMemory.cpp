// The program's own `new` and `delete`, which count. In a file of their own, so that no compiler works them into a
// caller and then takes `free` for a mistake.
#include "CountMemory.h"

#include <atomic>
#include <cstdlib>
#include <new>

namespace
{
std::atomic<std::size_t> times{0}, bytes{0};
}

Asked MemoryAsked() { return {times.exchange(0), bytes.exchange(0)}; }

void* operator new(std::size_t size)
{
    ++times;
    bytes += size;
    // A test that asks for this much has found a mistake, and need not bring the computer down with it.
    if (size <= std::size_t{1} << 30)
        if (void* p = std::malloc(size > 0 ? size : 1))
            return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
