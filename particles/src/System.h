// The particles of one system of one copy, and all that is done with them. Copy.cpp hands them to the game.
#ifndef SEPTIM_PARTICLES_SYSTEM_H
#define SEPTIM_PARTICLES_SYSTEM_H

#include "Geometry.h"
#include "Random.h"
#include "septim/particles/Effect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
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
    Vec3 adds;                 // To the speed, in the step or part of a step that is being worked out.
};

struct Wall
{
    const Bounce* about = nullptr;
    Moving node;
    float halfWidth = 0, halfHeight = 0;
};

// A room full of candles is many systems with a few particles each, and other work has put them out of the nearest
// memory since the last step. So what every step needs stands first and together, and what only a change needs behind
// it.
struct System
{
    const SystemDescription* about = nullptr;

    // The particles, in the order of their births. Their places are in the world, seen from `anchor`, or in the space
    // of the system.
    std::size_t living = 0, room = 0;
    // One row of `room` numbers for each, all in one piece of memory: most systems are small, and a computer fetches
    // one piece much faster than twelve.
    float *x = nullptr, *y = nullptr, *z = nullptr, *vx = nullptr, *vy = nullptr, *vz = nullptr;
    float *age = nullptr, *life = nullptr, *size = nullptr, *angle = nullptr, *turning = nullptr;
    std::uint8_t* generation = nullptr;
    float* rulesBefore = nullptr; // Two for each rule, in the same piece: its strength, and 1 when it was on.

    std::shared_ptr<const Timeline> births;
    double moment = 0;
    // How many are born in the round until a moment: the next step begins where the last one ended.
    double countedAt = std::numeric_limits<double>::quiet_NaN(), counted = 0;

    // Whether the last step changed no place and no rule. While the game changes nothing, the next one has the same.
    bool settled = false;
    bool placed = false; // Whether there was a step at all, so that everything below about the last one is filled.
    bool nodes = false;  // Whether any rule has a node.
    // Which rules are on in this step. The last of a kind counts, except for those that change the speed: these add up.
    bool dies = false, moves = false;
    bool fine = false; // Whether a long step must be taken in pieces.
    float unit = 1;    // A unit of the model in the space the particles are kept in.
    const Turn* turn = nullptr;
    const GrowAndShrink* grow = nullptr;
    const ColourOverLife* colours = nullptr;
    const LeaveOthers* others = nullptr;
    std::vector<Force> forces;
    std::vector<Wall> walls;
    Vec3 steady;  // Speed per second that is the same everywhere: the wind.
    Vec3 carried; // Speed that comes from the carrier.

    double anchor[3] = {0, 0, 0};
    Place world; // Of the system, after the last step.
    std::optional<Bounds> box;

    SystemNow now;
    // As they were in the last step: the model in the world, the system and the source in the model, and the wind.
    Place modelBefore, placeBefore, sourceBefore;
    Vec3 windBefore;

    // For births.
    std::uint64_t seed = 0, number = 0; // `number`: of the next particle.
    Random chance{0, 0};                // For what is not about one particle from its birth.
    Moving source, model;
    std::vector<double> ends; // Working memory: when in this step a place comes free. The first `waiting` count.
    std::size_t waiting = 0;

    // After the last step: the source, the model, and the node of each rule that has one. In the world or in the
    // system, and what they were worked out from: what did not change is not worked out again.
    struct Node
    {
        Place inModel, place;
    };
    std::vector<Node> before;
    std::vector<Line> linesBefore; // In the model.
    std::vector<float> fades;      // For each drag among the rules, how fast the speed fades at full strength.
    std::unique_ptr<float[]> rows;

    void Prepare(const SystemDescription& description, std::shared_ptr<const Timeline> timeline, std::uint64_t mixed);
    void Step(const StepInput& input);
    void Reset();
    void At(std::size_t i, double (&place)[3]) const;
    float HalfSide(std::size_t i) const;
    Colour ColourOf(std::size_t i) const;
    void Write(Drawn* out, const double (&origin)[3]) const;
    Particle Look(std::size_t i) const;

    // Before a step.
    bool SameAsBefore(const StepInput& input) const;
    void Repair();
    void RepairPlaces();
    void Ready(const StepInput& input, double seconds);
    Moving Next(std::size_t node, const Place& inModel, const Place& whole, bool parentsStand);
    void MoveAnchor(const Place& to);
    void AddRule(std::size_t rule, const Vec3& wind);
    void AddForce(std::size_t rule, const Moving& node);

    // Movement, in Forces.cpp. `from` is the moment in the step where it begins, and `whole` how long the step is.
    void Advance(std::size_t first, std::size_t last, double from, double seconds, double whole);
    void Glide(std::size_t first, std::size_t last, double from, double seconds, double whole);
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

// Asked for every particle in every picture, so they are here, where a compiler can put them into the loops.

inline double Mixed(double a, double b, double part) { return a + (b - a) * part; }

inline Colour ColourAt(const std::vector<ColourMoment>& moments, float passed)
{
    if (!(passed > moments.front().moment))
        return moments.front().colour;
    for (std::size_t i = 1; i < moments.size(); ++i)
    {
        const ColourMoment &a = moments[i - 1], &b = moments[i];
        if (passed < b.moment)
        {
            const double part = (static_cast<double>(passed) - a.moment) / (static_cast<double>(b.moment) - a.moment);
            return {static_cast<float>(Mixed(a.colour.r, b.colour.r, part)),
                    static_cast<float>(Mixed(a.colour.g, b.colour.g, part)),
                    static_cast<float>(Mixed(a.colour.b, b.colour.b, part)),
                    static_cast<float>(Mixed(a.colour.a, b.colour.a, part))};
        }
    }
    return moments.back().colour;
}

// Where a particle is in the world.
inline void System::At(std::size_t i, double (&place)[3]) const
{
    const double inside[3] = {x[i], y[i], z[i]};
    if (about->staysInWorld)
        for (int k = 0; k < 3; ++k)
            place[k] = anchor[k] + inside[k];
    else
        PutAt(world, inside, place);
}

inline float System::HalfSide(std::size_t i) const
{
    float grown = 1;
    if (grow)
    {
        if (grow->grow > 0 && generation[i] == grow->growGeneration)
            grown = std::min(grown, age[i] / grow->grow);
        if (grow->shrink > 0 && generation[i] == grow->shrinkGeneration)
            grown = std::min(grown, (life[i] - age[i]) / grow->shrink);
        grown = std::max(grown, 0.001f);
    }
    return size[i] * grown * world.scale;
}

inline Colour System::ColourOf(std::size_t i) const
{
    return colours ? ColourAt(colours->moments, age[i] / life[i]) : about->source.colour;
}
} // namespace septim::particles::detail

#endif
