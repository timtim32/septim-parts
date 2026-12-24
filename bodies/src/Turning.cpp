#include "Turning.h"

#include "Convert.h"

#include <algorithm>
#include <cmath>

namespace septim
{
namespace bodies
{
namespace
{
constexpr float SAME_WAY = 1e-4f; // Two directions this close, or this opposite, do not say which way to turn.

float Between(JPH::Vec3 from, JPH::Vec3 to, JPH::Vec3 about)
{
    return std::atan2(from.Cross(to).Dot(about), from.Dot(to));
}

JPH::Vec3 Turns(const JPH::Body& body, JPH::Vec3 axis)
{
    return body.IsDynamic() ? body.GetInverseInertia().Multiply3x3(axis) : JPH::Vec3::sZero();
}
} // namespace

Turning::Turning(JPH::Body& other, JPH::Body& one, const Joint& its, float friction,
                 const JPH::TwoBodyConstraintSettings& settings)
    : TwoBodyConstraint(other, one, settings), joint(its), itsAlong(To(its.its.along).Normalized()),
      itsAcross(To(its.its.across).Normalized()), othersAlong(To(its.others.along).Normalized()),
      othersAcross(To(its.others.across).Normalized())
{
    joint.friction = friction;
    if (friction > 0)
        braked = its.kind == Joint::Kind::Hinge ? 1 : 3;
}

void Turning::ResetWarmStart()
{
    for (Limit* list : {limits, brakes})
        for (int i = 0; i < 3; ++i)
            list[i].part.Deactivate();
}

void Turning::Set(Limit& limit, JPH::Vec3 axis, float over, float time)
{
    if (over == 0)
    {
        limit.part.Deactivate();
        return;
    }
    limit.axis = axis;
    limit.part.CalculateConstraintPropertiesWithFrequencyAndDamping(time, *mBody1, *mBody2, axis, 0, over, joint.swings,
                                                                    1);
    const float light = axis.Dot(Turns(*mBody1, axis) + Turns(*mBody2, axis));
    const float hardest = light > 0 ? joint.most * time / light : 0;
    limit.least = over < 0 ? 0 : -hardest;
    limit.most = over < 0 ? hardest : 0;
}

void Turning::SetupVelocityConstraint(float time)
{
    const JPH::Quat one = mBody2->GetRotation(), other = mBody1->GetRotation();
    const JPH::Vec3 along = one * itsAlong, across = one * itsAcross;
    const JPH::Vec3 toAlong = other * othersAlong, toAcross = other * othersAcross;

    if (joint.kind == Joint::Kind::Hinge)
        Set(limits[0], toAlong, Over(Between(toAcross, across, toAlong), joint.low, joint.high), time);
    else
    {
        // How far the two lengths are open.
        const JPH::Vec3 opens = toAlong.Cross(along);
        const float open = std::atan2(opens.Length(), toAlong.Dot(along));
        if (opens.Length() > SAME_WAY)
            Set(limits[0], opens.Normalized(), Over(open, -1, joint.cone), time);
        else
            limits[0].part.Deactivate();

        const JPH::Vec3 leans = along.Cross(toAcross);
        const float lean = std::asin(std::clamp(along.Dot(toAcross), -1.0f, 1.0f));
        if (leans.Length() > SAME_WAY)
            Set(limits[1], leans.Normalized(), Over(lean, joint.leanLow, joint.leanHigh), time);
        else
            limits[1].part.Deactivate();

        // The one is brought back along the shortest way, and what is left is its turn about its length.
        const JPH::Vec3 half = along + toAlong;
        if (half.Length() > 0.1f)
        {
            const JPH::Vec3 back = JPH::Quat::sFromTo(along, toAlong) * across;
            Set(limits[2], half.Normalized(), Over(Between(toAcross, back, toAlong), joint.low, joint.high), time);
        }
        else
            limits[2].part.Deactivate();
    }

    const JPH::Vec3 axes[3] = {toAlong, toAcross, toAlong.Cross(toAcross)};
    for (int i = 0; i < braked; ++i)
    {
        brakes[i].axis = axes[i];
        brakes[i].part.CalculateConstraintProperties(*mBody1, *mBody2, axes[i]);
        brakes[i].most = joint.friction * time;
        brakes[i].least = -brakes[i].most;
    }
}

void Turning::WarmStartVelocityConstraint(float ratio)
{
    for (Limit* list : {limits, brakes})
        for (int i = 0; i < 3; ++i)
            if (list[i].part.IsActive())
                list[i].part.WarmStart(*mBody1, *mBody2, ratio);
}

bool Turning::SolveVelocityConstraint(float)
{
    bool did = false;
    for (Limit* list : {brakes, limits}) // The limits last, for they matter more.
        for (int i = 0; i < 3; ++i)
            if (list[i].part.IsActive())
                did |=
                    list[i].part.SolveVelocityConstraint(*mBody1, *mBody2, list[i].axis, list[i].least, list[i].most);
    return did;
}

void Turning::SaveState(JPH::StateRecorder& stream) const
{
    TwoBodyConstraint::SaveState(stream);
    for (const Limit* list : {limits, brakes})
        for (int i = 0; i < 3; ++i)
            list[i].part.SaveState(stream);
}

void Turning::RestoreState(JPH::StateRecorder& stream)
{
    TwoBodyConstraint::RestoreState(stream);
    for (Limit* list : {limits, brakes})
        for (int i = 0; i < 3; ++i)
            list[i].part.RestoreState(stream);
}
} // namespace bodies
} // namespace septim
