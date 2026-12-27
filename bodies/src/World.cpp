#include "septim/bodies/World.h"

#include "Inside.h"
#include "septim/jolt/Start.h"

#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>

#include <algorithm>
#include <cmath>

namespace septim
{
namespace bodies
{
namespace
{
JPH::EMotionType TypeOf(Motion motion)
{
    return motion == Motion::Loose    ? JPH::EMotionType::Dynamic
           : motion == Motion::Driven ? JPH::EMotionType::Kinematic
                                      : JPH::EMotionType::Static;
}

JPH::ObjectLayer LayerOf(Motion motion)
{
    return motion == Motion::Still ? STILL : motion == Motion::Driven ? DRIVEN : MOVES;
}

// Whether a body can have it: the same both ways, and more than nothing about every axis.
bool Sensible(const float (&m)[9])
{
    for (const float value : m)
        if (!std::isfinite(value))
            return false;
    const float most = std::max({m[0], m[4], m[8]});
    if (std::min({m[0], m[4], m[8]}) <= most * 1e-4f)
        return false;
    for (const auto& pair : {std::pair<int, int>(1, 3), {2, 6}, {5, 7}})
        if (std::abs(m[pair.first] - m[pair.second]) > most * 1e-2f)
            return false;
    const float two = m[0] * m[4] - m[1] * m[1];
    const float three =
        m[0] * (m[4] * m[8] - m[5] * m[5]) - m[1] * (m[1] * m[8] - m[5] * m[2]) + m[2] * (m[1] * m[5] - m[4] * m[2]);
    return two > 0 && three > 0;
}
} // namespace

World::World(const Settings& its)
{
    jolt::Start();
    inside = std::make_unique<Inside>(its);
}

World::~World()
{
    for (auto& [number, tied] : inside->joints)
        inside->Untie(tied);
    JPH::BodyIDVector all;
    inside->system.GetBodies(all);
    for (const JPH::BodyID& body : all)
    {
        if (inside->Bodies().IsAdded(body))
            inside->Bodies().RemoveBody(body);
        inside->Bodies().DestroyBody(body);
    }
}

BodyId World::Add(const Body& body, std::string* wrong)
{
    const auto fail = [&](const char* why)
    {
        if (wrong != nullptr)
            *wrong = why;
        return BodyId();
    };
    const float unit = inside->settings.unit;
    if (!body.shape)
        return fail("a body without a shape");
    const Shape::Data& form = *body.shape.Inside();
    if (form.unit != unit)
        return fail("the shape was made for another unit");
    if (!Sane(body.place))
        return fail("the place is not a number");
    if (!Sane(body.speed) || !Finite(body.spin) || !Sane(body.middle))
        return fail("the speed, spin or middle is not a number");
    if (!Size(body.weight) || !Size(body.friction) || !Size(body.bounce) || !Size(body.damping) ||
        !Size(body.spinDamping) || !Size(body.topSpeed) || !Size(body.topSpin) || !Size(body.rest.seconds) ||
        !Size(body.rest.way) || body.rounds > MOST_ROUNDS)
        return fail("a weight, friction, bounce, damping, top speed or rest is not a number, or below 0");

    const bool canFall = body.weight > 0;
    if (canFall && form.hasMesh)
        return fail("a body with weight needs a shape made for loose things");
    if (canFall && body.zone)
        return fail("a zone has no weight");
    const Motion motion = body.motion == Motion::Loose && !canFall ? Motion::Still : body.motion;
    const bool loose = motion == Motion::Loose;

    JPH::RefConst<JPH::Shape> shape = form.shape;
    JPH::BodyCreationSettings settings(shape, To(body.place.at, unit), To(body.place.turn), TypeOf(motion),
                                       LayerOf(motion));
    settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
    if (canFall)
    {
        if (Sensible(body.inertia))
        {
            const JPH::Vec3 offset = To(body.middle, unit) - shape->GetCenterOfMass();
            shape = new JPH::OffsetCenterOfMassShape(shape, offset);
            settings.SetShape(shape);
            settings.mMassPropertiesOverride.mMass = body.weight;
            JPH::Mat44& inertia = settings.mMassPropertiesOverride.mInertia;
            inertia = JPH::Mat44::sIdentity();
            for (JPH::uint row = 0; row < 3; ++row)
                for (JPH::uint column = 0; column < 3; ++column)
                    inertia(row, column) =
                        (body.inertia[row * 3 + column] + body.inertia[column * 3 + row]) * 0.5f * unit * unit;
        }
        else
        {
            settings.mMassPropertiesOverride = shape->GetMassProperties();
            if (!(settings.mMassPropertiesOverride.mMass > 0))
                return fail("a shape without a volume needs an inertia");
            settings.mMassPropertiesOverride.ScaleToMass(body.weight);
        }
        settings.mLinearDamping = body.damping;
        settings.mAngularDamping = body.spinDamping;
        settings.mMaxLinearVelocity = body.topSpeed * unit;
        settings.mMaxAngularVelocity = body.topSpin * SPINS_OVER;
        settings.mMotionQuality = JPH::EMotionQuality::LinearCast; // Looks ahead along the way of what is fast.
        settings.mEnhancedInternalEdgeRemoval = true;              // Slides over the seams of a floor.
        if (loose)
        {
            settings.mLinearVelocity = To(body.speed, unit);
            settings.mAngularVelocity = To(body.spin);
        }
    }
    else
    {
        settings.mMassPropertiesOverride.mMass = 1; // Of no use, but Jolt wants one.
        settings.mMassPropertiesOverride.mInertia = JPH::Mat44::sIdentity();
    }
    if (canFall || motion == Motion::Driven)
    {
        settings.mAllowDynamicOrKinematic = true;
        settings.mCollideKinematicVsNonDynamic = true; // A person against a trap that moves.
    }
    settings.mIsSensor = body.zone;
    settings.mFriction = body.friction;
    settings.mRestitution = body.bounce;
    settings.mUserData = body.user;

    JPH::Body* made = inside->Bodies().CreateBody(settings);
    if (made == nullptr)
        return fail("there are too many bodies: see Settings::mostBodies");
    Inside::Kept& its = inside->Of(*made);
    its = Inside::Kept();
    its.rest = body.rest;
    its.motion = motion;
    its.zone = body.zone;
    its.canFall = canFall;
    its.rounds = body.rounds;
    if (canFall)
    {
        JPH::MotionProperties& moves = *made->GetMotionPropertiesUnchecked();
        moves.SetNumVelocityStepsOverride(Inside::RoundsOf(its));
        const JPH::Mat44 axes = JPH::Mat44::sRotation(moves.GetInertiaRotation());
        its.light = axes.Transposed3x3()
                        .Multiply3x3(moves.GetLocalSpaceInverseInertiaUnchecked())
                        .Multiply3x3(axes)
                        .GetDiagonal3();
    }
    its.shape = shape;
    its.name = {Id(made->GetID()), body.user, body.layer};
    made->SetCollisionGroup(JPH::CollisionGroup(inside->asking, made->GetID().GetIndex(), 0));
    its.reach = Inside::Reach(*made->GetShape());
    its.rounding = form.rounding;
    inside->roundest = std::max(inside->roundest, its.rounding);
    if (its.zone)
        inside->touching.AddZone(made->GetID());
    its.core = form.core - made->GetShape()->GetCenterOfMass();
    its.inner = form.inner;
    Inside::Remember(its, *made);
    Inside::Went(its, *made);
    Inside::Settle(its, *made);
    inside->Bodies().AddBody(made->GetID(),
                             loose && body.awake ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    inside->touching.Changed(made->GetID());
    inside->Stir(*made);
    if (wrong != nullptr)
        wrong->clear();
    return Id(made->GetID());
}

void World::Remove(BodyId body, Others others)
{
    if (!Has(body))
        return;
    TakeOut(body, others);
    inside->pulls.all.erase(body.value);
    inside->Loosen(*inside->Find(body));
    inside->Drop(*inside->Find(body));
    while (!inside->Of(*inside->Find(body)).joints.empty())
        RemoveJoint({inside->Of(*inside->Find(body)).joints.back()});
    inside->Of(*inside->Find(body)).shape = nullptr;
    inside->touching.RemoveZone(Id(body));
    inside->Bodies().DestroyBody(Id(body));
}

bool World::TakeOut(BodyId body, Others others)
{
    const JPH::Body* its = inside->Find(body);
    if (its == nullptr || !its->IsInBroadPhase())
        return false;
    if (others == Others::Wake && !its->IsSensor())
        inside->WakeOthers(*its);
    inside->Bodies().RemoveBody(its->GetID());
    inside->touching.Changed(its->GetID());
    inside->EnableAll(*its);
    inside->Remember(inside->Of(*its), *its);
    return true;
}

bool World::PutBack(BodyId body)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || its->IsInBroadPhase())
        return false;
    inside->Bodies().AddBody(its->GetID(), JPH::EActivation::DontActivate);
    inside->touching.Changed(its->GetID());
    inside->EnableAll(*its);
    inside->Stir(*its);
    return true;
}

bool World::Step(JPH::JobSystem* workers)
{
    Inside& in = *inside;
    const auto active = [&](const auto& use)
    {
        const JPH::BodyID* list = in.system.GetActiveBodiesUnsafe(JPH::EBodyType::RigidBody);
        for (JPH::uint32 i = 0, count = in.system.GetNumActiveBodies(JPH::EBodyType::RigidBody); i < count; ++i)
            use(*in.Find(list[i]));
    };

    // What was driven in the last step and is not now stands.
    for (const JPH::BodyID& id : in.drivenLast)
    {
        JPH::Body* body = in.Find(id);
        if (body == nullptr || !body->IsKinematic() || in.Of(*body).drive == in.steps + 1)
            continue;
        body->SetLinearVelocity(JPH::Vec3::sZero());
        body->SetAngularVelocity(JPH::Vec3::sZero());
    }
    in.drivenLast.swap(in.drivenNext);
    in.drivenNext.clear();

    // Everything starts this step where it is.
    const auto remember = [&](const std::vector<JPH::BodyID>& list)
    {
        for (const JPH::BodyID& id : list)
            if (const JPH::Body* body = in.Find(id))
                Inside::Remember(in.Of(*body), *body);
    };
    remember(in.movedLast);
    in.awakeBefore.clear();
    std::uint32_t loose = 0;
    active(
        [&](JPH::Body& body)
        {
            in.awakeBefore.push_back(body.GetID());
            loose += body.IsDynamic() ? 1 : 0;
            Inside::Given(in.Of(body), body);
            in.Of(body).looked = in.steps + 1;
            in.depths[body.GetID().GetIndex()].store(0, std::memory_order_relaxed);
        });
    remember(in.awakeBefore);

    in.Brake();
    in.pulls.Listen(in.system);
    const JPH::EPhysicsUpdateError error = in.system.Update(
        STEP, PARTS, &in.temporary,
        workers != nullptr && loose >= WORTH_THREADS ? workers : static_cast<JPH::JobSystem*>(&in.alone));

    ++in.steps;
    moved.clear();
    in.movedLast.clear();
    const auto tell = [&](const JPH::Body& body)
    {
        if (in.Of(body).in)
            return; // It comes with what it sticks in.
        Inside::Went(in.Of(body), body);
        in.Of(body).step = in.steps;
        in.movedLast.push_back(body.GetID());
        moved.push_back(in.Tell(body));
        in.Carry(body);
        for (const BodyId& id : in.Of(body).carries)
        {
            in.movedLast.push_back(Id(id));
            moved.push_back(in.Tell(*in.Find(id)));
        }
    };
    active(
        [&](JPH::Body& body)
        {
            in.TurnBack(body);
            in.Rests(body);
            tell(body);
        });
    for (const JPH::BodyID& id : in.awakeBefore)
    {
        JPH::Body* body = in.Find(id);
        if (body == nullptr || in.Of(*body).step == in.steps)
            continue;
        in.TurnBack(*body);
        tell(*body); // It fell asleep.
    }
    // By their numbers. Several that wake in one step do so in the order in which Jolt comes upon them, and that is
    // another one in a world that was restored.
    std::sort(in.movedLast.begin(), in.movedLast.end());
    std::sort(moved.begin(), moved.end(),
              [](const State& a, const State& b) { return a.body.value < b.body.value; });
    in.touching.Watch();
    in.touching.Tell(touches);
    in.touching.CountUnder();
    return error == JPH::EPhysicsUpdateError::None;
}

bool World::Has(BodyId body) const { return inside->Find(body) != nullptr; }

State World::Read(BodyId body) const
{
    const JPH::Body* its = inside->Find(body);
    return its != nullptr ? inside->Tell(*its) : State();
}

Place World::Between(BodyId body, float share) const
{
    const JPH::Body* its = inside->Find(body);
    if (its == nullptr)
        return {};
    const Inside::Kept& before = inside->Of(*its);
    const float part = std::isfinite(share) ? std::clamp(share, 0.0f, 1.0f) : 1.0f;
    if (before.in)
    {
        const Place in = Between(before.in, part);
        const JPH::Quat turn = To(in.turn);
        return {From(To(in.at, inside->settings.unit) + turn * before.inAt, inside->settings.unit),
                From((turn * before.inTurn).Normalized())};
    }
    if (its->IsStatic() || part == 1.0f)
        return {From(its->GetPosition(), inside->settings.unit), From(its->GetRotation())};
    // The middle goes straight on while the rest turns about it.
    const JPH::Quat turn = before.turn.SLERP(its->GetRotation(), part).Normalized();
    const JPH::Vec3 middle = before.middle + part * (its->GetCenterOfMassPosition() - before.middle);
    return {From(middle - turn * its->GetShape()->GetCenterOfMass(), inside->settings.unit), From(turn)};
}

bool World::Put(BodyId body, const Place& place, Others others)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !Sane(place))
        return false;
    Inside::Kept& kept = inside->Of(*its);
    const JPH::Vec3 at = To(place.at, inside->settings.unit);
    const JPH::Quat turn = To(place.turn);
    // The game puts everybody in his place in each step, also who stands still. That may cost nothing.
    const bool stays = its->IsKinematic() && turn == its->GetRotation() &&
                       at + turn * its->GetShape()->GetCenterOfMass() == its->GetCenterOfMassPosition();
    if (!stays)
    {
        if (others == Others::Wake && its->IsInBroadPhase() && !its->IsSensor())
            inside->WakeOthers(*its);
        ++kept.puts;
        inside->Forget(*its);
        inside->Forgive(*its);
        inside->Bodies().SetPositionAndRotation(its->GetID(), at, turn, JPH::EActivation::DontActivate);
        inside->touching.Changed(its->GetID());
        if (others == Others::Wake)
            inside->Stir(*its);
        Inside::Settle(kept, *its);
    }
    Inside::Remember(kept, *its);
    if (const BodyId in = kept.in)
        Stick(body, in);
    inside->Carry(*its);
    return true;
}

bool World::Load(const State& state)
{
    JPH::Body* its = inside->Find(state.body);
    if (its == nullptr || !Sane(state.place) || !Sane(state.speed) || !Finite(state.spin))
        return false;
    Put(state.body, state.place, Others::Sleep);
    if (!its->IsDynamic())
        return true;
    if (state.awake && its->IsInBroadPhase())
        inside->WakeIt(*its);
    else
        inside->Bodies().DeactivateBody(its->GetID());
    const float share = state.awake ? 1.0f : 0.0f;
    its->SetLinearVelocityClamped(To(state.speed, inside->settings.unit) * share);
    its->SetAngularVelocityClamped(To(state.spin) * share);
    Inside::Went(inside->Of(*its), *its);
    return true;
}

bool World::SetSpeed(BodyId body, const Vec& speed, const Vec& spin)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || its->IsStatic() || !Sane(speed) || !Finite(spin))
        return false;
    const JPH::Vec3 way = To(speed, inside->settings.unit), round = To(spin);
    if (way != JPH::Vec3::sZero() || round != JPH::Vec3::sZero())
        Wake(body);
    its->SetLinearVelocityClamped(way);
    its->SetAngularVelocityClamped(round);
    return true;
}

bool World::Wake(BodyId body)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || its->IsStatic() || !its->IsInBroadPhase())
        return false;
    inside->WakeIt(*its);
    return true;
}

bool World::Sleep(BodyId body)
{
    const JPH::Body* its = inside->Find(body);
    if (its == nullptr || its->IsStatic())
        return false;
    inside->Bodies().DeactivateBody(its->GetID());
    return true;
}

bool World::SetWeight(BodyId body, float weight)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !inside->Of(*its).canFall || !std::isfinite(weight) || weight <= 0)
        return false;
    its->GetMotionProperties()->ScaleToMass(weight);
    return true;
}

bool World::SetTopSpeed(BodyId body, float speed, float spin)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || its->IsStatic() || !Size(speed) || !Size(spin))
        return false;
    its->GetMotionProperties()->SetMaxLinearVelocity(speed * inside->settings.unit);
    its->GetMotionProperties()->SetMaxAngularVelocity(spin * SPINS_OVER);
    return true;
}

bool World::SetSize(BodyId body, float size)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !std::isfinite(size) || size <= 0)
        return false;
    Inside::Kept& kept = inside->Of(*its);
    const JPH::Shape::ShapeResult made = kept.shape->ScaleShape(JPH::Vec3::sReplicate(size));
    if (made.HasError())
        return false;
    inside->Bodies().SetShape(its->GetID(), made.Get(), false, JPH::EActivation::DontActivate);
    inside->touching.Changed(its->GetID());
    const float grown = size / kept.size;
    if (kept.canFall)
    {
        kept.light /= grown * grown;
        inside->SetInertia(*its);
    }
    kept.reach *= grown;
    kept.rounding *= grown;
    inside->roundest = std::max(inside->roundest, kept.rounding);
    kept.core *= grown;
    kept.inner *= grown;
    kept.size = size;
    for (const std::uint32_t number : kept.joints)
        inside->Tie(number, inside->joints.at(number));
    Inside::Remember(kept, *its);
    for (const BodyId id : kept.carries)
        inside->Of(*inside->Find(id)).inAt *= grown;
    inside->Carry(*its);
    if (its->IsDynamic())
        inside->WakeIt(*its);
    inside->Stir(*its);
    return true;
}

bool World::SetMiddle(BodyId body, const Vec& middle)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !inside->Of(*its).canFall || !Sane(middle))
        return false;
    Inside::Kept& kept = inside->Of(*its);
    const JPH::Shape* bare = kept.shape;
    if (bare->GetSubType() == JPH::EShapeSubType::OffsetCenterOfMass)
        bare = static_cast<const JPH::OffsetCenterOfMassShape*>(bare)->GetInnerShape();
    const JPH::RefConst<JPH::Shape> shape =
        new JPH::OffsetCenterOfMassShape(bare, To(middle, inside->settings.unit) - bare->GetCenterOfMass());
    const JPH::Shape::ShapeResult made = shape->ScaleShape(JPH::Vec3::sReplicate(kept.size));
    if (made.HasError())
        return false;
    const JPH::Vec3 further = made.Get()->GetCenterOfMass() - its->GetShape()->GetCenterOfMass();
    // It goes on as it went: its new middle has the speed that the thing has there.
    if (!its->IsStatic())
        its->SetLinearVelocityClamped(its->GetLinearVelocity() +
                                      its->GetAngularVelocity().Cross(its->GetRotation() * further));
    inside->Bodies().SetShape(its->GetID(), made.Get(), false, JPH::EActivation::DontActivate);
    inside->touching.Changed(its->GetID());
    kept.shape = shape;
    kept.middle += kept.turn * further;
    kept.core -= further;
    kept.reach = Inside::Reach(*made.Get());
    Inside::Settle(kept, *its);
    for (const std::uint32_t number : kept.joints)
        inside->Tie(number, inside->joints.at(number));
    if (its->IsDynamic())
        inside->WakeIt(*its);
    return true;
}

Vec World::Middle(BodyId body) const
{
    const JPH::Body* its = inside->Find(body);
    return its != nullptr ? From(inside->Of(*its).shape->GetCenterOfMass(), inside->settings.unit) : Vec();
}

bool World::SetShape(BodyId body, const Shape& shape)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !shape || shape.Inside()->unit != inside->settings.unit)
        return false;
    Inside::Kept& kept = inside->Of(*its);
    if (kept.canFall)
        return false;
    const Shape::Data& form = *shape.Inside();
    JPH::RefConst<JPH::Shape> made = form.shape;
    if (kept.size != 1)
    {
        const JPH::Shape::ShapeResult scaled = form.shape->ScaleShape(JPH::Vec3::sReplicate(kept.size));
        if (scaled.HasError())
            return false;
        made = scaled.Get();
    }
    if (its->IsInBroadPhase() && !kept.zone)
        inside->WakeOthers(*its);
    // The place stays, and the middle need not.
    kept.middle += kept.turn * (made->GetCenterOfMass() - its->GetShape()->GetCenterOfMass());
    inside->Bodies().SetShape(its->GetID(), made, false, JPH::EActivation::DontActivate);
    inside->touching.Changed(its->GetID());
    kept.shape = form.shape;
    kept.reach = Inside::Reach(*made);
    kept.rounding = form.rounding * kept.size;
    inside->roundest = std::max(inside->roundest, kept.rounding);
    kept.core = form.core * kept.size - made->GetCenterOfMass();
    Inside::Settle(kept, *its);
    for (const std::uint32_t number : kept.joints)
        inside->Tie(number, inside->joints.at(number));
    inside->Stir(*its);
    return true;
}

bool World::SetMotion(BodyId body, Motion motion)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr)
        return false;
    Inside::Kept& kept = inside->Of(*its);
    if (motion == kept.motion)
        return true;
    if ((motion == Motion::Loose && !kept.canFall) || (motion != Motion::Still && !its->CanBeKinematicOrDynamic()))
        return false;
    if (kept.motion == Motion::Loose)
        LetGo(body);
    const State before = inside->Tell(*its);
    const bool stuck = static_cast<bool>(kept.in);
    inside->Loosen(*its);
    kept.motion = motion;
    inside->Bodies().SetMotionType(its->GetID(), TypeOf(motion), JPH::EActivation::DontActivate);
    inside->Bodies().SetObjectLayer(its->GetID(), LayerOf(motion));
    if (motion == Motion::Loose)
    {
        Inside::Settle(kept, *its); // The time in which it was held is no time at rest, or it falls asleep in the air.
        inside->WakeIt(*its);
    }
    if (motion == Motion::Loose && stuck)
    {
        its->SetLinearVelocityClamped(To(before.speed, inside->settings.unit));
        its->SetAngularVelocityClamped(To(before.spin));
    }
    return true;
}

bool World::Drive(BodyId body, const Place& place)
{
    JPH::Body* its = inside->Find(body);
    if (its == nullptr || !its->IsKinematic() || !its->IsInBroadPhase() || !Sane(place) || inside->Of(*its).in)
        return false;
    inside->Bodies().MoveKinematic(its->GetID(), To(place.at, inside->settings.unit), To(place.turn), STEP);
    Inside::Kept& kept = inside->Of(*its);
    if (kept.drive != inside->steps + 1)
        inside->drivenNext.push_back(its->GetID());
    kept.drive = inside->steps + 1;
    return true;
}

JPH::PhysicsSystem& World::Physics() { return inside->system; }
const JPH::PhysicsSystem& World::Physics() const { return inside->system; }

Met World::WhoIs(const JPH::BodyID& body) const
{
    const JPH::Body* its = inside->Find(body);
    Met met;
    if (its != nullptr && inside->Mine(*its))
    {
        met.who = inside->Of(*its).name;
        met.zone = inside->Of(*its).zone;
    }
    return met;
}

Met World::WhoIs(const JPH::Body& body, const JPH::SubShapeID& piece) const
{
    Met met = WhoIs(body.GetID());
    if (met)
        Inside::Describe(body, piece, met.part, met.material);
    return met;
}
} // namespace bodies
} // namespace septim
