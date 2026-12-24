// Jolt Physics keeps an allocator, a factory and its types for the whole program. This starts them.
#ifndef SEPTIM_JOLT_START_H
#define SEPTIM_JOLT_START_H

namespace septim
{
namespace jolt
{
// Before anything else of Jolt. From any thread, as often as you like. A program that started Jolt itself keeps what it
// has.
void Start();
} // namespace jolt
} // namespace septim

#endif
