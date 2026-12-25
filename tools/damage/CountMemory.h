// How much memory this program holds.
#ifndef SEPTIM_DAMAGE_COUNT_MEMORY_H
#define SEPTIM_DAMAGE_COUNT_MEMORY_H

#include <cstddef>

namespace damage
{
// Counts from here on.
void BeginMemory();
// The most that was held at one moment since then, in bytes, above what was held at the begin. What was asked for and
// refused counts as if it had been given.
std::size_t MostMemory();
} // namespace damage

#endif
