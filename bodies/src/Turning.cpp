// What holds the point and the axis follows the sums of PointConstraintPart.h and HingeRotationConstraintPart.h of Jolt
// Physics, copyright 2021 Jorrit Rouwe, under the MIT licence: see licenses/JoltPhysics.txt.
#include "Turning.h"

#include "Convert.h"

#include <Jolt/Physics/Constraints/ConstraintPart/SpringPart.h>
#include <Jolt/Physics/StateRecorder.h>

#include <algorithm>
#include <cmath>

namespace septim
{
namespace bodies
{
namespace
{
constexpr float SAME_WAY = 1e-4f; // Two directions this close, or this opposite, do not say which way to turn.
constexpr float TURNED = 0.05f;   // Radians: what turned less is as heavy about each axis as it was.
// Further past a limit than this the spring may pull harder than `most`: for each radian more so many times that. With
// a fixed most the trunk of a falling deer folded its neck all the way over, and beyond that the spring pushed it on.
constexpr float FAR_PAST = 0.3f, HARDER = 10.0f;
constexpr float QUIET = 7.0f; // Radians a second: no limit turns the two back faster than this.

float Between(JPH::Vec3 from, JPH::Vec3 to, JPH::Vec3 about)
{
    return std::atan2(from.Cross(to).Dot(about), from.Dot(to));
}
} // namespace

Turning::Turning(JPH::Body& others, JPH::Body& its, JPH::Vec3 othersPoint, JPH::Vec3 itsPoint, const Joint& all,
                 float friction, const JPH::TwoBodyConstraintSettings& settings)
    : TwoBodyConstraint(others, its, settings), joint(all), itsAlong(To(all.its.along).Normalized()),
      itsAcross(To(all.its.across).Normalized()), othersAlong(To(all.others.along).Normalized()),
      othersAcross(To(all.others.across).Normalized())
{
    other.point = othersPoint;
    one.point = itsPoint;
    joint.friction = friction;
    if (friction > 0)
        braked = joint.kind == Joint::Kind::Hinge ? 1 : 3;
}

void Turning::NotifyShapeChanged(const JPH::BodyID& body, JPH::Vec3Arg middleWent)
{
    if (mBody1->GetID() == body)
        other.point -= middleWent;
    else if (mBody2->GetID() == body)
        one.point -= middleWent;
}

void Turning::ResetWarmStart()
{
    pointPulled = JPH::Vec3::sZero();
    axisPulled[0] = axisPulled[1] = 0;
    for (Row& row : rows)
        row.pulled = 0;
}

void Turning::Prepare(Side& side, const JPH::Body& body)
{
    const JPH::Mat44 turn = JPH::Mat44::sRotation(body.GetRotation());
    side.arm = turn.Multiply3x3(side.point);
    if (!body.IsDynamic()) // It may have been loose before.
    {
        side.light = side.byPush = JPH::Mat44::sZero();
        side.lightness = 0;
        return;
    }
    const JPH::MotionProperties& motion = *body.GetMotionProperties();
    side.light = motion.GetInverseInertiaForRotation(turn);
    side.byPush = side.light.Multiply3x3(JPH::Mat44::sCrossProduct(side.arm));
    side.lightness = motion.GetInverseMass();
}

// How heavy the two are together for a push at the point: see PointConstraintPart of Jolt.
void Turning::PreparePoint()
{
    JPH::Mat44 light = JPH::Mat44::sScale(other.lightness + one.lightness);
    for (const Side* side : {&other, &one})
    {
        const JPH::Mat44 cross = JPH::Mat44::sCrossProduct(side->arm);
        light += cross.Multiply3x3(side->light).Multiply3x3RightTransposed(cross);
    }
    if (!pointMass.SetInversed3x3(light))
    {
        pointMass = JPH::Mat44::sZero();
        pointPulled = JPH::Vec3::sZero();
    }
}

// The axis of the other stays square to two directions of the one: see HingeRotationConstraintPart of Jolt.
void Turning::PrepareAxis()
{
    const JPH::Vec3 axis = mBody1->GetRotation() * othersAlong;
    JPH::Vec3 its = mBody2->GetRotation() * itsAlong;
    const float same = axis.Dot(its);
    if (same <= 1e-3f) // Turned further than square: first back to there.
    {
        JPH::Vec3 aside = its - same * axis;
        if (aside.LengthSq() < 1e-6f)
            aside = axis.GetNormalizedPerpendicular();
        its = (0.99f * aside.Normalized() + 0.01f * axis).Normalized();
    }
    const JPH::Vec3 first = its.GetNormalizedPerpendicular(), second = its.Cross(first);
    const JPH::Quat back = mBody2->GetRotation().Conjugated();
    int i = 0;
    for (const JPH::Vec3 way : {first, second})
    {
        square[i] = back * way;
        about[i] = way.Cross(axis);
        aboutOther[i] = other.light.Multiply3x3(about[i]);
        aboutOne[i] = one.light.Multiply3x3(about[i]);
        ++i;
    }
    const float a = about[0].Dot(aboutOther[0] + aboutOne[0]), b = about[0].Dot(aboutOther[1] + aboutOne[1]),
                c = about[1].Dot(aboutOther[1] + aboutOne[1]), whole = a * c - b * b;
    if (whole > 0)
    {
        axisMass[0] = c / whole;
        axisMass[1] = a / whole;
        axisMass[2] = -b / whole;
    }
    else
        axisMass[0] = axisMass[1] = axisMass[2] = axisPulled[0] = axisPulled[1] = 0;
}

void Turning::Brake(Row& row, JPH::Vec3 axis, float most) const
{
    row.axis = axis;
    row.turnsOther = other.light.Multiply3x3(axis);
    row.turnsOne = one.light.Multiply3x3(axis);
    const float light = axis.Dot(row.turnsOther + row.turnsOne);
    row.mass = light > 0 ? 1 / light : 0;
    row.most = most;
    row.least = -most;
}

// It is `over` too far: below 0 when the one must go on, above 0 when it must go back.
void Turning::Limit(Row& row, JPH::Vec3 axis, float over, float time)
{
    row.mass = 0;
    if (over != 0)
        Brake(row, axis, 0);
    if (row.mass == 0)
    {
        row.pulled = 0;
        return;
    }
    const float past = std::max(0.0f, std::abs(over) - FAR_PAST);
    const float light = 1 / row.mass, hardest = joint.most * (1 + HARDER * past) * time * row.mass;
    JPH::SpringPart spring;
    spring.CalculateSpringPropertiesWithFrequencyAndDamping(time, light, 0, over, joint.swings, 1, row.mass);
    row.bias = spring.GetBias(0);
    row.softness = spring.GetBias(1) - row.bias;
    if (const float fast = std::abs(row.bias); fast > QUIET)
    {
        // It still pulls as hard on what does not turn yet.
        row.bias *= QUIET / fast;
        row.softness *= QUIET / fast;
        row.mass = 1 / (light + row.softness);
    }
    row.least = over < 0 ? 0 : -hardest;
    row.most = over < 0 ? hardest : 0;
}

void Turning::SetupVelocityConstraint(float time)
{
    Prepare(other, *mBody1);
    Prepare(one, *mBody2);
    PreparePoint();
    prepared = false;

    const JPH::Quat its = mBody2->GetRotation(), others = mBody1->GetRotation();
    const JPH::Vec3 along = its * itsAlong, across = its * itsAcross;
    const JPH::Vec3 toAlong = others * othersAlong, toAcross = others * othersAcross;
    Row* const limits = rows + LIMITS;

    if (joint.kind == Joint::Kind::Hinge)
    {
        PrepareAxis();
        Limit(limits[0], toAlong, Over(Between(toAcross, across, toAlong), joint.low, joint.high), time);
    }
    else
    {
        // How far the two lengths are open.
        const JPH::Vec3 opens = toAlong.Cross(along);
        const float sine = opens.Length();
        Limit(limits[0], sine > SAME_WAY ? opens / sine : opens,
              sine > SAME_WAY ? Over(std::atan2(sine, toAlong.Dot(along)), -1, joint.cone) : 0, time);

        const JPH::Vec3 leans = along.Cross(toAcross);
        const float leaning = leans.Length();
        const float lean = std::asin(std::clamp(along.Dot(toAcross), -1.0f, 1.0f));
        Limit(limits[1], leaning > SAME_WAY ? leans / leaning : leans,
              leaning > SAME_WAY ? Over(lean, joint.leanLow, joint.leanHigh) : 0, time);

        // The one is brought back along the shortest way, and what is left is its turn about its length.
        const JPH::Vec3 half = along + toAlong;
        const float length = half.Length();
        if (length > 0.1f)
        {
            const JPH::Vec3 back = JPH::Quat::sFromTo(along, toAlong) * across;
            Limit(limits[2], half / length, Over(Between(toAcross, back, toAlong), joint.low, joint.high), time);
        }
        else
            Limit(limits[2], half, 0, time);
    }

    const JPH::Vec3 axes[3] = {toAlong, toAcross, toAlong.Cross(toAcross)};
    for (int i = 0; i < braked; ++i)
        Brake(rows[BRAKES + i], axes[i], joint.friction * time);

    count = 0;
    for (int i = 0; i < ROWS; ++i)
        if (rows[i].mass != 0)
            active[count++] = i;
}

void Turning::Give(JPH::Body& body, const Speeds& speeds)
{
    if (!body.IsDynamic())
        return;
    JPH::MotionProperties& motion = *body.GetMotionProperties();
    motion.ApplyLinearVelocityStep(speeds.way);
    motion.ApplyAngularVelocityStep(speeds.spin);
}

void Turning::PushPoint(Speeds& others, Speeds& its, JPH::Vec3 push) const
{
    others.way -= other.lightness * push;
    others.spin -= other.byPush.Multiply3x3(push);
    its.way += one.lightness * push;
    its.spin += one.byPush.Multiply3x3(push);
}

void Turning::PushAxis(Speeds& others, Speeds& its, float first, float second) const
{
    others.spin -= first * aboutOther[0] + second * aboutOther[1];
    its.spin += first * aboutOne[0] + second * aboutOne[1];
}

void Turning::WarmStartVelocityConstraint(float ratio)
{
    Speeds others = SpeedsOf(*mBody1), its = SpeedsOf(*mBody2);
    pointPulled *= ratio;
    PushPoint(others, its, pointPulled);
    if (joint.kind == Joint::Kind::Hinge)
    {
        axisPulled[0] *= ratio;
        axisPulled[1] *= ratio;
        PushAxis(others, its, axisPulled[0], axisPulled[1]);
    }
    for (int i = 0; i < count; ++i)
    {
        Row& row = rows[active[i]];
        row.pulled *= ratio;
        others.spin -= row.pulled * row.turnsOther;
        its.spin += row.pulled * row.turnsOne;
    }
    Give(*mBody1, others);
    Give(*mBody2, its);
}

bool Turning::SolveVelocityConstraint(float)
{
    Speeds others = SpeedsOf(*mBody1), its = SpeedsOf(*mBody2);
    const JPH::Vec3 push =
        pointMass.Multiply3x3(others.way - other.arm.Cross(others.spin) - its.way + one.arm.Cross(its.spin));
    pointPulled += push;
    PushPoint(others, its, push);
    bool did = push != JPH::Vec3::sZero();

    if (joint.kind == Joint::Kind::Hinge)
    {
        const JPH::Vec3 apart = others.spin - its.spin;
        const float x = about[0].Dot(apart), y = about[1].Dot(apart);
        const float first = axisMass[0] * x + axisMass[2] * y, second = axisMass[2] * x + axisMass[1] * y;
        axisPulled[0] += first;
        axisPulled[1] += second;
        PushAxis(others, its, first, second);
        did |= first != 0 || second != 0;
    }

    for (int i = 0; i < count; ++i)
    {
        Row& row = rows[active[i]];
        const float wanted = row.mass * (row.axis.Dot(others.spin - its.spin) - (row.softness * row.pulled + row.bias));
        float pulled = row.pulled + wanted; // No std::clamp: that goes by way of the memory.
        pulled = pulled < row.least ? row.least : pulled;
        pulled = pulled > row.most ? row.most : pulled;
        const float more = pulled - row.pulled;
        row.pulled = pulled;
        others.spin -= more * row.turnsOther;
        its.spin += more * row.turnsOne;
        did |= more != 0;
    }
    if (did)
    {
        Give(*mBody1, others);
        Give(*mBody2, its);
    }
    return did;
}

// The solver comes here some rounds after each other, and in these the bodies hardly turn. So how heavy they are is
// worked out once, and only when they turned since the speeds were solved.
bool Turning::SolvePositionConstraint(float time, float share)
{
    if (!prepared)
    {
        prepared = true;
        const float spin = std::max(mBody1->GetAngularVelocity().LengthSq(), mBody2->GetAngularVelocity().LengthSq());
        if (spin * time * time > TURNED * TURNED)
        {
            Prepare(other, *mBody1);
            Prepare(one, *mBody2);
            PreparePoint();
            if (joint.kind == Joint::Kind::Hinge)
                PrepareAxis();
        }
    }
    other.arm = mBody1->GetRotation() * other.point;
    one.arm = mBody2->GetRotation() * one.point;

    // How far the two go and turn in this round.
    Speeds others = {JPH::Vec3::sZero(), JPH::Vec3::sZero()}, its = others;
    const JPH::Vec3 apart =
        JPH::Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition()) + one.arm - other.arm;
    const JPH::Vec3 push = pointMass.Multiply3x3(-share * apart);
    PushPoint(others, its, push);
    bool did = push != JPH::Vec3::sZero();
    if (joint.kind == Joint::Kind::Hinge)
    {
        const JPH::Vec3 axis = mBody1->GetRotation() * othersAlong, more = others.spin - its.spin;
        const JPH::Quat turn = mBody2->GetRotation();
        const float x = -share * (axis.Dot(turn * square[0]) - about[0].Dot(more)),
                    y = -share * (axis.Dot(turn * square[1]) - about[1].Dot(more));
        PushAxis(others, its, axisMass[0] * x + axisMass[2] * y, axisMass[2] * x + axisMass[1] * y);
        did |= x != 0 || y != 0;
    }
    if (did && mBody1->IsDynamic())
    {
        mBody1->AddPositionStep(others.way);
        mBody1->AddRotationStep(others.spin);
    }
    if (did && mBody2->IsDynamic())
    {
        mBody2->AddPositionStep(its.way);
        mBody2->AddRotationStep(its.spin);
    }
    return did;
}

void Turning::SaveState(JPH::StateRecorder& stream) const
{
    TwoBodyConstraint::SaveState(stream);
    stream.Write(pointPulled);
    stream.Write(axisPulled[0]);
    stream.Write(axisPulled[1]);
    for (const Row& row : rows)
        stream.Write(row.pulled);
}

void Turning::RestoreState(JPH::StateRecorder& stream)
{
    TwoBodyConstraint::RestoreState(stream);
    stream.Read(pointPulled);
    stream.Read(axisPulled[0]);
    stream.Read(axisPulled[1]);
    for (Row& row : rows)
        stream.Read(row.pulled);
}
} // namespace bodies
} // namespace septim
