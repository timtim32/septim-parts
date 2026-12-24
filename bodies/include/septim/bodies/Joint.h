// What ties two bodies together: limbs, chain links, ropes, lamps and the arms of traps.
#ifndef SEPTIM_BODIES_JOINT_H
#define SEPTIM_BODIES_JOINT_H

#include "septim/bodies/Shape.h"

namespace septim
{
namespace bodies
{
// Which body. The game may hold an old one: it finds nothing, until its place was used 255 times again.
struct BodyId
{
    std::uint32_t value = 0xffffffffu;

    explicit operator bool() const { return value != 0xffffffffu; }
    bool operator==(BodyId other) const { return value == other.value; }
    bool operator!=(BodyId other) const { return value != other.value; }
};

// Which joint. It is never given out again.
struct JointId
{
    std::uint32_t value = 0;

    explicit operator bool() const { return value != 0; }
    bool operator==(JointId other) const { return value == other.value; }
    bool operator!=(JointId other) const { return value != other.value; }
};

// Angles are in radians, as the files have them. One of the bodies must have a weight or a way to be driven.
struct Joint
{
    enum class Kind
    {
        Ball,  // A point stays on a point, and it turns freely about it.
        Hinge, // It turns about `along` only, from `low` to `high`: from `across` of the other to `across` of the one.
        Limb,  // A ball that turns so far and no further: a hip, a shoulder, a neck.
        Distance, // The two points stay `distance` apart: a rope that is always tight.
        Slide,    // It goes along `along`, from `low` to `high`, and does not turn.
        Fixed,    // As one.
    };
    Kind kind = Kind::Ball;

    BodyId one, other; // Without the other it hangs on the world.
    struct End
    {
        Vec at;                 // In the body as its model has it, or in the world.
        Vec along = {1, 0, 0};  // The hinge, the shaft, or the length of the limb,
        Vec across = {0, 1, 0}; // and square to that.
    };
    End its, others;

    // Hinge and Slide: see there. Limb: how far the one may turn about its own length.
    float low = -10, high = 10;
    // Limb: how far the two lengths may open, to all sides;
    float cone = 10;
    // and how far that of the one may leave the plane across `across` of the other. Towards `across` is above 0.
    float leanLow = -10, leanHigh = 10;
    float distance = 0;

    float friction = 0; // Brakes turning, or sliding: weight times square units (or units) a second, in a second.

    // Limits of angles give way. A limit is a spring that would swing this often in a second, but is braked so that it
    // just does not swing;
    float swings = 25;
    // and it never turns the two back harder than this: radians a second, in a second. Something heavy pushes through
    // it.
    float most = 4000;

    bool meet = false; // The two can touch each other. Limbs that hang together lie in each other.
};
} // namespace bodies
} // namespace septim

#endif
