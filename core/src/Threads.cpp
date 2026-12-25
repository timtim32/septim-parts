#include "septim/core/Threads.h"

#include "Sleep.h"
#include "SleepLock.h"

#include <cassert>
#include <chrono>
#include <type_traits>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace septim
{
namespace core
{
namespace
{
// Different for any two threads that live, and never 0. Asks nothing of the system and takes no memory, so a lock can
// be used in whatever gives memory out.
std::uintptr_t ThisThread() noexcept
{
#ifdef _WIN32
    return GetCurrentThreadId();
#else
    return (std::uintptr_t)pthread_self(); // A pointer on one system and a number on another.
#endif
}

#ifdef _WIN32
static_assert(sizeof(SRWLOCK) == sizeof(void*) && alignof(SRWLOCK) == alignof(void*),
              "it is one pointer, zero when free");
#endif

static_assert(std::is_trivially_destructible<ThreadLock>::value, "it may be used until the very end of the program");
static_assert(ATOMIC_LLONG_LOCK_FREE == 2 && ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_POINTER_LOCK_FREE == 2 &&
                  sizeof(std::atomic<std::uint64_t>) == 8 && sizeof(std::atomic<std::uint32_t>) == 4,
              "the system sleeps on the number itself");
#ifdef __BYTE_ORDER__
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the count is the half at the address of the whole");
#endif

// The two halves of the state of a signal.
constexpr std::uint64_t ONE = 1, SLEEPER = std::uint64_t{1} << 32;
std::uint32_t CountOf(std::uint64_t state) noexcept { return static_cast<std::uint32_t>(state); }
std::uint32_t SleepersOf(std::uint64_t state) noexcept { return static_cast<std::uint32_t>(state >> 32); }

using Clock = std::chrono::steady_clock;

// Takes one off, and `gone` as well. False when there is nothing to take; `state` is then what was seen last.
bool Take(std::atomic<std::uint64_t>& number, std::uint64_t& state, std::uint64_t gone) noexcept
{
    while (CountOf(state) > 0)
        if (number.compare_exchange_weak(state, state - ONE - gone, std::memory_order_acquire,
                                         std::memory_order_relaxed))
            return true;
    return false;
}

// `until` is null for a wait without end.
bool WaitUntil(std::atomic<std::uint64_t>& number, const Clock::time_point* until) noexcept
{
    // Take one, or else be known as a sleeper from the very moment that there was none.
    std::uint64_t state = number.load(std::memory_order_relaxed);
    do
        if (Take(number, state, 0))
            return true;
    while (!number.compare_exchange_weak(state, state + SLEEPER, std::memory_order_relaxed, std::memory_order_relaxed));

    for (;;)
    {
        bool isLate = false;
        if (until == nullptr)
            detail::SleepWhile(&number, 0);
        else
        {
            const auto left = std::chrono::duration_cast<std::chrono::nanoseconds>(*until - Clock::now()).count();
            isLate = left <= 0;
            if (!isLate)
                detail::SleepWhile(&number, 0, static_cast<std::uint64_t>(left));
        }
        state = number.load(std::memory_order_relaxed);
        do
            if (Take(number, state, SLEEPER))
                return true;
        while (isLate && !number.compare_exchange_weak(state, state - SLEEPER, std::memory_order_relaxed,
                                                       std::memory_order_relaxed));
        if (isLate)
            return false;
    }
}
} // namespace

void ThreadLock::lock() noexcept
{
    const std::uintptr_t me = ThisThread();
    if (m_holder.load(std::memory_order_relaxed) == me)
    {
        ++m_times;
        return;
    }
#if defined(__APPLE__)
    os_unfair_lock_lock(&m_lock);
#elif defined(_WIN32)
    AcquireSRWLockExclusive(reinterpret_cast<SRWLOCK*>(&m_lock));
#else
    detail::Take(m_lock);
#endif
    m_holder.store(me, std::memory_order_relaxed);
    m_times = 1;
}

void ThreadLock::unlock() noexcept
{
    assert(TimesHeld() > 0);
    if (--m_times > 0)
        return;
    m_holder.store(0, std::memory_order_relaxed);
#if defined(__APPLE__)
    os_unfair_lock_unlock(&m_lock);
#elif defined(_WIN32)
    ReleaseSRWLockExclusive(reinterpret_cast<SRWLOCK*>(&m_lock));
#else
    detail::Leave(m_lock);
#endif
}

std::uint32_t ThreadLock::TimesHeld() const noexcept
{
    return m_holder.load(std::memory_order_relaxed) == ThisThread() ? m_times : 0;
}

bool Signal::Give() noexcept
{
    const std::uint32_t most = m_most;
    std::uint64_t state = m_state.load(std::memory_order_relaxed);
    bool isFull = false;
    // Also at the highest value the number is written, with what it was: only who reads what was written here is sure
    // to see what came before it.
    do
        isFull = CountOf(state) >= most;
    while (!m_state.compare_exchange_weak(state, isFull ? state : state + ONE, std::memory_order_release,
                                          std::memory_order_relaxed));
    // From here on the object may be gone. Only its address is used.
    if (!isFull && SleepersOf(state) > 0)
        detail::WakeOne(this);
    return !isFull;
}

bool Signal::Try() noexcept
{
    std::uint64_t state = m_state.load(std::memory_order_relaxed);
    return Take(m_state, state, 0);
}

void Signal::Wait() noexcept { WaitUntil(m_state, nullptr); }

bool Signal::WaitAtMost(std::uint32_t milliseconds) noexcept
{
    if (Try())
        return true;
    if (milliseconds == 0)
        return false;
    const Clock::time_point until = Clock::now() + std::chrono::milliseconds(milliseconds);
    return WaitUntil(m_state, &until);
}

std::uint32_t Signal::Count() const noexcept { return CountOf(m_state.load(std::memory_order_relaxed)); }
} // namespace core
} // namespace septim
