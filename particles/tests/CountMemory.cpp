// The program's own `new` and `delete`, which count. In a file of their own, so that no compiler works them into a
// caller and then takes `free` for a mistake.
#include "CountMemory.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace
{
std::atomic<long> asked{0};
}

long MemoryAsked() { return asked; }

void* operator new(std::size_t size)
{
    ++asked;
    if (void* p = std::malloc(size > 0 ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
