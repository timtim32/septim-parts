// The trials of core/THREADS.md for locks and signals, and three of our own. The tests do them in short, and the
// program threads_trials does them for as long as you like. Each says whether it went well, and ends the program when
// it stands still.
#ifndef SEPTIM_CORE_THREAD_TRIALS_H
#define SEPTIM_CORE_THREAD_TRIALS_H

#include "../src/SleepLock.h"
#include "septim/core/Threads.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <random>
#include <thread>
#include <utility>
#include <vector>

namespace trials
{
using septim::core::Signal;
using septim::core::ThreadLock;

// Ends the program when a trial takes this long: then a thread sleeps that nobody will wake. With the tools of the
// standard library, because those of our own are on trial.
class Watch
{
public:
    explicit Watch(const char* what, std::chrono::seconds most = std::chrono::seconds(240))
        : m_thread(
              [this, what, most]
              {
                  std::unique_lock<std::mutex> lock(m_mutex);
                  if (m_ends.wait_for(lock, most, [this] { return m_isOver; }))
                      return;
                  std::printf("FAIL it stands still: %s\n", what);
                  std::fflush(stdout);
                  std::_Exit(1);
              })
    {
    }
    ~Watch()
    {
        {
            const std::lock_guard<std::mutex> lock(m_mutex);
            m_isOver = true;
        }
        m_ends.notify_one();
        m_thread.join();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_ends;
    bool m_isOver = false;
    std::thread m_thread;
};

template <class Work> void Together(unsigned threads, Work work)
{
    std::vector<std::thread> all;
    for (unsigned i = 0; i < threads; ++i)
        all.emplace_back([&work, i] { work(i); });
    for (std::thread& thread : all)
        thread.join();
}

// The lock that Linux uses, tried on every system.
class SleepLock
{
public:
    void lock() noexcept { septim::core::detail::Take(m_lock); }
    void unlock() noexcept { septim::core::detail::Leave(m_lock); }

private:
    std::atomic<std::uint32_t> m_lock{0};
};

// 1. Threads that lock, sometimes `deepest` deep, and count in a plain number.
template <class Lock> bool Counts(unsigned threads, std::uint64_t rounds, unsigned deepest)
{
    const Watch watch("threads that lock and count");
    Lock lock;
    std::uint64_t number = 0;
    Together(threads,
             [&](unsigned me)
             {
                 std::minstd_rand random(me + 1);
                 for (std::uint64_t i = 0; i < rounds; ++i)
                 {
                     const unsigned deep = random() % 4 == 0 ? 1 + static_cast<unsigned>(random()) % deepest : 1;
                     for (unsigned d = 0; d < deep; ++d)
                         lock.lock();
                     ++number;
                     for (unsigned d = 0; d < deep; ++d)
                         lock.unlock();
                 }
             });
    return number == rounds * threads;
}

// A lock that is held so long that the others really fall asleep, all of them at once. Each has to be woken again.
template <class Lock> bool WakesAll(unsigned threads, std::uint32_t rounds)
{
    const Watch watch("threads that sleep for a lock", std::chrono::seconds(60));
    Lock lock;
    std::uint64_t number = 0;
    for (std::uint32_t round = 0; round < rounds; ++round)
    {
        lock.lock();
        std::atomic<unsigned> here{0};
        std::vector<std::thread> all;
        for (unsigned i = 0; i < threads; ++i)
            all.emplace_back(
                [&]
                {
                    ++here;
                    lock.lock();
                    ++number;
                    lock.unlock();
                });
        while (here < threads)
            std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        lock.unlock(); // And nobody comes after them who could wake one that was forgotten.
        for (std::thread& thread : all)
            thread.join();
    }
    return number == std::uint64_t{threads} * rounds;
}

// 2. One thread puts work in a list and signals, one takes out all there is. Highest value 1, without a pause.
inline bool HandsOver(std::uint32_t rounds)
{
    const Watch watch("work in a list");
    ThreadLock lock;
    std::vector<std::uint32_t> list;
    Signal signal;
    bool good = true;
    std::thread taker(
        [&]
        {
            std::vector<std::uint32_t> mine;
            for (std::uint32_t next = 0; next < rounds;)
            {
                signal.Wait();
                {
                    const std::lock_guard<ThreadLock> held(lock);
                    mine.swap(list);
                }
                for (const std::uint32_t work : mine)
                    good = work == next++ && good;
                mine.clear();
            }
        });
    for (std::uint32_t i = 0; i < rounds; ++i)
    {
        {
            const std::lock_guard<ThreadLock> held(lock);
            list.push_back(i);
        }
        signal.Give();
    }
    taker.join();
    return good;
}

// 3. A signal made and thrown away for each piece of work, the moment the wait came back. Each place is filled with
// letters then, and nobody may write there any more. Half of them come from the heap, so that a checker sees what is
// touched too late.
inline bool ThrownAway(std::uint32_t rounds)
{
    const Watch watch("signals that are thrown away");
    struct Work
    {
        Signal* done = nullptr;
        std::uint32_t number = 0;
    } work;
    Signal begins;
    std::thread worker(
        [&]
        {
            for (std::uint32_t i = 0; i < rounds; ++i)
            {
                begins.Wait();
                ++work.number;
                work.done->Give(); // Everything here may be other work by now.
            }
        });

    constexpr std::size_t PLACES = 8;
    alignas(Signal) unsigned char places[PLACES][sizeof(Signal)];
    std::memset(places, 'x', sizeof(places));
    bool good = true;
    for (std::uint32_t i = 0; i < rounds; ++i)
    {
        unsigned char* const place = places[i / 2 % PLACES];
        for (std::size_t at = 0; at < sizeof(Signal); ++at)
            good = place[at] == 'x' && good;
        const bool isOnHeap = i % 2 == 0;
        Signal* const signal = isOnHeap ? new Signal() : new (place) Signal();
        work.done = signal;
        begins.Give();
        // Who sleeps comes back long after the other one is done. Half of them stay awake, so that the signal is gone
        // while the other thread may still be in Give.
        if (i % 4 < 2)
            signal->Wait();
        else
            for (int looks = 0; !signal->Try(); ++looks)
                if (looks > 10000)
                    std::this_thread::yield();
        good = work.number == i + 1 && good;
        if (isOnHeap)
            delete signal;
        else
        {
            signal->~Signal();
            std::memset(place, 'x', sizeof(Signal));
        }
    }
    worker.join();
    return good;
}

// 4. Threads that wait at most a millisecond while signals come. What was taken and what is left is what was given.
inline bool Impatient(unsigned threads, std::uint32_t gives, std::uint32_t most)
{
    const Watch watch("threads that give up");
    Signal signal(0, most);
    std::atomic<bool> isOver{false};
    std::atomic<std::uint64_t> taken{0};
    std::uint64_t given = 0;
    std::thread giver(
        [&]
        {
            std::minstd_rand random(7);
            for (std::uint32_t i = 0; i < gives; ++i)
            {
                given += signal.Give() ? 1 : 0;
                if (random() % 8 == 0) // About as long as the others have patience.
                    std::this_thread::sleep_for(std::chrono::microseconds(random() % 1200));
            }
            isOver = true;
        });
    Together(threads,
             [&](unsigned)
             {
                 std::uint64_t mine = 0;
                 while (!isOver)
                     mine += signal.WaitAtMost(1) ? 1 : 0;
                 taken += mine;
             });
    giver.join();
    return taken + signal.Count() == given && signal.Count() <= most;
}

// Two threads that take turns, with nothing but the signals to hand over a plain number.
inline bool TakeTurns(std::uint32_t rounds)
{
    const Watch watch("two threads that take turns");
    Signal here, there;
    std::uint32_t number = 0;
    bool good = true;
    std::thread other(
        [&]
        {
            for (std::uint32_t i = 0; i < rounds; ++i)
            {
                there.Wait();
                ++number;
                here.Give();
            }
        });
    for (std::uint32_t i = 0; i < rounds; ++i)
    {
        ++number;
        there.Give();
        here.Wait();
        good = number == 2 * (i + 1) && good;
    }
    other.join();
    return good;
}

// The signal is there already when one thread puts down work and gives it, while another one takes it. Either that one
// sees the work, or the signal is there again afterwards. If both fail, the work waits for ever.
inline bool GivenAtTheTop(std::uint32_t rounds)
{
    const Watch watch("signals given at the highest value");
    struct Round
    {
        Signal signal{1, 1};
        std::atomic<bool> hasWork{false};
        bool wasSeen = false;
    };
    const std::unique_ptr<Round[]> all(new Round[rounds]);
    std::atomic<std::uint32_t> at[2] = {{0}, {0}};
    Together(2,
             [&](unsigned me)
             {
                 for (std::uint32_t i = 0; i < rounds; ++i)
                 {
                     at[me] = i + 1;
                     for (int looks = 0; at[1 - me] < i + 1; ++looks) // Both begin a round together.
                         if (looks > 1000)
                             std::this_thread::yield();
                     Round& round = all[i];
                     if (me == 0)
                     {
                         round.hasWork.store(true, std::memory_order_relaxed);
                         round.signal.Give();
                     }
                     else
                     {
                         round.signal.Wait();
                         round.wasSeen = round.hasWork.load(std::memory_order_relaxed);
                     }
                 }
             });
    bool good = true;
    for (std::uint32_t i = 0; i < rounds; ++i)
        good = (all[i].wasSeen || all[i].signal.Count() == 1) && good;
    return good;
}

// Several sleep on one signal and several give: everyone comes back exactly once for each that was given.
inline bool AllWake(unsigned threads, std::uint32_t rounds)
{
    const Watch watch("several that sleep on one signal");
    Signal signal(0, threads * rounds);
    std::atomic<std::uint32_t> woken{0};
    std::thread giver(
        [&]
        {
            Together(2,
                     [&](unsigned)
                     {
                         for (std::uint32_t i = 0; i < threads * rounds / 2; ++i)
                             signal.Give();
                     });
        });
    Together(threads,
             [&](unsigned)
             {
                 for (std::uint32_t i = 0; i < rounds; ++i)
                 {
                     signal.Wait();
                     ++woken;
                 }
             });
    giver.join();
    return woken == threads * rounds && signal.Count() == 0;
}
} // namespace trials

#endif
