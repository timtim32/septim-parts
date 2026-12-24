// The program's own `new` and `delete`, which count. In a file of their own, so that no compiler works them into a
// caller and then takes `free` for a mistake. Every form without an alignment is here: the sanitizers bring each of
// them along, and a form that is left out would neither be counted nor belong to the `delete` below.
#include "CountMemory.h"

#include <atomic>
#include <cstdlib>
#include <new>

namespace
{
std::atomic<std::size_t> bytes{0};

void* Take(std::size_t size) noexcept
{
    bytes += size;
    // Who asks for this much is wrong, and need not bring the computer down.
    return size <= std::size_t{1} << 30 ? std::malloc(size > 0 ? size : 1) : nullptr;
}
void* TakeOrThrow(std::size_t size)
{
    if (void* p = Take(size))
        return p;
    throw std::bad_alloc();
}
} // namespace

std::size_t damage::MemoryAsked() { return bytes.exchange(0); }

void* operator new(std::size_t size) { return TakeOrThrow(size); }
void* operator new[](std::size_t size) { return TakeOrThrow(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return Take(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return Take(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
