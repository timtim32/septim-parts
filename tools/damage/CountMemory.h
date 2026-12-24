// How much memory this program asked for.
#ifndef SEPTIM_DAMAGE_COUNT_MEMORY_H
#define SEPTIM_DAMAGE_COUNT_MEMORY_H

#include <cstddef>

namespace damage
{
// In bytes, since the last call. What was given back counts too, and so does what was refused.
std::size_t MemoryAsked();
} // namespace damage

#endif
