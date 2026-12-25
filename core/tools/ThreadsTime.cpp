// threads_time: what a lock and a signal cost, beside those of the standard library.
#include "../src/SleepLock.h"
#include "septim/core/Threads.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

using namespace septim::core;

namespace
{
double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The best of five, for each round.
template <class Work> void Time(const char* what, std::uint32_t rounds, Work work)
{
    double best = 1e9;
    for (int i = 0; i < 5; ++i)
    {
        const double begin = Now();
        work(rounds);
        best = std::min(best, (Now() - begin) / rounds);
    }
    std::printf("%-52s %9.1f ns\n", what, best * 1e9);
}

class SleepLock
{
public:
    void lock() noexcept { detail::Take(m_lock); }
    void unlock() noexcept { detail::Leave(m_lock); }

private:
    std::atomic<std::uint32_t> m_lock{0};
};

// What the standard library offers instead of a signal.
class PlainSignal
{
public:
    void Give()
    {
        {
            const std::lock_guard<std::mutex> held(m_mutex);
            m_isGiven = true;
        }
        m_given.notify_one();
    }
    void Wait()
    {
        std::unique_lock<std::mutex> held(m_mutex);
        m_given.wait(held, [this] { return m_isGiven; });
        m_isGiven = false;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_given;
    bool m_isGiven = false;
};

volatile std::uint32_t g_work = 0;
void Work(int steps)
{
    for (int i = 0; i < steps; ++i)
        g_work = 1;
}

// Four threads that all want the lock, for a very short time, and do something else in between.
template <class Lock> void Wanted(std::uint32_t rounds, int between)
{
    Lock lock;
    std::uint64_t number = 0;
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i)
        threads.emplace_back(
            [&]
            {
                for (std::uint32_t round = 0; round < rounds / 4; ++round)
                {
                    lock.lock();
                    ++number;
                    lock.unlock();
                    for (int step = 0; step < between; ++step)
                        detail::Pause();
                }
            });
    for (std::thread& thread : threads)
        thread.join();
    if (number != rounds / 4 * 4)
        std::puts("WRONG: the lock let two in at once");
}

template <class Lock> void Locks(const char* name)
{
    std::printf("%s\n", name);
    Time("  free: lock and unlock", 20000000,
         [](std::uint32_t rounds)
         {
             static Lock lock;
             for (std::uint32_t i = 0; i < rounds; ++i)
             {
                 lock.lock();
                 Work(1);
                 lock.unlock();
             }
         });
    Time("  4 threads want it all the time, each time", 2000000, [](std::uint32_t rounds) { Wanted<Lock>(rounds, 0); });
    Time("  4 threads, with something else in between", 2000000,
         [](std::uint32_t rounds) { Wanted<Lock>(rounds, 20); });
}

template <class Kind> void Signals(const char* name)
{
    std::printf("%s\n", name);
    Time("  give and wait, nobody sleeps", 10000000,
         [](std::uint32_t rounds)
         {
             Kind signal;
             for (std::uint32_t i = 0; i < rounds; ++i)
             {
                 signal.Give();
                 signal.Wait();
             }
         });
    Time("  two threads that wake each other, there and back", 200000,
         [](std::uint32_t rounds)
         {
             Kind here, there;
             std::thread other(
                 [&]
                 {
                     for (std::uint32_t i = 0; i < rounds; ++i)
                     {
                         there.Wait();
                         here.Give();
                     }
                 });
             for (std::uint32_t i = 0; i < rounds; ++i)
             {
                 there.Give();
                 here.Wait();
             }
             other.join();
         });
}
} // namespace

int main()
{
    Locks<ThreadLock>("ThreadLock");
    ThreadLock held;
    held.lock();
    Time("  locked by its holder: once more, and unlock", 20000000,
         [&held](std::uint32_t rounds)
         {
             for (std::uint32_t i = 0; i < rounds; ++i)
             {
                 held.lock();
                 Work(1);
                 held.unlock();
             }
         });
    held.unlock();
    Locks<SleepLock>("The lock of Linux, that is held once");
    Locks<std::mutex>("std::mutex");
    Locks<std::recursive_mutex>("std::recursive_mutex");
    Signals<Signal>("Signal");
    Signals<PlainSignal>("std::mutex and std::condition_variable");
    return 0;
}
