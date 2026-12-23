// The particles of one system of one copy, and all that is done with them. Copy.cpp hands them to the game.
#ifndef SEPTIM_PARTICLES_SYSTEM_H
#define SEPTIM_PARTICLES_SYSTEM_H

#include "Geometry.h"
#include "Random.h"
#include "septim/particles/Effect.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace septim::particles::detail
{
// Where a node is at the begin and at the end of a step, in the space the particles are kept in.
struct Moving
{
    Place from, to;

    // Where a point of the node is, by default the node itself.
    Vec3 At(double part, const Vec3& point = Vec3()) const;
    // A direction of the node. When it turns right around within a step there is no way between; then the end counts.
    Vec3 Direction(const Vec3& d, double part) const;
};

// A rule that changes the speed, made ready for one step.
struct Force
{
    enum class Kind
    {
        Along,  // A pull along an axis,
        Toward, // or toward a node.
        Drag,
        PushPoint,
        PushLine,
        PushPlane
    };
    Kind kind = Kind::Along;
    PushDecay decayType = PushDecay::None;
    Moving node;
    Vec3 axis;                 // In the space of the node.
    double strength = 0;       // Speed per second. For a drag, how fast the speed fades.
    double decay = 0;          // Of a pull by the unit of length; of a push a distance.
    double range = 0, end = 0; // Of a drag.
    double kick = 0;           // Of the turbulence: speed in a step of 1/60 s, at most.
};

struct Wall
{
    const Bounce* about = nullptr;
    Moving node;
    float halfWidth = 0, halfHeight = 0;
};

struct System
{
    const SystemDescription* about = nullptr;

    SystemNow now;
    std::shared_ptr<const Timeline> births;
    double moment = 0;
    std::uint64_t seed = 0, number = 0; // `number`: of the next particle.
    Random chance{0, 0};                // For what is not about one particle from its birth.

    // The particles, in the order of their births. Their places are in the world, seen from `anchor`, or in the space
    // of the system.
    std::size_t living = 0;
    std::vector<float> x, y, z, vx, vy, vz, age, life, size, angle, turning;
    std::vector<std::uint8_t> generation;
    std::vector<double> ends; // Working memory: when in this step a place comes free. The first `waiting` count.
    std::size_t waiting = 0;

    double anchor[3] = {0, 0, 0};
    Place world; // Of the system, after the last step.
    // After the last step: the source, the model, and the node of each rule. In the world or in the system.
    std::vector<Place> before;
    std::vector<Line> linesBefore; // In the model.
    bool placed = false;           // Whether the last three are filled.
    std::optional<Bounds> box;

    // Which rules are on in this step. The last of a kind counts, except for those that change the speed: these add up.
    bool dies = false, moves = false;
    const Turn* turn = nullptr;
    const GrowAndShrink* grow = nullptr;
    const ColourOverLife* colours = nullptr;
    const LeaveOthers* others = nullptr;
    std::vector<float> fades; // For each drag among the rules, how fast the speed fades at full strength.
    std::vector<Force> forces;
    std::vector<Wall> walls;
    Vec3 steady;  // Speed per second that is the same everywhere: the wind.
    Vec3 carried; // Speed that comes from the carrier.
    Moving source, model;
    float unit = 1;    // A unit of the model in the space the particles are kept in.
    bool fine = false; // Whether a long step must be taken in pieces.

    void Prepare(const SystemDescription& description, std::shared_ptr<const Timeline> timeline, std::uint64_t mixed);
    void Step(const StepInput& input);
    void Reset();
    void At(std::size_t i, double (&place)[3]) const;
    float HalfSide(std::size_t i) const;
    Colour ColourOf(std::size_t i) const;
    Particle Look(std::size_t i) const;

    // Before a step.
    void Repair();
    void Ready(const StepInput& input, double seconds);
    void MoveAnchor(const Place& to);
    void AddRule(std::size_t rule, const Moving& node, const Vec3& wind);

    // Movement, in Forces.cpp. `from` is the moment in the step where it begins, and `whole` how long the step is.
    void Advance(std::size_t first, std::size_t last, double from, double seconds, double whole);
    void Drift(std::size_t first, std::size_t last, float seconds, double part);
    void Hit(std::size_t i, float seconds, double part);
    void Push(const Force& force, std::size_t first, std::size_t last, double seconds, double part);

    // Births and ends, in Births.cpp.
    void Bear(double seconds, double longest);
    double Birth(double at, double seconds, double& alive);
    bool BirthPlace(Random& random, double part, Vec3& place, Vec3& direction) const;
    bool BirthOnMesh(const Mesh& mesh, Random& random, Vec3& place, Vec3& direction) const;
    void End(float seconds);
    void EndAndLeave(double seconds);
    void Leave(std::size_t i, double at, double seconds, int& budget);
    void Remove(std::size_t kept, std::size_t i);
    void Measure();
};
} // namespace septim::particles::detail

#endif
