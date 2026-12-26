// Somebody who walks into a thing pushes it ahead, and often down into what it lies on too. In the game the floor
// stops that at once, but brakes the thing only one step later. So it goes its first step as fast as
// it was pushed, and is out of the way of whoever pushed it.
#include "Inside.h"

namespace septim
{
namespace bodies
{
namespace
{
// Units a second into the floor. Below it, as with all that only lies, the floor brakes in the same step.
constexpr float HARD = 20;

// How fast a point of a body, seen from its middle, comes to a surface.
float Comes(JPH::Vec3 speed, JPH::Vec3 spin, JPH::Vec3 arm, JPH::Vec3 away)
{
    return -(speed + spin.Cross(arm)).Dot(away);
}
} // namespace

// Jolt tells of a touch before it works out what comes of it. Only what the game gave since the last step is a blow:
// what came down by itself falls.
void World::Inside::Soften(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                           JPH::ContactSettings& settingsOf) const
{
    const JPH::Body& body = a.IsStatic() ? b : a;
    const JPH::Body& floor = a.IsStatic() ? a : b;
    if (!floor.IsStatic() || !Mine(body) || !Of(body).pushed || !body.IsDynamic() || settingsOf.mIsSensor ||
        where.mPenetrationDepth < -LIES_ON * settings.unit)
        return;
    const Kept& its = Of(body);
    if (its.awake || !its.joints.empty()) // In a hand or in water, or a limb.
        return;
    JPH::Vec3 arm = JPH::Vec3::sZero();
    for (const JPH::Vec3 point : where.mRelativeContactPointsOn1)
        arm += point;
    arm = where.mBaseOffset - body.GetCenterOfMassPosition() +
          arm / static_cast<float>(std::max<size_t>(where.mRelativeContactPointsOn1.size(), 1));
    const JPH::Vec3 away = &body == &a ? -where.mWorldSpaceNormal : where.mWorldSpaceNormal;
    const float hard = HARD * settings.unit;
    if (Comes(body.GetLinearVelocity(), body.GetAngularVelocity(), arm, away) < hard ||
        Comes(its.given, its.givenSpin, arm, away) < hard)
        return;
    settingsOf.mCombinedFriction = 0;
    settingsOf.mReportContactSolved = true;
}

// How hard the floor answered. Several threads may tell of that.
void World::Inside::Answered(const JPH::Body& a, const JPH::Body& b, const JPH::SolvedContactManifold& answer)
{
    Owed owed;
    const JPH::Body& body = a.IsStatic() ? b : a;
    for (const JPH::Vec4& point : answer.mRelativeContactPoints)
        owed.brake += point.GetW();
    if (!(owed.brake > 0))
        return;
    owed.body = body.GetID();
    owed.piece = a.IsStatic() ? answer.mSubShapeID2 : answer.mSubShapeID1;
    owed.under = a.IsStatic() ? answer.mSubShapeID1 : answer.mSubShapeID2;
    owed.floor = a.IsStatic() ? a.GetID() : b.GetID();
    owed.brake *= Combine(a.GetFriction(), b.GetFriction());
    owed.arm = answer.mFrictionPoint - body.GetCenterOfMassPosition();
    owed.away = answer.mWorldSpaceNormal;
    const std::lock_guard<std::mutex> lock(owing);
    owed.number = owes.size();
    owes.push_back(owed);
}

void World::Inside::Forgive(const JPH::Body& body)
{
    for (Owed& owed : owes)
        if (owed.body == body.GetID())
            owed.brake = 0;
}

// At the start of the next step the floor brakes, as hard as friction can after such an answer.
void World::Inside::Brake()
{
    // The same order whatever thread came first. The two half steps came after each other, and stay so.
    std::sort(owes.begin(), owes.end(),
              [](const Owed& one, const Owed& other)
              {
                  return std::make_tuple(one.body, one.floor, one.piece.GetValue(), one.under.GetValue(), one.number) <
                         std::make_tuple(other.body, other.floor, other.piece.GetValue(), other.under.GetValue(),
                                         other.number);
              });
    for (const Owed& owed : owes)
    {
        JPH::Body* body = Find(owed.body);
        if (body == nullptr || !body->IsDynamic() || !body->IsActive())
            continue;
        const JPH::Vec3 point = body->GetLinearVelocity() + body->GetAngularVelocity().Cross(owed.arm);
        const JPH::Vec3 along = point - point.Dot(owed.away) * owed.away;
        const float slides = along.Length();
        if (slides < 1e-6f)
            continue;
        const JPH::Vec3 way = along / slides, about = owed.arm.Cross(way);
        const float gains = body->GetMotionProperties()->GetInverseMass() +
                            about.Dot(body->GetInverseInertia().Multiply3x3(about)); // By a blow of 1 there.
        const JPH::Vec3 blow = -std::min(owed.brake, slides / gains) * way;
        body->AddImpulse(blow);
        body->AddAngularImpulse(owed.arm.Cross(blow));
    }
    owes.clear();
}
} // namespace bodies
} // namespace septim
