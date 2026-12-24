// The program's own `new` and `delete`, which count. In a file of their own, so that no compiler works them into a
// caller and then takes `free` for a mistake. Every form without an alignment is here: the sanitizers bring each of
// them along, and a form that is left out would neither be counted nor belong to the `delete` below.
#include "CountMemory.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <new>
#ifdef __APPLE__
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif

namespace
{
// They can go below zero for a moment: what was taken before the begin may be given back after it.
std::atomic<long long> held{0}, atBegin{0}, most{0};

long long SizeOf(void* p)
{
#if defined(_WIN32)
    return static_cast<long long>(_msize(p));
#elif defined(__APPLE__)
    return static_cast<long long>(malloc_size(p));
#else
    return static_cast<long long>(malloc_usable_size(p));
#endif
}
void Raise(long long to)
{
    for (long long old = most; old < to && !most.compare_exchange_weak(old, to);)
    {
    }
}

void* Take(std::size_t size) noexcept
{
    // Who asks for this much is wrong, and need not bring the computer down.
    void* const p = size <= std::size_t{1} << 30 ? std::malloc(size > 0 ? size : 1) : nullptr;
    if (p)
        Raise(held += SizeOf(p));
    else
        Raise(held + static_cast<long long>(std::min(size, std::size_t{1} << 60)));
    return p;
}
void Give(void* p) noexcept
{
    if (p)
        held -= SizeOf(p);
    std::free(p);
}
void* TakeOrThrow(std::size_t size)
{
    if (void* p = Take(size))
        return p;
    throw std::bad_alloc();
}
} // namespace

void damage::BeginMemory()
{
    const long long now = held;
    atBegin = now;
    most = now;
}
std::size_t damage::MostMemory() { return static_cast<std::size_t>(most - atBegin); }

void* operator new(std::size_t size) { return TakeOrThrow(size); }
void* operator new[](std::size_t size) { return TakeOrThrow(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return Take(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return Take(size); }
void operator delete(void* p) noexcept { Give(p); }
void operator delete[](void* p) noexcept { Give(p); }
void operator delete(void* p, std::size_t) noexcept { Give(p); }
void operator delete[](void* p, std::size_t) noexcept { Give(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { Give(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { Give(p); }
