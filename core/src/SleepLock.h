// A plain lock of one number, for systems that have none that is all zeros when free. After the third lock of Ulrich
// Drepper, "Futexes are tricky" (2011).
#ifndef SEPTIM_CORE_SLEEP_LOCK_H
#define SEPTIM_CORE_SLEEP_LOCK_H

#include "Sleep.h"

#include <atomic>
#include <cstdint>

namespace septim
{
namespace core
{
namespace detail
{
enum : std::uint32_t
{
    FREE = 0,
    TAKEN = 1,
    WANTED = 2, // Taken, and somebody may sleep.
};

inline void Take(std::atomic<std::uint32_t>& lock) noexcept
{
    // It is held for a very short time, so it often comes free before a thread could have fallen asleep.
    constexpr int LOOKS = 100;
    std::uint32_t seen = FREE;
    if (lock.compare_exchange_strong(seen, TAKEN, std::memory_order_acquire, std::memory_order_relaxed))
        return;
    for (int i = 0; i < LOOKS && seen != WANTED; ++i)
    {
        Pause();
        seen = lock.load(std::memory_order_relaxed);
        if (seen == FREE &&
            lock.compare_exchange_weak(seen, TAKEN, std::memory_order_acquire, std::memory_order_relaxed))
            return;
    }
    // From here on it is taken as WANTED: whether others sleep as well is not known. That costs one call too many at
    // most.
    while (lock.exchange(WANTED, std::memory_order_acquire) != FREE)
        SleepWhile(&lock, WANTED);
}

inline void Leave(std::atomic<std::uint32_t>& lock) noexcept
{
    if (lock.exchange(FREE, std::memory_order_release) == WANTED)
        WakeOne(&lock);
}
} // namespace detail
} // namespace core
} // namespace septim

#endif
