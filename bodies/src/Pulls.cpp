// What the game does to loose things: blows, wind, water, and a hand that holds them.
#include "Inside.h"

namespace septim
{
namespace bodies
{
namespace
{
constexpr float MOST_SHARE = 0.999f; // Of its speed that a thing may lose in one go.

bool Sane(const Grip& grip)
{
    return Sane(grip.point) && Size(grip.stiffness) && Size(grip.braking) && Size(grip.most) && Size(grip.loses) &&
           grip.loses <= 1;
}

bool Sane(const Medium& medium)
{
    return std::isfinite(medium.gravity) && Size(medium.brakeUp) && Size(medium.brakeSideways) &&
           Size(medium.brakeSpin) && Sane(medium.beside);
}

// The blow that a soft spring gives in `time`. It is worked out from where the spring will be afterwards, so that no
// stiffness makes it swing up.
JPH::Vec3 Spring(const JPH::Body& body, const Pulls::Pull& pull, JPH::Vec3 gravity, float unit, float time)
{
    const float weight = 1 / body.GetMotionProperties()->GetInverseMass();
    const float stiffness = pull.grip.stiffness * weight, braking = pull.grip.braking * weight;
    const float soft = time * (braking + time * stiffness);
    if (soft <= 0)
        return JPH::Vec3::sZero();
    const JPH::Vec3 point = body.GetWorldTransform() * To(pull.grip.point, unit);
    const JPH::Vec3 arm = point - body.GetCenterOfMassPosition();

    // How much speed the point gains by a blow there, for each direction.
    const JPH::Mat44 across = JPH::Mat44::sCrossProduct(arm);
    JPH::Mat44 gains = across.Multiply3x3(body.GetInverseInertia()).Multiply3x3RightTransposed(across);
    for (JPH::uint i = 0; i < 3; ++i)
        gains(i, i) += 1 / weight + 1 / soft;
    // Gravity comes after this in the same step.
    const JPH::Vec3 speed =
        body.GetPointVelocity(point) + gravity * (body.GetMotionProperties()->GetGravityFactor() * time);
    const JPH::Vec3 wrong = speed + (point - pull.to) * (time * stiffness / soft);
    const JPH::Vec3 blow = -gains.Inversed3x3().Multiply3x3(wrong);
    const float most = pull.grip.most * unit * weight * time, much = blow.Length();
    return much > most ? blow * (most / much) : blow;
}
} // namespace

void Pulls::OnStep(const JPH::PhysicsStepListenerContext& context)
{
    const float time = context.mDeltaTime;
    for (const auto& [number, pull] : all)
    {
        JPH::Body* body = inside.Find(BodyId{number});
        if (body == nullptr || !body->IsDynamic() || !body->IsActive())
            continue;
        if (pull.wet)
        {
            const auto left = [&](float brake) { return 1 - std::min(brake * time, MOST_SHARE); };
            const float sideways = left(pull.medium.brakeSideways);
            body->SetLinearVelocity(body->GetLinearVelocity() *
                                    JPH::Vec3(sideways, sideways, left(pull.medium.brakeUp)));
            const JPH::Vec3 arm = body->GetRotation() * To(pull.medium.beside, inside.settings.unit);
            const JPH::Vec3 lift = context.mPhysicsSystem->GetGravity() * ((pull.medium.gravity - 1) * time) /
                                   body->GetMotionProperties()->GetInverseMass();
            body->AddAngularImpulse(arm.Cross(lift));
            body->SetAngularVelocity(body->GetAngularVelocity() * left(pull.medium.brakeSpin));
        }
        if (pull.held)
        {
            const float left = std::pow(1 - pull.grip.loses, time / STEP);
            body->SetLinearVelocity(body->GetLinearVelocity() * left);
            const JPH::Vec3 point = body->GetWorldTransform() * To(pull.grip.point, inside.settings.unit);
            body->AddImpulse(Spring(*body, pull, context.mPhysicsSystem->GetGravity(), inside.settings.unit, time),
                             point);
        }
    }
}

bool World::Push(BodyId body, const Vec& push, const Vec& point)
{
    JPH::Body* its = inside->Loose(body);
    if (its == nullptr || !Finite(push) || !Sane(point))
        return false;
    inside->WakeIt(*its);
    its->AddImpulse(To(push, inside->settings.unit), To(point, inside->settings.unit));
    return true;
}

bool World::AddSpeed(BodyId body, const Vec& speed, const Vec& spin)
{
    JPH::Body* its = inside->Loose(body);
    if (its == nullptr || !Sane(speed) || !Finite(spin))
        return false;
    inside->WakeIt(*its);
    its->SetLinearVelocityClamped(its->GetLinearVelocity() + To(speed, inside->settings.unit));
    its->SetAngularVelocityClamped(its->GetAngularVelocity() + To(spin));
    return true;
}

bool World::Blow(BodyId body, const Vec& force)
{
    JPH::Body* its = inside->Loose(body);
    if (its == nullptr || !Finite(force))
        return false;
    inside->WakeIt(*its);
    its->AddForce(To(force, inside->settings.unit));
    return true;
}

bool World::Hold(BodyId body, const Grip& grip, const Vec& to)
{
    JPH::Body* its = inside->Loose(body);
    if (its == nullptr || !Sane(grip) || !Sane(to))
        return false;
    inside->WakeIt(*its);
    inside->Of(*its).awake = true;
    Pulls::Pull& pull = inside->pulls.all[body.value];
    pull.held = true;
    pull.grip = grip;
    pull.to = To(to, inside->settings.unit);
    return true;
}

bool World::MoveHold(BodyId body, const Vec& to)
{
    const auto at = inside->pulls.all.find(body.value);
    if (at == inside->pulls.all.end() || !at->second.held || !Sane(to))
        return false;
    at->second.to = To(to, inside->settings.unit);
    return true;
}

bool World::LetGo(BodyId body)
{
    const auto at = inside->pulls.all.find(body.value);
    if (at == inside->pulls.all.end() || !at->second.held)
        return false;
    JPH::Body& its = *inside->Find(body);
    inside->Of(its).awake = at->second.wet;
    Inside::Settle(inside->Of(its), its);
    at->second.held = false;
    if (!at->second.wet)
        inside->pulls.all.erase(at);
    return true;
}

bool World::Enter(BodyId body, const Medium& medium)
{
    JPH::Body* its = inside->Loose(body);
    if (its == nullptr || !Sane(medium))
        return false;
    Pulls::Pull& pull = inside->pulls.all[body.value];
    pull.wet = true;
    pull.medium = medium;
    inside->Of(*its).awake = true;
    its->GetMotionProperties()->SetGravityFactor(medium.gravity);
    inside->WakeIt(*its);
    return true;
}

bool World::Leave(BodyId body)
{
    const auto at = inside->pulls.all.find(body.value);
    if (at == inside->pulls.all.end() || !at->second.wet)
        return false;
    JPH::Body& its = *inside->Find(body);
    its.GetMotionPropertiesUnchecked()->SetGravityFactor(1);
    if (its.IsDynamic())
        inside->WakeIt(its);
    at->second.wet = false;
    inside->Of(its).awake = at->second.held;
    Inside::Settle(inside->Of(its), its);
    if (!at->second.held)
        inside->pulls.all.erase(at);
    return true;
}
} // namespace bodies
} // namespace septim
