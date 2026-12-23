#include "Random.h"

namespace septim::trees::detail
{
Random::Random(std::uint32_t seed)
{
    // Measured: seed 1 gives the tree of seed 1200. A state of 0 would stay 0 for ever, so it gets the same.
    m_state = seed % RANGE;
    if (m_state <= 1)
        m_state = 1200;
    for (std::uint32_t& place : m_table)
        place = Step();
}

double Random::Next()
{
    const auto index = static_cast<std::uint32_t>(std::uint64_t{Step()} * PLACES / RANGE);
    const std::uint32_t result = m_table[index];
    m_table[index] = Step();
    return static_cast<double>(result) / RANGE;
}

std::uint32_t Random::Step()
{
    m_state = static_cast<std::uint32_t>(std::uint64_t{m_state} * 16807 % RANGE);
    return m_state;
}
} // namespace septim::trees::detail
