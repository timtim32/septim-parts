// A lock that its holder may take again, and a signal that is never lost. Several threads may use one object at once:
// that is what both are for.
#ifndef SEPTIM_CORE_THREADS_H
#define SEPTIM_CORE_THREADS_H

#include <atomic>
#include <cstdint>

#ifdef __APPLE__
#include <os/lock.h>
#endif

namespace septim
{
namespace core
{
// One thread at a time. A lock that is all zeros in memory is free: it may stand loose in a program and be used before
// `main`, and after it, and one in memory that was only filled with zeros works as well. Nothing has to be made or
// cleaned up.
//
// The names are those of the standard library, so std::lock_guard<ThreadLock> works.
class ThreadLock
{
public:
    constexpr ThreadLock() noexcept = default;
    ThreadLock(const ThreadLock&) = delete;
    ThreadLock& operator=(const ThreadLock&) = delete;

    // Waits until no other thread holds it. The thread that holds it may lock again, and then unlocks as many times.
    void lock() noexcept;
    // Only for the thread that holds it. The last one lets the others in.
    void unlock() noexcept;
    // How many times the calling thread has locked it: 0 when it does not hold it.
    std::uint32_t TimesHeld() const noexcept;

private:
#if defined(__APPLE__)
    os_unfair_lock m_lock{};
#elif defined(_WIN32)
    void* m_lock = nullptr; // An SRWLOCK.
#else
    std::atomic<std::uint32_t> m_lock{0};
#endif
    std::uint32_t m_times = 0; // Only the holder reads and writes it.
    std::atomic<std::uintptr_t> m_holder{0};
};

// A count with a highest value: a thread sleeps until another one says that there is work.
//
// What a thread wrote before Give, the thread that comes back from a wait sees. That also goes for a Give at the
// highest value: who takes the signal that was there already sees it. So always give the signal, and never look at
// Count first to see whether it is needed.
//
// It may be thrown away as soon as the wait for the last Give came back, also when that Give itself has not come back
// yet.
class Signal
{
public:
    // `most` is at least 1, and `count` at most `most`.
    explicit constexpr Signal(std::uint32_t count = 0, std::uint32_t most = 1) noexcept
        : m_state(count < (most > 0 ? most : 1) ? count : (most > 0 ? most : 1)), m_most(most > 0 ? most : 1)
    {
    }
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;

    // One on, and one sleeper wakes. False at the highest value: then the count stays, and that is no error.
    bool Give() noexcept;
    // Sleeps until the count is above 0, and takes one off.
    void Wait() noexcept;
    // The same, but gives up after so many milliseconds, never earlier. False when it gave up; then nothing was taken
    // off.
    bool WaitAtMost(std::uint32_t milliseconds) noexcept;
    // Takes one off, or says no at once.
    bool Try() noexcept;
    // How many are left. Another thread may change it at any moment.
    std::uint32_t Count() const noexcept;

private:
    // The count in the low half, and how many threads sleep or are about to in the high half. In one number, because
    // Give may not look at the object any more once the count is up.
    std::atomic<std::uint64_t> m_state;
    const std::uint32_t m_most;
};
} // namespace core
} // namespace septim

#endif
