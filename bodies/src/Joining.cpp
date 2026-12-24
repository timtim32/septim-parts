// Joints in the world.
#include "Inside.h"
#include "Turning.h"

#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>

namespace septim
{
namespace bodies
{
namespace
{
constexpr float SQUARE = 0.05f; // How far from square two directions may stand, as a share of 1.

bool Sane(const Joint::End& end, bool turns)
{
    if (!Sane(end.at))
        return false;
    if (!turns)
        return true;
    const float along = To(end.along).Length(), across = To(end.across).Length();
    return std::isfinite(along) && std::isfinite(across) && along > 1e-3f && across > 1e-3f &&
           std::abs(To(end.along).Dot(To(end.across))) < SQUARE * along * across;
}

// Square to it, for what does not say so itself exactly.
JPH::Vec3 Across(const Joint::End& end)
{
    const JPH::Vec3 along = To(end.along).Normalized(), across = To(end.across);
    return (across - along * along.Dot(across)).Normalized();
}
} // namespace

void World::Inside::Untie(Tied& tied)
{
    for (JPH::Ref<JPH::Constraint>* part : {&tied.holds, &tied.turning, &tied.lock})
    {
        if (*part != nullptr)
            system.RemoveConstraint(*part);
        *part = nullptr;
    }
}

void World::Inside::Tie(std::uint32_t number, Tied& tied)
{
    Untie(tied);
    const Joint& joint = tied.joint;
    JPH::Body& one = *Find(joint.one);
    JPH::Body& other = joint.other ? *Find(joint.other) : JPH::Body::sFixedToWorld;
    const float unit = settings.unit;
    const float size = Of(one).size, others = joint.other ? Of(other).size : 1;
    const JPH::Vec3 at1 = To(joint.others.at, unit) * others - other.GetShape()->GetCenterOfMass();
    const JPH::Vec3 at2 = To(joint.its.at, unit) * size - one.GetShape()->GetCenterOfMass();

    // The most careful of the two says how often the solver goes round.
    const std::uint32_t mine = one.GetMotionPropertiesUnchecked() ? Of(one).rounds : 0;
    const std::uint32_t theirs = joint.other ? Of(other).rounds : mine;
    const std::uint32_t rounds = mine == 0 || theirs == 0 ? 0 : std::max(mine, theirs);
    const auto common = [&](JPH::ConstraintSettings& all, std::uint32_t part)
    {
        all.mNumVelocityStepsOverride = rounds;
        all.mNumPositionStepsOverride = JOINT_ROUNDS;
        all.mConstraintPriority = number * 2 + part; // The order must not hang on what was taken away before.
        all.mUserData = number;
    };
    const auto add = [&](JPH::TwoBodyConstraintSettings& all) -> JPH::Ref<JPH::Constraint>
    {
        common(all, 0);
        return all.Create(other, one);
    };

    switch (joint.kind)
    {
    case Joint::Kind::Ball:
    case Joint::Kind::Limb:
    {
        JPH::PointConstraintSettings all;
        all.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        all.mPoint1 = at1;
        all.mPoint2 = at2;
        tied.holds = add(all);
        break;
    }
    case Joint::Kind::Hinge:
    {
        JPH::HingeConstraintSettings all;
        all.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        all.mPoint1 = at1;
        all.mHingeAxis1 = To(joint.others.along).Normalized();
        all.mNormalAxis1 = Across(joint.others);
        all.mPoint2 = at2;
        all.mHingeAxis2 = To(joint.its.along).Normalized();
        all.mNormalAxis2 = Across(joint.its);
        tied.holds = add(all);
        break;
    }
    case Joint::Kind::Distance:
    {
        JPH::DistanceConstraintSettings all;
        all.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        all.mPoint1 = at1;
        all.mPoint2 = at2;
        all.mMinDistance = all.mMaxDistance = joint.distance * unit * size;
        tied.holds = add(all);
        break;
    }
    case Joint::Kind::Slide:
    {
        JPH::SliderConstraintSettings all;
        all.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        all.mPoint1 = at1;
        all.mSliderAxis1 = To(joint.others.along).Normalized();
        all.mNormalAxis1 = Across(joint.others);
        all.mPoint2 = at2;
        all.mSliderAxis2 = To(joint.its.along).Normalized();
        all.mNormalAxis2 = Across(joint.its);
        // The way of nothing lies between them.
        all.mLimitsMin = std::min(joint.low, 0.0f) * unit * size;
        all.mLimitsMax = std::max(joint.high, 0.0f) * unit * size;
        all.mMaxFrictionForce = joint.friction * unit;
        tied.holds = add(all);
        break;
    }
    case Joint::Kind::Fixed:
    {
        JPH::FixedConstraintSettings all;
        all.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        all.mPoint1 = at1;
        all.mAxisX1 = To(joint.others.along).Normalized();
        all.mAxisY1 = Across(joint.others);
        all.mPoint2 = at2;
        all.mAxisX2 = To(joint.its.along).Normalized();
        all.mAxisY2 = Across(joint.its);
        tied.holds = add(all);
        break;
    }
    }
    if (joint.kind == Joint::Kind::Hinge || joint.kind == Joint::Kind::Limb)
    {
        JPH::PointConstraintSettings all; // Only for what every constraint has.
        common(all, 1);
        tied.turning = new Turning(other, one, joint, joint.friction * unit * unit, all);
    }
    if (tied.locked)
    {
        JPH::FixedConstraintSettings all;
        all.mAutoDetectPoint = true;
        tied.lock = add(all);
    }
    for (const JPH::Ref<JPH::Constraint>& part : {tied.holds, tied.turning, tied.lock})
        if (part != nullptr)
            system.AddConstraint(part);
    Enable(tied);
}

// A joint to something that was taken out does nothing, and one that is locked needs only its lock.
void World::Inside::Enable(const Tied& tied)
{
    const JPH::Body* other = tied.joint.other ? Find(tied.joint.other) : nullptr;
    const bool there = Find(tied.joint.one)->IsInBroadPhase() && (other == nullptr || other->IsInBroadPhase());
    for (const JPH::Ref<JPH::Constraint>& part : {tied.holds, tied.turning})
        if (part != nullptr)
            part->SetEnabled(there && !tied.locked);
    if (tied.lock != nullptr)
        tied.lock->SetEnabled(there);
}

void World::Inside::EnableAll(const JPH::Body& body)
{
    for (const std::uint32_t number : Of(body).joints)
        Enable(joints.at(number));
}

void World::Inside::SetInertia(JPH::Body& body)
{
    const Kept& its = Of(body);
    const bool limited = std::any_of(its.joints.begin(), its.joints.end(),
                                     [&](std::uint32_t number)
                                     {
                                         const Joint::Kind kind = joints.at(number).joint.kind;
                                         return kind == Joint::Kind::Hinge || kind == Joint::Kind::Limb;
                                     });
    JPH::Vec3 light = its.light;
    if (limited)
        light = JPH::Vec3::sMin(light, JPH::Vec3::sReplicate(light.ReduceMin() / LEAST_EVEN));
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    motion.SetInverseInertia(light, motion.GetInertiaRotation());
}

void World::Inside::Forget(const JPH::Body& body)
{
    for (const std::uint32_t number : Of(body).joints)
    {
        const Tied& tied = joints.at(number);
        for (const JPH::Ref<JPH::Constraint>& part : {tied.holds, tied.turning, tied.lock})
            if (part != nullptr)
                part->ResetWarmStart();
    }
}

JointId World::AddJoint(const Joint& joint, std::string* wrong)
{
    const auto fail = [&](const char* why)
    {
        if (wrong != nullptr)
            *wrong = why;
        return JointId();
    };
    const JPH::Body* one = inside->Find(joint.one);
    const JPH::Body* other = inside->Find(joint.other);
    if (one == nullptr || (joint.other && other == nullptr) || one == other)
        return fail("a joint needs two bodies, or one and the world");
    if (!one->CanBeKinematicOrDynamic() && (other == nullptr || !other->CanBeKinematicOrDynamic()))
        return fail("neither of the two can move");
    const bool turns = joint.kind != Joint::Kind::Ball && joint.kind != Joint::Kind::Distance;
    if (!Sane(joint.its, turns) || !Sane(joint.others, turns))
        return fail("a place or a direction of the joint is not a number, or its two directions are not square");
    if (!std::isfinite(joint.low) || !std::isfinite(joint.high) || joint.low > joint.high || !Size(joint.cone) ||
        !std::isfinite(joint.leanLow) || !std::isfinite(joint.leanHigh) || joint.leanLow > joint.leanHigh)
        return fail("a limit is not a number, or the lowest is above the highest");
    if (!Size(joint.distance) || !Size(joint.friction) || !Size(joint.swings) || joint.swings == 0 || !Size(joint.most))
        return fail("a distance, friction or spring is not a number, or below 0");

    const std::uint32_t number = ++inside->lastJoint;
    Inside::Tied& tied = inside->joints[number];
    tied.joint = joint;
    inside->Tie(number, tied);
    inside->Of(*one).joints.push_back(number);
    if (other != nullptr)
        inside->Of(*other).joints.push_back(number);
    for (const BodyId id : {joint.one, joint.other})
        if (JPH::Body* body = inside->Find(id); body != nullptr && inside->Of(*body).canFall)
            inside->SetInertia(*body);
    if (wrong != nullptr)
        wrong->clear();
    return {number};
}

bool World::RemoveJoint(JointId joint)
{
    const auto at = inside->joints.find(joint.value);
    if (at == inside->joints.end())
        return false;
    inside->Untie(at->second);
    for (const BodyId id : {at->second.joint.one, at->second.joint.other})
        if (JPH::Body* body = inside->Find(id))
        {
            std::vector<std::uint32_t>& list = inside->Of(*body).joints;
            list.erase(std::remove(list.begin(), list.end(), joint.value), list.end());
            if (inside->Of(*body).canFall)
                inside->SetInertia(*body);
            if (body->IsDynamic())
                inside->WakeIt(*body);
        }
    inside->joints.erase(at);
    return true;
}

bool World::Lock(JointId joint, bool locked)
{
    const auto at = inside->joints.find(joint.value);
    if (at == inside->joints.end())
        return false;
    if (at->second.locked == locked)
        return true;
    at->second.locked = locked;
    inside->Tie(at->first, at->second);
    for (const BodyId id : {at->second.joint.one, at->second.joint.other})
        if (JPH::Body* body = inside->Loose(id))
            inside->WakeIt(*body);
    return true;
}
} // namespace bodies
} // namespace septim
