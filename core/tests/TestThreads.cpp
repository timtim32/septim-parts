#include "Check.h"
#include "ThreadTrials.h"
#include "septim/core/Threads.h"

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <new>
#include <thread>
#include <type_traits>

using namespace septim::core;

namespace
{
// Made before `main`, and it uses a lock and a signal that stand further down.
extern ThreadLock g_lock;
extern Signal g_signal;
struct Early
{
    std::uint32_t times = 0;
    bool wasGiven = false;
    Early()
    {
        g_lock.lock();
        g_lock.lock();
        times = g_lock.TimesHeld();
        g_lock.unlock();
        g_lock.unlock();
        wasGiven = g_signal.Give() && g_signal.WaitAtMost(1000);
    }
    ~Early() // And after `main`.
    {
        const std::lock_guard<ThreadLock> held(g_lock);
        g_signal.Give();
    }
};
const Early g_early;
ThreadLock g_lock;
Signal g_signal;

double Milliseconds(std::chrono::steady_clock::time_point from)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}
} // namespace

TEST_CASE("threads: a lock can be used before main, and when it was only filled with zeros")
{
    CHECK_EQ(g_early.times, 2u);
    CHECK(g_early.wasGiven);
    CHECK_EQ(g_lock.TimesHeld(), 0u);
    CHECK(std::is_trivially_destructible<ThreadLock>::value);
    CHECK(std::is_trivially_destructible<Signal>::value);

    // All its values are zero when it is made. On 64-bit Windows four bytes between them belong to none, and keep what
    // lay there. So it is made on top of something else, and each byte is zero, or one of those four and left alone.
    // Volatile, because a compiler may leave out what is written before something is made in the same place.
#if defined(_WIN32)
    constexpr std::size_t BETWEEN = sizeof(void*) - sizeof(std::uint32_t);
#else
    constexpr std::size_t BETWEEN = 0;
#endif
    for (const int before : {0xAA, 0x55})
    {
        alignas(ThreadLock) unsigned char place[sizeof(ThreadLock)];
        volatile unsigned char* const bytes = place;
        for (std::size_t i = 0; i < sizeof(place); ++i)
            bytes[i] = static_cast<unsigned char>(before);
        const ThreadLock* const made = new (place) ThreadLock;
        CHECK_EQ(made->TimesHeld(), 0u);
        std::size_t zero = 0, leftAlone = 0;
        for (std::size_t i = 0; i < sizeof(place); ++i)
        {
            zero += bytes[i] == 0;
            leftAlone += bytes[i] == before;
        }
        CHECK_EQ(zero + leftAlone, sizeof(place));
        CHECK(leftAlone <= BETWEEN);
    }

    void* const memory = std::calloc(1, sizeof(ThreadLock));
    REQUIRE(memory != nullptr);
    ThreadLock& zeros = *static_cast<ThreadLock*>(memory);
    zeros.lock();
    CHECK_EQ(zeros.TimesHeld(), 1u);
    std::thread other([&zeros] { const std::lock_guard<ThreadLock> held(zeros); });
    zeros.unlock();
    other.join();
    std::memset(memory, 0, sizeof(ThreadLock));
    zeros.lock();
    zeros.unlock();
    std::free(memory);
}

TEST_CASE("threads: its holder may lock again, and only the last unlock lets others in")
{
    ThreadLock lock;
    CHECK_EQ(lock.TimesHeld(), 0u);
    for (std::uint32_t i = 1; i <= 5; ++i)
    {
        lock.lock();
        CHECK_EQ(lock.TimesHeld(), i);
    }
    std::uint32_t seen = 99;
    bool isIn = false; // Only touched by who holds the lock.
    std::thread other(
        [&]
        {
            seen = lock.TimesHeld(); // Somebody else holds it.
            const std::lock_guard<ThreadLock> held(lock);
            isIn = true;
        });
    for (std::uint32_t i = 5; i-- > 1;)
    {
        lock.unlock();
        CHECK_EQ(lock.TimesHeld(), i);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(!isIn);
    }
    lock.unlock();
    CHECK_EQ(lock.TimesHeld(), 0u);
    other.join();
    CHECK_EQ(seen, 0u);
    CHECK(isIn);
}

TEST_CASE("threads: a signal counts up to its highest value")
{
    Signal signal(2, 3);
    CHECK_EQ(signal.Count(), 2u);
    CHECK(signal.Give());
    CHECK(!signal.Give());
    CHECK_EQ(signal.Count(), 3u);
    CHECK(signal.Try());
    signal.Wait();
    CHECK(signal.WaitAtMost(0));
    CHECK_EQ(signal.Count(), 0u);
    CHECK(!signal.Try());
    CHECK(!signal.WaitAtMost(0));
    CHECK_EQ(signal.Count(), 0u);

    CHECK_EQ(Signal(9, 4).Count(), 4u);
    CHECK_EQ(Signal(9, 0).Count(), 1u);
    Signal one;
    CHECK(one.Give());
    CHECK(!one.Give());
    Signal many(0xffffffffu, 0xffffffffu);
    CHECK(!many.Give());
    CHECK(many.Try());
    CHECK_EQ(many.Count(), 0xfffffffeu);
}

TEST_CASE("threads: a wait gives up when it is time, never earlier, and leaves nothing behind")
{
    Signal signal;
    for (const std::uint32_t patience : {1u, 3u, 20u})
    {
        const auto from = std::chrono::steady_clock::now();
        errno = 77;
        CHECK(!signal.WaitAtMost(patience));
        CHECK_EQ(errno, 77);
        CHECK(Milliseconds(from) >= patience);
    }
    CHECK_EQ(signal.Count(), 0u);
    CHECK(signal.Give());
    CHECK_EQ(signal.Count(), 1u);

    // One that is woken does not wait until the end.
    Signal other;
    const auto from = std::chrono::steady_clock::now();
    std::thread giver(
        [&other]
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            other.Give();
        });
    CHECK(other.WaitAtMost(0xffffffffu)); // As long as there is.
    CHECK(Milliseconds(from) < 60000);
    giver.join();
}

// The four of THREADS.md, in short. threads_trials does them in full.
TEST_CASE("threads (1): threads that lock, sometimes three deep, and count in a plain number")
{
    CHECK(trials::Counts<ThreadLock>(8, 20000, 3));
    CHECK(trials::Counts<ThreadLock>(2, 100000, 3));
    CHECK(trials::Counts<trials::SleepLock>(8, 20000, 1));
    CHECK(trials::Counts<trials::SleepLock>(2, 100000, 1));
}

TEST_CASE("threads: everyone who sleeps for a lock wakes")
{
    CHECK(trials::WakesAll<ThreadLock>(6, 50));
    CHECK(trials::WakesAll<trials::SleepLock>(6, 50));
}

TEST_CASE("threads (2): work in a list with a signal, and it always ends") { CHECK(trials::HandsOver(100000)); }

TEST_CASE("threads (3): a signal is thrown away right after the wait") { CHECK(trials::ThrownAway(20000)); }

TEST_CASE("threads (4): a hundred that give up while signals come: none is lost and none is taken twice")
{
    CHECK(trials::Impatient(100, 1000, 1));
    CHECK(trials::Impatient(100, 1000, 20));
}

TEST_CASE("threads: what was written before a signal is seen after the wait") { CHECK(trials::TakeTurns(20000)); }

TEST_CASE("threads: a signal at the highest value hands over as well") { CHECK(trials::GivenAtTheTop(300000)); }

TEST_CASE("threads: everyone who sleeps on one signal wakes") { CHECK(trials::AllWake(8, 5000)); }
