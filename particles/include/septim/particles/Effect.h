// An effect that was checked and is ready to be copied, and one running copy of it.
//
//     std::shared_ptr<const Effect> effect = Effect::Make(description, error);   // once per model
//     std::optional<Copy> copy = Copy::Make(effect, seed, error);                // once per place in the world
//     copy->Step({seconds, whereTheModelIs});                                    // each frame
//     copy->Write(system, memory);                                               // what to draw
#ifndef SEPTIM_PARTICLES_EFFECT_H
#define SEPTIM_PARTICLES_EFFECT_H

#include "septim/particles/Description.h"
#include "septim/particles/Timeline.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace septim::particles
{
namespace detail
{
struct System;
}

constexpr int MOST_ROOM = 100000;           // In one system.
constexpr int MOST_ROOM_TOGETHER = 1000000; // In one effect.
constexpr std::size_t MOST_SYSTEMS = 1000;

// Never changes after it is made. All copies share it.
class Effect
{
public:
    // Gives nothing and fills `error` when the description holds something that cannot be: a value that is not a
    // number, a round without a length, too much room. A system without room or life is allowed and stays empty.
    static std::shared_ptr<const Effect> Make(Description description, std::string& error) noexcept;

    const Description& Data() const { return data; }
    const std::shared_ptr<const Timeline>& Births(std::size_t system) const { return timelines[system]; }
    // How long the effect lasts: its longest life after its last birth. Infinite when births repeat.
    double Length() const;

private:
    Description data;
    std::vector<std::shared_ptr<const Timeline>> timelines;
};

// What is drawn: a flat square that faces the camera. 36 bytes without gaps, ready for a graphics card.
struct Drawn
{
    float place[3] = {0, 0, 0}; // In the world, less the origin that was asked for.
    float halfSide = 0;
    float angle = 0;                // From -pi to pi.
    float colour[4] = {0, 0, 0, 0}; // With the strength last.
};
static_assert(sizeof(Drawn) == 36, "the game copies this as it is");

struct Bounds
{
    double least[3] = {0, 0, 0}, most[3] = {0, 0, 0}; // In the world. With the pictures, however they are turned.
};

// Everything about one particle, for tests and tools.
struct Particle
{
    double place[3] = {0, 0, 0}; // In the world, as is the velocity.
    Vec3 velocity;
    float halfSide = 0, angle = 0, turning = 0;
    Colour colour;
    float age = 0, life = 0;
};

struct StepInput
{
    // Below 0 the clock went back: all particles are gone, and births go on from the earlier moment.
    double seconds = 0;
    Place model; // Where the model is now. It moved there in a straight line since the last step.
    Vec3 wind;   // Of the weather: its direction in the world, with its strength from 0 to 1 as the length.
};

// What the game may change of one system before any step. It starts as in the description.
struct SystemNow
{
    Place place, sourcePlace; // In the space of the model.
    SourceNumbers source;
    std::vector<RuleNow> rules; // As many as in the description, in the same order.
    std::vector<Line> lines;    // Of a source of lines, in the same way.
    // For this copy alone, on top of the numbers above.
    float speedScale = 1, sizeScale = 1, lifeScale = 1;
};

class Copy
{
public:
    // All memory is asked for here. The same seed and steps give the same particles on every computer.
    static std::optional<Copy> Make(std::shared_ptr<const Effect> of, std::uint64_t seed, std::string& error) noexcept;
    Copy(Copy&&) noexcept;
    Copy& operator=(Copy&&) noexcept;
    ~Copy();

    std::size_t Systems() const;
    SystemNow& Now(std::size_t system);

    // Every system starts with the births of its description, at their begin. This gives it another timeline, from a
    // moment in it, or none: then no particles are born and what lives goes on.
    void Play(std::size_t system, std::shared_ptr<const Timeline> births, double moment);
    void Stop(std::size_t system) { Play(system, nullptr, 0); }

    // All particles are gone. Births go on where they are: a burst that is halfway gives its other half, and one that
    // has finished stays silent until Play.
    void Reset();

    void Step(const StepInput& input) noexcept;
    // One system alone. Different systems may be stepped on different threads at the same time.
    void Step(std::size_t system, const StepInput& input) noexcept;

    std::size_t Living(std::size_t system) const;
    // Nothing when no particle lives.
    std::optional<Bounds> BoundsOf(std::size_t system) const;
    // Writes Living(system) entries, in the order in which the particles were born, into memory of the game's own. So a
    // frame that is still being drawn stays as it is while the next one is made. `origin` is taken off every place:
    // near the camera, numbers of 32 bits are finer than at the edge of the world.
    void Write(std::size_t system, Drawn* out, const double (&origin)[3]) const noexcept;
    void Write(std::size_t system, Drawn* out) const noexcept;
    Particle Look(std::size_t system, std::size_t particle) const;

private:
    Copy();
    std::shared_ptr<const Effect> effect;
    std::vector<detail::System> systems;
};
} // namespace septim::particles

#endif
