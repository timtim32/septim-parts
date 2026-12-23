// The random numbers that a tree grows from. trees/GROWING.md says how they were found.
//
// The "minimal standard" generator of Park and Miller (Random number generators: good ones are hard to find, 1988),
// shuffled through a table: one step of it chooses a place, the number there is the result, and the next step takes
// that place. Both are described in public; this is our own code.
#ifndef SEPTIM_TREES_RANDOM_H
#define SEPTIM_TREES_RANDOM_H

#include <array>
#include <cstdint>

namespace septim::trees::detail
{
class Random
{
public:
    explicit Random(std::uint32_t seed);

    // From 0 to 1, without either.
    double Next();

    // From -1 to 1, without either.
    double NextAround() { return 2 * Next() - 1; }

private:
    static constexpr std::uint32_t RANGE = 2147483647; // A prime number, 2 to the power 31, less 1.
    static constexpr std::uint32_t PLACES = 128;

    std::uint32_t Step();

    std::uint32_t m_state;
    std::array<std::uint32_t, PLACES> m_table;
};
} // namespace septim::trees::detail

#endif
