// Random numbers of our own: SplitMix64, by Sebastiano Vigna, from its public description
// (https://prng.di.unimi.it/splitmix64.c, in the public domain).
#ifndef SEPTIM_PARTICLES_RANDOM_H
#define SEPTIM_PARTICLES_RANDOM_H

#include <cstdint>

namespace septim::particles::detail
{
inline std::uint64_t Mixed(std::uint64_t x)
{
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

class Random
{
public:
    // A sequence for each thing with a number, such as a particle: what one uses does not change what the next gets.
    Random(std::uint64_t seed, std::uint64_t number) : state(Mixed(seed + 0x9e3779b97f4a7c15ULL) + Mixed(~number)) {}

    // Evenly from 0 up to 1, 1 not included.
    double Next()
    {
        state += 0x9e3779b97f4a7c15ULL;
        return static_cast<double>(Mixed(state) >> 11) * (1.0 / 9007199254740992.0);
    }
    // Evenly between middle - spread and middle + spread.
    double Around(double middle, double spread) { return middle + spread * (2 * Next() - 1); }

private:
    std::uint64_t state;
};
} // namespace septim::particles::detail

#endif
