// Made-up effects for the tests.
#ifndef SEPTIM_PARTICLES_TESTS_MADE_H
#define SEPTIM_PARTICLES_TESTS_MADE_H

#include "septim/particles/Effect.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace made
{
using namespace septim::particles;

// A point that gives 20 particles a second, straight up with 100 a second, for 2 seconds each.
inline SystemDescription Plain()
{
    SystemDescription s;
    s.name = "plain";
    s.room = 200;
    s.source.shape = Box();
    s.source.numbers.speed = 100;
    s.source.numbers.size = 10;
    s.source.numbers.life = 2;
    s.births.aSecond = {{0, 20}};
    s.births.birthSwitch = {{0, 1}, {1, 0}};
    s.rules = {{EndOfLife(), {}}, {Move(), {}}};
    return s;
}

// Everything by chance that a source can have, with a pull toward a node.
inline SystemDescription Lively()
{
    SystemDescription s = Plain();
    s.name = "lively";
    s.source.shape = Cylinder{20, 40};
    s.source.numbers.speedVariation = 60;
    s.source.numbers.angleFromUpVariation = 0.5f;
    s.source.numbers.angleAroundVariation = 3;
    s.source.numbers.sizeVariation = 3;
    s.source.numbers.lifeVariation = 1;
    Rule pull{Pull{{0, 0, 1}, 0.01f, true}, {}};
    pull.start.strength = 100;
    pull.start.place.at[2] = 150;
    s.rules = {{EndOfLife(), {}},
               {ColourOverLife{{{0, {1, 0, 0, 1}}, {0.5f, {0, 1, 0, 0.5f}}, {1, {0, 0, 1, 0}}}}, {}},
               {GrowAndShrink{0.2f, 0.5f}, {}},
               {Turn{1, 0.5f, 0, 3, true}, {}},
               pull,
               {Move(), {}}};
    return s;
}

inline std::optional<Copy> CopyOf(std::vector<SystemDescription> systems, std::uint64_t seed = 1)
{
    std::string error;
    Description d;
    d.systems = std::move(systems);
    const std::shared_ptr<const Effect> effect = Effect::Make(std::move(d), error);
    return effect ? Copy::Make(effect, seed, error) : std::nullopt;
}

inline StepInput For(double seconds)
{
    StepInput input;
    input.seconds = seconds;
    return input;
}

inline void Run(Copy& copy, double seconds, int rate)
{
    const int steps = static_cast<int>(seconds * rate + 0.5);
    for (int i = 0; i < steps; ++i)
        copy.Step(For(1.0 / rate));
}
} // namespace made

#endif
