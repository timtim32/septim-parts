#include "Sleep.h"

#include <algorithm>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0602
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0602 // Windows 8, the first that can sleep on an address.
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <cerrno>
#include <cstddef>
#include <ctime>
#include <pthread.h>
#if __has_include(<os/os_sync_wait_on_address.h>)
#include <os/os_sync_wait_on_address.h>
#define SEPTIM_CORE_HAS_OS_SYNC
#endif
#elif defined(__linux__)
#include <cerrno>
#include <ctime>
#include <linux/futex.h>
#include <sys/syscall.h>
#include <unistd.h>
#else
#error "How does a thread sleep on an address here?"
#endif

namespace septim
{
namespace core
{
namespace detail
{
void Pause() noexcept
{
#if defined(_WIN32)
    YieldProcessor();
#elif defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    // `yield` does nothing on most processors; this takes about as long as `pause` elsewhere.
    __asm__ __volatile__("isb");
#endif
}

#if defined(_WIN32)
void SleepWhile(const void* place, std::uint32_t value) noexcept
{
    WaitOnAddress(const_cast<void*>(place), &value, sizeof(value), INFINITE);
}
void SleepWhile(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept
{
    // Up to a whole millisecond, so that nobody comes back a little early again and again. INFINITE is the highest
    // number.
    const std::uint64_t milliseconds = std::min<std::uint64_t>((nanoseconds + 999999) / 1000000, INFINITE - 1);
    WaitOnAddress(const_cast<void*>(place), &value, sizeof(value), static_cast<DWORD>(milliseconds));
}
void WakeOne(const void* place) noexcept { WakeByAddressSingle(const_cast<void*>(place)); }

#else
namespace
{
// Who locks between a call to the system and a look at errno must not lose it.
class KeepErrno
{
public:
    KeepErrno() noexcept : m_errno(errno) {}
    ~KeepErrno() { errno = m_errno; }
    KeepErrno(const KeepErrno&) = delete;
    KeepErrno& operator=(const KeepErrno&) = delete;

private:
    int m_errno;
};
} // namespace

#if defined(__linux__)
void SleepWhile(const void* place, std::uint32_t value) noexcept
{
    const KeepErrno keep;
    syscall(SYS_futex, place, FUTEX_WAIT_PRIVATE, value, nullptr, nullptr, 0);
}
void SleepWhile(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept
{
    const KeepErrno keep;
    timespec time{};
    time.tv_sec = static_cast<std::time_t>(nanoseconds / 1000000000);
    time.tv_nsec = static_cast<long>(nanoseconds % 1000000000);
    syscall(SYS_futex, place, FUTEX_WAIT_PRIVATE, value, &time, nullptr, 0);
}
void WakeOne(const void* place) noexcept
{
    const KeepErrno keep;
    syscall(SYS_futex, place, FUTEX_WAKE_PRIVATE, 1, nullptr, nullptr, 0);
}

#else
namespace
{
// For a Mac before 14.4, that has no public way to sleep on an address: a few places to sleep, shared by all addresses.
// They need nothing that is made before `main`, and nobody touches the number itself after WakeOne has begun.
struct Bed
{
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t woken = PTHREAD_COND_INITIALIZER;
};
constexpr std::size_t BEDS = 64;
Bed g_beds[BEDS];

Bed& BedOf(const void* place) noexcept { return g_beds[(reinterpret_cast<std::uintptr_t>(place) >> 3) % BEDS]; }

// `nanoseconds` 0 is without end.
void SleepInBed(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept
{
    const KeepErrno keep;
    Bed& bed = BedOf(place);
    pthread_mutex_lock(&bed.mutex);
    // Who changes the number takes the mutex after that. If that was before us, we see the new number; if not, it finds
    // us asleep.
    if (__atomic_load_n(static_cast<const std::uint32_t*>(place), __ATOMIC_RELAXED) == value)
    {
        if (nanoseconds == 0)
            pthread_cond_wait(&bed.woken, &bed.mutex);
        else
        {
            timespec time{};
            time.tv_sec = static_cast<std::time_t>(nanoseconds / 1000000000);
            time.tv_nsec = static_cast<long>(nanoseconds % 1000000000);
            pthread_cond_timedwait_relative_np(&bed.woken, &bed.mutex, &time);
        }
    }
    pthread_mutex_unlock(&bed.mutex);
}
void WakeBed(const void* place) noexcept
{
    const KeepErrno keep;
    Bed& bed = BedOf(place);
    pthread_mutex_lock(&bed.mutex);
    pthread_cond_broadcast(&bed.woken); // All of them, because others may sleep here for another address.
    pthread_mutex_unlock(&bed.mutex);
}
} // namespace

#if defined(SEPTIM_CORE_HAS_OS_SYNC) && !defined(SEPTIM_CORE_OLD_MAC) // Define that to try the old way on a new Mac.
void SleepWhile(const void* place, std::uint32_t value) noexcept
{
    const KeepErrno keep;
    if (__builtin_available(macOS 14.4, *))
        os_sync_wait_on_address(const_cast<void*>(place), value, sizeof(value), OS_SYNC_WAIT_ON_ADDRESS_NONE);
    else
        SleepInBed(place, value, 0);
}
void SleepWhile(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept
{
    const KeepErrno keep;
    if (__builtin_available(macOS 14.4, *))
        os_sync_wait_on_address_with_timeout(const_cast<void*>(place), value, sizeof(value),
                                             OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, nanoseconds);
    else
        SleepInBed(place, value, nanoseconds);
}
void WakeOne(const void* place) noexcept
{
    const KeepErrno keep;
    if (__builtin_available(macOS 14.4, *))
        os_sync_wake_by_address_any(const_cast<void*>(place), sizeof(std::uint32_t), OS_SYNC_WAKE_BY_ADDRESS_NONE);
    else
        WakeBed(place);
}
#else
void SleepWhile(const void* place, std::uint32_t value) noexcept { SleepInBed(place, value, 0); }
void SleepWhile(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept
{
    SleepInBed(place, value, nanoseconds);
}
void WakeOne(const void* place) noexcept { WakeBed(place); }
#endif
#endif
#endif
} // namespace detail
} // namespace core
} // namespace septim
