// What sticks in something: an arrow in a crate, a bag that swings, or a limb.
#include "Inside.h"

#include <algorithm>

namespace septim
{
namespace bodies
{
void World::Inside::Carry(const JPH::Body& body)
{
    for (const BodyId id : Of(body).carries)
    {
        JPH::Body& its = *Find(id);
        Kept& own = Of(its);
        const JPH::Vec3 at = body.GetPosition() + body.GetRotation() * own.inAt;
        const JPH::Quat turn = (body.GetRotation() * own.inTurn).Normalized();
        if (its.IsInBroadPhase() && at.IsClose(its.GetPosition(), 1e-14f) && turn.IsClose(its.GetRotation(), 1e-14f))
            continue;
        Bodies().SetPositionAndRotation(its.GetID(), at, turn, JPH::EActivation::DontActivate);
        Remember(own, its);
        touching.Changed(its.GetID());
    }
}

void World::Inside::Loosen(JPH::Body& body)
{
    Kept& its = Of(body);
    if (!its.in)
        return;
    std::vector<BodyId>& all = Of(*Find(its.in)).carries;
    all.erase(std::remove(all.begin(), all.end(), Id(body.GetID())), all.end());
    its.in = BodyId();
    Settle(its, body);
}

void World::Inside::Drop(const JPH::Body& body)
{
    const std::vector<BodyId> all = Of(body).carries;
    for (const BodyId id : all)
        Loosen(*Find(id));
}

bool World::Inside::Together(BodyId one, BodyId other) const
{
    if (one == other)
        return true;
    if (Of(*Find(one)).joints.empty() || Of(*Find(other)).joints.empty())
        return false;
    std::vector<BodyId> known{one};
    for (size_t next = 0; next < known.size(); ++next)
        for (const std::uint32_t number : Of(*Find(known[next])).joints)
        {
            const Joint& joint = joints.at(number).joint;
            const BodyId far = joint.one == known[next] ? joint.other : joint.one;
            if (far == other)
                return true;
            // What never moves holds nothing together: two lamps on one ceiling.
            if (far && Of(*Find(far)).motion != Motion::Still &&
                std::find(known.begin(), known.end(), far) == known.end())
                known.push_back(far);
        }
    return false;
}

bool World::Stick(BodyId body, BodyId in)
{
    JPH::Body* its = inside->Find(body);
    const JPH::Body* other = inside->Find(in);
    if (its == nullptr || other == nullptr || its == other || !its->IsKinematic() || !inside->Mine(*other))
        return false;
    Inside::Kept& kept = inside->Of(*its);
    if (inside->Of(*other).in || !kept.carries.empty())
        return false;
    inside->Loosen(*its);
    its->SetLinearVelocity(JPH::Vec3::sZero());
    its->SetAngularVelocity(JPH::Vec3::sZero());
    inside->Bodies().DeactivateBody(its->GetID());
    const JPH::Quat back = other->GetRotation().Conjugated();
    kept.in = in;
    kept.inAt = back * (its->GetPosition() - other->GetPosition());
    kept.inTurn = (back * its->GetRotation()).Normalized();
    inside->Of(*other).carries.push_back(body);
    return true;
}

bool World::Unstick(BodyId body)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !inside->Of(*its).in)
        return false;
    inside->Loosen(*its);
    return true;
}
} // namespace bodies
} // namespace septim
