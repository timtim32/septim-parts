// Two bodies that hang together at a point, how far they may turn against each other, and what brakes that. Limits give
// way: with hard ones a dead animal stays up on stiff legs.
#ifndef SEPTIM_BODIES_TURNING_H
#define SEPTIM_BODIES_TURNING_H

#include "septim/bodies/Joint.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>

namespace septim
{
namespace bodies
{
// All of a Hinge or a Limb in one. The solver goes round these more than anything else while people fall dead, so each
// round reads and writes the speeds of the two bodies once.
class Turning final : public JPH::TwoBodyConstraint
{
public:
    // Only for a Hinge or a Limb. `friction` is in the measures of Jolt, and so are the points, from the middle of each
    // body.
    Turning(JPH::Body& other, JPH::Body& one, JPH::Vec3 othersPoint, JPH::Vec3 itsPoint, const Joint& joint,
            float friction, const JPH::TwoBodyConstraintSettings& settings);

    JPH::EConstraintSubType GetSubType() const override { return JPH::EConstraintSubType::User1; }
    void NotifyShapeChanged(const JPH::BodyID& body, JPH::Vec3Arg middleWent) override;
    void ResetWarmStart() override;
    void SetupVelocityConstraint(float time) override;
    void WarmStartVelocityConstraint(float ratio) override;
    bool SolveVelocityConstraint(float time) override;
    bool SolvePositionConstraint(float time, float share) override; // Only the point and the axis: limits are springs.
    void SaveState(JPH::StateRecorder& stream) const override;
    void RestoreState(JPH::StateRecorder& stream) override;
    JPH::Ref<JPH::ConstraintSettings> GetConstraintSettings() const override { return nullptr; }
    JPH::Mat44 GetConstraintToBody1Matrix() const override { return JPH::Mat44::sIdentity(); }
    JPH::Mat44 GetConstraintToBody2Matrix() const override { return JPH::Mat44::sIdentity(); }
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(JPH::DebugRenderer*) const override {}
#endif

private:
    // One of the two bodies.
    struct Side
    {
        JPH::Vec3 point;                         // Where it hangs, from its middle, in the body,
        JPH::Vec3 arm = JPH::Vec3::sZero();      // and in the world.
        JPH::Mat44 light = JPH::Mat44::sZero();  // Its inverse inertia in the world, and nothing for what stays.
        JPH::Mat44 byPush = JPH::Mat44::sZero(); // How a push at the point turns it.
        float lightness = 0;                     // One divided by its weight.
    };
    struct Speeds
    {
        JPH::Vec3 way, spin;
    };
    // One axis about which something brakes or stops the turning. The one turns about it, against the other.
    struct Row
    {
        JPH::Vec3 axis = JPH::Vec3::sAxisX();
        JPH::Vec3 turnsOther = JPH::Vec3::sZero(), turnsOne = JPH::Vec3::sZero();
        float mass = 0, softness = 0, bias = 0; // As in Jolt's SpringPart. Without a mass it does nothing.
        float least = 0, most = 0, pulled = 0;
    };
    enum : int
    {
        BRAKES = 0,
        LIMITS = 3, // Last, for they matter more.
        ROWS = 6,
    };

    static void Prepare(Side& side, const JPH::Body& body);
    void PreparePoint();
    void PrepareAxis();
    void Limit(Row& row, JPH::Vec3 axis, float over, float time);
    static void Brake(Row& row, JPH::Vec3 axis, const Side& other, const Side& one, float most);
    static Speeds SpeedsOf(const JPH::Body& body) { return {body.GetLinearVelocity(), body.GetAngularVelocity()}; }
    static void Give(JPH::Body& body, const Speeds& speeds);
    void PushPoint(Speeds& others, Speeds& its, JPH::Vec3 push) const;
    void PushAxis(Speeds& others, Speeds& its, float first, float second) const;
    static float Over(float angle, float low, float high)
    {
        return angle < low ? angle - low : angle > high ? angle - high : 0;
    }

    Joint joint;
    JPH::Vec3 itsAlong, itsAcross, othersAlong, othersAcross;
    Side other, one;
    bool prepared = false; // For putting it back in its place, since the bodies went on.

    JPH::Mat44 pointMass = JPH::Mat44::sZero();
    JPH::Vec3 pointPulled = JPH::Vec3::sZero();

    // Of a hinge: two directions square to the axis of the one, and how a pull about each turns the two bodies.
    JPH::Vec3 square[2] = {JPH::Vec3::sZero(), JPH::Vec3::sZero()}; // In the one.
    JPH::Vec3 about[2] = {JPH::Vec3::sZero(), JPH::Vec3::sZero()};
    JPH::Vec3 aboutOther[2] = {JPH::Vec3::sZero(), JPH::Vec3::sZero()};
    JPH::Vec3 aboutOne[2] = {JPH::Vec3::sZero(), JPH::Vec3::sZero()};
    float axisMass[3] = {0, 0, 0}; // The two on the diagonal, and the one beside it.
    float axisPulled[2] = {0, 0};

    Row rows[ROWS];
    int active[ROWS] = {};
    int count = 0; // Of the active ones.
    int braked = 0;
};
} // namespace bodies
} // namespace septim

#endif
