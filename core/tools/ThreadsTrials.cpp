// threads_trials [TIMES]: the trials of core/THREADS.md in full, so many times over. Once is ten million rounds with a
// lock and a million of each kind with signals. A trial that stands still for four minutes ends the program.
#include "../tests/ThreadTrials.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

using septim::core::ThreadLock;

namespace
{
template <class Trial> bool Do(const char* what, Trial trial)
{
    const auto from = std::chrono::steady_clock::now();
    const bool good = trial();
    std::printf("%-66s %6.1f s  %s\n", what,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(),
                good ? "good" : "WRONG");
    std::fflush(stdout);
    return good;
}
} // namespace

int main(int count, char** arguments)
{
    const int times = count > 1 ? std::atoi(arguments[1]) : 1;
    bool good = times > 0;
    for (int i = 0; i < times; ++i)
    {
        good &= Do("1. 8 threads lock up to 3 deep, 10 million rounds",
                   [] { return trials::Counts<ThreadLock>(8, 1250000, 3); });
        good &= Do("   the lock of Linux, not deep", [] { return trials::Counts<trials::SleepLock>(8, 1250000, 1); });
        good &=
            Do("   7 threads sleep for one lock, 1,000 times", [] { return trials::WakesAll<ThreadLock>(7, 1000); });
        good &= Do("   the same with the lock of Linux", [] { return trials::WakesAll<trials::SleepLock>(7, 1000); });
        good &= Do("2. work in a list, a million", [] { return trials::HandsOver(1000000); });
        good &=
            Do("3. a signal thrown away for each piece of work, a million", [] { return trials::ThrownAway(1000000); });
        good &= Do("4. 100 threads that give up, 20,000 signals, highest value 1",
                   [] { return trials::Impatient(100, 20000, 1); });
        good &= Do("   the same, highest value 20", [] { return trials::Impatient(100, 20000, 20); });
        good &= Do("two threads that take turns, a million", [] { return trials::TakeTurns(1000000); });
        good &= Do("given at the highest value, a million", [] { return trials::GivenAtTheTop(1000000); });
        good &= Do("8 threads sleep on one signal, 2 give, 1.6 million", [] { return trials::AllWake(8, 200000); });
    }
    std::puts(good ? "All good." : "NOT all good.");
    return good ? 0 : 1;
}
