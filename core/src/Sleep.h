// Sleeping until a number in memory changes, with what each system offers for that. Only for the locks and signals of
// the core.
#ifndef SEPTIM_CORE_SLEEP_H
#define SEPTIM_CORE_SLEEP_H

#include <cstdint>

namespace septim
{
namespace core
{
namespace detail
{
// Sleeps while the 32-bit number at `place` is `value`. The system looks at the number and falls asleep in one go as
// seen by WakeOne: who changes the number and then calls WakeOne wakes a sleeper that saw the old value, or it does not
// fall asleep. May come back for no reason, so look again. Keeps errno.
void SleepWhile(const void* place, std::uint32_t value) noexcept;
// The same for at most so many nanoseconds, above 0.
void SleepWhile(const void* place, std::uint32_t value, std::uint64_t nanoseconds) noexcept;
// Wakes one thread that sleeps on `place`, if there is one. Uses only the address: the memory may be gone by now, or be
// something else, which then wakes for no reason at most. Keeps errno.
void WakeOne(const void* place) noexcept;

// Tells the processor that this thread is only looking whether something changed.
void Pause() noexcept;
} // namespace detail
} // namespace core
} // namespace septim

#endif
