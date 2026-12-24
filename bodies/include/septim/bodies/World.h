// The world of loose things. The game puts bodies in it, asks for steps of a 60th of a second, and reads where they
// are.
//
// Lengths are game units, 70 to a metre; speeds are units a second, spins radians a second; z is up. Weights have the
// unit of the files: only how they compare matters.
//
// One thread changes a world or lets it step. Between steps any number of threads may read.
#ifndef SEPTIM_BODIES_WORLD_H
#define SEPTIM_BODIES_WORLD_H

#include "septim/bodies/Shape.h"

namespace JPH
{
class JobSystem;
class PhysicsSystem;
} // namespace JPH

namespace septim
{
namespace bodies
{
constexpr float STEP = 1.0f / 60.0f; // Seconds. There is no other step.

struct Settings
{
    float unit = 1.0f / 70.0f; // One game unit in metres.
    Vec gravity{0, 0, -515};

    // Room that is taken at once. When the last two are too small a step says so: then things fell through others.
    std::uint32_t mostBodies = 32768;
    std::uint32_t mostPairs = 32768;   // Bodies that are near each other while one of them moves.
    std::uint32_t mostTouches = 16384; // Bodies that touch.
};

// Which body. It is never used again for another one while the game may still hold it, so an old one finds nothing.
struct BodyId
{
    std::uint32_t value = 0xffffffffu;

    explicit operator bool() const { return value != 0xffffffffu; }
    bool operator==(BodyId other) const { return value == other.value; }
    bool operator!=(BodyId other) const { return value != other.value; }
};

// How soon a body that lies still falls asleep: when it stayed within this way for this long.
struct Rest
{
    float seconds = 1.0f;
    float way = 1.0f;
};

struct Body
{
    Shape shape;
    Place place; // Of the body as its model has it, not of its middle.
    Vec speed;   // Of its middle.
    Vec spin;
    bool awake = false; // What was just loaded sleeps, even when it hangs in the air.

    // 0 never moves. Everything from here to `rest` is only for what has a weight.
    float weight = 0;
    // As the files have them: where its middle is, and how hard it is to turn about that, in weight times square game
    // units, row after row. Without a sensible inertia both come from the shape.
    Vec middle;
    float inertia[9] = {};
    float damping = 0.1f;      // The share of its speed that it loses in a second
    float spinDamping = 0.05f; // and of its spin.
    float topSpeed = 70000;
    float topSpin = 31.4f; // As the files have it. Three times this is really the top, as today.
    Rest rest;

    float friction = 0.3f;
    float bounce = 0.3f;

    std::uint64_t user = 0; // For the game.
};

struct State
{
    BodyId body;
    std::uint64_t user = 0;
    Place place;
    Vec speed;
    Vec spin;
    bool awake = false;
};

// Whether the things that lie on a body notice that it goes. No is for a piece of the world that is let go as a whole.
enum class Others
{
    Wake,
    Sleep,
};

class World
{
public:
    explicit World(const Settings& its = Settings());
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // An invalid one when something in it is not a number or does not go together, and `wrong` says what.
    BodyId Add(const Body& body, std::string* wrong = nullptr);
    void Remove(BodyId body, Others others = Others::Wake);

    // Out of the world: it touches nothing, stays where it is and can be put back. False when it was so already.
    bool TakeOut(BodyId body, Others others = Others::Wake);
    bool PutBack(BodyId body);

    // One step of a 60th of a second. With `workers` it is spread over the threads of the caller; the outcome is the
    // same. False when there was too little room: see Settings.
    bool Step(JPH::JobSystem* workers = nullptr);

    // What moved, woke or fell asleep in the last step.
    const std::vector<State>& Moved() const { return moved; }

    bool Has(BodyId body) const;
    // Of a body that is not there, a state without a body.
    State Read(BodyId body) const;
    // For the picture: where it was a part of the way from the step before (0) to the last one (1).
    Place Between(BodyId body, float share) const;

    // These say no, and change nothing, when the body is not there or something is not a number.

    // There at once. It goes on sleeping or keeps its speed, and is not seen on the way.
    bool Put(BodyId body, const Place& place, Others others = Others::Wake);
    bool SetSpeed(BodyId body, const Vec& speed, const Vec& spin); // Wakes it, unless both are 0.
    bool Wake(BodyId body);
    bool Sleep(BodyId body);
    bool SetWeight(BodyId body, float weight); // Only of what has one, and never 0. It turns as much harder.
    bool SetTopSpeed(BodyId body, float speed, float spin);

    // For what else works on the same world, such as the walking part. Its user data and listeners belong to this part.
    JPH::PhysicsSystem& Physics();
    const JPH::PhysicsSystem& Physics() const;

private:
    struct Inside;
    std::unique_ptr<Inside> inside;
    std::vector<State> moved;
};
} // namespace bodies
} // namespace septim

#endif
