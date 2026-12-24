// How far two bodies that hang together may turn against each other, and what brakes that. Limits give way: with hard
// ones a dead animal stays up on stiff legs.
#ifndef SEPTIM_BODIES_TURNING_H
#define SEPTIM_BODIES_TURNING_H

#include "septim/bodies/Joint.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/ConstraintPart/AngleConstraintPart.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>

namespace septim
{
namespace bodies
{
class Turning final : public JPH::TwoBodyConstraint
{
public:
    // Only for a Hinge or a Limb. `friction` is in the measures of Jolt.
    Turning(JPH::Body& other, JPH::Body& one, const Joint& joint, float friction,
            const JPH::TwoBodyConstraintSettings& settings);

    JPH::EConstraintSubType GetSubType() const override { return JPH::EConstraintSubType::User1; }
    void NotifyShapeChanged(const JPH::BodyID&, JPH::Vec3Arg) override {} // It knows directions only.
    void ResetWarmStart() override;
    void SetupVelocityConstraint(float time) override;
    void WarmStartVelocityConstraint(float ratio) override;
    bool SolveVelocityConstraint(float time) override;
    bool SolvePositionConstraint(float, float) override { return false; } // The springs do it.
    void SaveState(JPH::StateRecorder& stream) const override;
    void RestoreState(JPH::StateRecorder& stream) override;
    JPH::Ref<JPH::ConstraintSettings> GetConstraintSettings() const override { return nullptr; }
    JPH::Mat44 GetConstraintToBody1Matrix() const override { return JPH::Mat44::sIdentity(); }
    JPH::Mat44 GetConstraintToBody2Matrix() const override { return JPH::Mat44::sIdentity(); }
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(JPH::DebugRenderer*) const override {}
#endif

private:
    // The one turns about the axis. It is `over` too far: below 0 when it must go on, above 0 when it must go back.
    struct Limit
    {
        JPH::AngleConstraintPart part;
        JPH::Vec3 axis = JPH::Vec3::sAxisX();
        float least = 0, most = 0;
    };

    void Set(Limit& limit, JPH::Vec3 axis, float over, float time);
    static float Over(float angle, float low, float high)
    {
        return angle < low ? angle - low : angle > high ? angle - high : 0;
    }

    Joint joint;
    JPH::Vec3 itsAlong, itsAcross, othersAlong, othersAcross;
    Limit limits[3];
    Limit brakes[3];
    int braked = 0;
};
} // namespace bodies
} // namespace septim

#endif
