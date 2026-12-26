// What a world is made of: that of Jolt, and what this part keeps beside it.
#ifndef SEPTIM_BODIES_INSIDE_H
#define SEPTIM_BODIES_INSIDE_H

#include "septim/bodies/World.h"

#include "Convert.h"
#include "Rounding.h"
#include "Touching.h"

#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Constraints/Constraint.h>
#include <Jolt/Physics/PhysicsStepListener.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <tuple>

namespace septim
{
namespace bodies
{
constexpr int PARTS = 2;        // Of a step. With whole steps thin floors do not hold what falls fast.
constexpr float SPINS_OVER = 3; // Things pass the top spin of their file in today's game, up to this many times.
// Units a second: what comes down slower does not come up again. A ball does at 98 and does not at 85. [measured]
constexpr float LEAST_BOUNCE = 92;
// Units. What is deeper in each other goes apart no faster than from this depth: it slides, and does not jump.
constexpr float EASES_FROM = 0.5f;
constexpr float SLACK = 0.001f; // Metres that things may stay in each other. With 0.005 a high stack slides apart.
// Metres and radians that two bodies may move while Jolt uses their old touches again. Its own 0.001 and 0.035 make
// everything round roll on for ever, and with 0 a high stack slides apart.
constexpr float SAME_PLACE = 2e-5f, SAME_TURN = 3.5e-3f;
// Metres that a touch is seen before it comes: for what does not turn, and at most. The ends of a long thing that turns
// fast come down far quicker than its middle.
constexpr float LOOKS_AHEAD = 0.02f, LOOKS_FURTHEST = 0.05f;
// What moves more than this share of its thickness in a part of a step is looked ahead for along its whole way, and how
// far it may sink in then, as such a share too. With Jolt's own 0.75 a sword that hits with one end goes 0.3 units into
// the floor with the other, that swings down in the same step.
constexpr float LOOKS_FROM = 0.4f, SINKS = 0.05f;
// Of the solver: for what lies on the ground or in the air, for each loose thing more that is under it, and at most. In
// a stack of ten things 10 rounds are too few: it wanders and falls. All that touches goes round as often as the
// highest.
constexpr JPH::uint ROUNDS_ALONE = 10, ROUNDS_EACH = 20, ROUNDS = 50;
// Of what puts joints back in their place. With the 2 of Jolt an arm of a dead man that is dragged opens up to 3 units.
constexpr JPH::uint JOINT_ROUNDS = 4;
// What hangs on a joint with limits resists turning about each axis with at least this share of what it does about its
// heaviest. A sword does so 500 times less about its length than across it; at the hip of a dead man on the floor it
// spun at its top speed, and shook him for seconds.
constexpr float LEAST_EVEN = 0.02f;
// What is slower than this, in game units and radians a second, loses this share of both in each step. [measured]
constexpr float SLOW = 5.2f, SLOW_SPIN = 1.0f, SLOW_LOSES = 0.122f;
constexpr float LIES_ON = 1.0f; // Game units: what is this close to a body lies on it.
constexpr std::uint32_t MOST_ROUNDS = 200;
// From this many loose things awake on, the threads of the caller are used. With less to do, waking them takes longer
// than they save.
constexpr std::uint32_t WORTH_THREADS = 32;
constexpr float LARGEST = 1e7f; // Game units: no place in any game.

// What the game drives has a search tree of its own, or that of the loose things, which mostly sleep, would be made
// anew in each step in which somebody walks.
constexpr JPH::ObjectLayer STILL = 0, MOVES = 1, DRIVEN = 2;

class Layers final : public JPH::BroadPhaseLayerInterface
{
public:
    JPH::uint GetNumBroadPhaseLayers() const override { return 3; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
    {
        return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layer));
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
    {
        return layer == JPH::BroadPhaseLayer(STILL)   ? "still"
               : layer == JPH::BroadPhaseLayer(MOVES) ? "moves"
                                                      : "driven";
    }
#endif
};

// What never moves does not look for what never moves, and neither does what is driven: nothing stops it.
class LayerPairs final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer one, JPH::BroadPhaseLayer other) const override
    {
        return one == MOVES || other != JPH::BroadPhaseLayer(STILL);
    }
};

class Pairs final : public JPH::ObjectLayerPairFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer one, JPH::ObjectLayer other) const override
    {
        return one == MOVES || other == MOVES || (one == DRIVEN && other == DRIVEN);
    }
};

// The loose things that a body meets.
class OnlyLoose final : public JPH::BodyFilter
{
public:
    explicit OnlyLoose(const JPH::Body& itself) : body(itself) {}
    bool ShouldCollide(const JPH::BodyID& other) const override { return other != body.GetID(); }
    bool ShouldCollideLocked(const JPH::Body& other) const override
    {
        return other.IsDynamic() && body.GetCollisionGroup().CanCollide(other.GetCollisionGroup());
    }

private:
    const JPH::Body& body;
};

// What a body may not pass: no zone, and nothing that it does not meet.
class Stops final : public JPH::BodyFilter
{
public:
    explicit Stops(const JPH::Body& its) : body(its) {}
    bool ShouldCollideLocked(const JPH::Body& other) const override
    {
        return !other.IsSensor() && body.GetCollisionGroup().CanCollide(other.GetCollisionGroup());
    }

private:
    const JPH::Body& body;
};

// The geometric mean, so that something without bounce does not bounce on a floor that has some.
inline float Combine(float one, float other) { return std::sqrt(std::max(one, 0.0f) * std::max(other, 0.0f)); }

inline bool Sane(const Vec& v)
{
    return Finite(v) && std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)}) <= LARGEST;
}
inline bool Sane(const Place& p) { return Sane(p.at) && Finite(p.turn); }
inline bool Size(float value) { return std::isfinite(value) && value >= 0; }

inline JPH::BodyID Id(BodyId body) { return JPH::BodyID(body.value); }
inline BodyId Id(JPH::BodyID body) { return {body.GetIndexAndSequenceNumber()}; }

// What pulls at some bodies before each part of a step: a hand, and what they move in.
class Pulls final : public JPH::PhysicsStepListener
{
public:
    explicit Pulls(World::Inside& its) : inside(its) {}
    void OnStep(const JPH::PhysicsStepListenerContext& context) override;

    struct Pull
    {
        bool held = false, wet = false;
        Grip grip;
        JPH::Vec3 to = JPH::Vec3::sZero(); // In metres.
        Medium medium;
    };
    std::map<std::uint32_t, Pull> all; // By the number of the body.

    // Only while there is something to pull: with a listener Jolt goes through a whole step, also when everything
    // sleeps.
    void Listen(JPH::PhysicsSystem& system)
    {
        if (listens == !all.empty())
            return;
        listens = !all.empty();
        if (listens)
            system.AddStepListener(this);
        else
            system.RemoveStepListener(this);
    }

private:
    World::Inside& inside;
    bool listens = false;
};

struct World::Inside
{
    // What is kept beside each body, at its index.
    struct Kept
    {
        // The step before the last one.
        JPH::Vec3 middle = JPH::Vec3::sZero();
        JPH::Quat turn = JPH::Quat::sIdentity();
        // How it went at the end of the last step, and what the game gave it between that and this one.
        JPH::Vec3 speed = JPH::Vec3::sZero(), spin = JPH::Vec3::sZero();
        JPH::Vec3 given = JPH::Vec3::sZero(), givenSpin = JPH::Vec3::sZero();
        bool pushed = false; // It was given anything.
        // Where it began to lie still, and for how long it did.
        JPH::Vec3 restMiddle = JPH::Vec3::sZero();
        JPH::Quat restTurn = JPH::Quat::sIdentity();
        float restFor = 0;
        Rest rest;
        Motion motion = Motion::Still;
        bool zone = false;
        bool canFall = false;     // It has a weight.
        bool awake = false;       // Held or in water: it may not sleep.
        std::uint32_t drive = 0;  // The step that it was last driven for.
        std::uint32_t puts = 0;   // How often it was put somewhere.
        std::uint32_t rounds = 0; // As the game gave them, or 0.
        std::uint32_t under = 0;  // How many loose things it lay on after the last step, one on top of the other,
        std::uint32_t found = 0;  // and what is found of that in this one.
        std::vector<std::uint32_t> joints; // Their numbers.
        std::vector<BodyId> carries;       // What sticks in it.
        BodyId in;                         // What it sticks in itself, and its place there, in metres.
        JPH::Vec3 inAt = JPH::Vec3::sZero();
        JPH::Quat inTurn = JPH::Quat::sIdentity();
        JPH::Vec3 light = JPH::Vec3::sZero(); // Its own inverse inertia at this size, also while a joint changes it.
        float size = 1;
        JPH::RefConst<JPH::Shape> shape; // At size 1.
        Named name;
        float rounding = 0;                  // The largest of its triangles, in metres.
        float reach = 0;                     // From its middle to its furthest corner, in metres.
        JPH::Vec3 core = JPH::Vec3::sZero(); // A place inside it, from its middle, in metres.
        float inner = 0;                     // The largest ball about that place that fits in it, in metres.
        std::uint32_t looked = 0;            // The last step from the start of which it was awake.
        std::uint32_t back = 0;              // The last one in which it was turned back.
        std::uint32_t step = 0;              // The last one that told of it.
        std::uint32_t changed = 0;           // The last one after which zones looked at it again.
    };

    explicit Inside(const Settings& its)
        : settings(its), temporary(16 * 1024 * 1024), alone(JPH::cMaxPhysicsJobs), asking(new Asking(*this)),
          touching(*this), pulls(*this)
    {
        system.Init(its.mostBodies, 0, its.mostPairs, its.mostTouches, layers, layerPairs, pairs);
        system.SetGravity(To(its.gravity, its.unit));
        system.SetCombineFriction([](const JPH::Body& a, const JPH::SubShapeID&, const JPH::Body& b,
                                     const JPH::SubShapeID&) { return Combine(a.GetFriction(), b.GetFriction()); });
        system.SetCombineRestitution(
            [](const JPH::Body& a, const JPH::SubShapeID&, const JPH::Body& b, const JPH::SubShapeID&)
            { return Combine(a.GetRestitution(), b.GetRestitution()); });
        system.SetSimCollideBodyVsBody(
            [this](const JPH::Body& a, const JPH::Body& b, JPH::Mat44Arg placeA, JPH::Mat44Arg placeB,
                   JPH::CollideShapeSettings& how, JPH::CollideShapeCollector& found, const JPH::ShapeFilter& filter)
            { Collide(a, b, placeA, placeB, how, found, filter); });
        JPH::PhysicsSettings physics;
        physics.mMinVelocityForRestitution = LEAST_BOUNCE * its.unit;
        physics.mNumVelocitySteps = ROUNDS;
        physics.mPenetrationSlop = SLACK;
        physics.mMaxPenetrationDistance = EASES_FROM * its.unit;
        physics.mSpeculativeContactDistance = LOOKS_FURTHEST;
        physics.mLinearCastThreshold = LOOKS_FROM;
        physics.mLinearCastMaxPenetration = SINKS;
        physics.mBodyPairCacheMaxDeltaPositionSq = SAME_PLACE * SAME_PLACE;
        physics.mBodyPairCacheCosMaxDeltaRotationDiv2 = std::cos(SAME_TURN / 2);
        // This part says itself what lies still, for each body in its own time, and holds back the timer of Jolt until
        // then. Jolt adds only that what touches falls asleep together.
        physics.mTimeBeforeSleep = STEP;
        physics.mPointVelocitySleepThreshold = 1000;
        system.SetPhysicsSettings(physics);
        system.SetContactListener(&touching);
        kept.resize(its.mostBodies);
        depths = std::vector<std::atomic<float>>(its.mostBodies);
    }

    Settings settings;
    Layers layers;
    LayerPairs layerPairs;
    Pairs pairs;
    JPH::TempAllocatorImplWithMallocFallback temporary;
    JPH::JobSystemSingleThreaded alone;
    JPH::RefConst<Asking> asking;
    Touching touching;
    Pulls pulls;
    JPH::PhysicsSystem system;
    std::vector<Kept> kept;
    // How deep each body was in something that stands still, at most in this step, in metres. Several threads tell of
    // it.
    std::vector<std::atomic<float>> depths;
    std::vector<JPH::BodyID> movedLast, awakeBefore; // The last step.
    std::vector<JPH::BodyID> drivenLast, drivenNext;
    float roundest = 0; // The largest rounding of triangles that any body had, in metres.
    std::uint32_t steps = 0;

    JPH::Body* Find(BodyId body) const
    {
        return body ? system.GetBodyLockInterfaceNoLock().TryGetBody(Id(body)) : nullptr;
    }
    JPH::Body* Find(JPH::BodyID body) const { return system.GetBodyLockInterfaceNoLock().TryGetBody(body); }
    JPH::BodyInterface& Bodies() { return system.GetBodyInterfaceNoLock(); }
    Kept& Of(const JPH::Body& body) { return kept[body.GetID().GetIndex()]; }
    const Kept& Of(const JPH::Body& body) const { return kept[body.GetID().GetIndex()]; }

    // Where two bodies touch, or come near. Jolt gives the one that moves first, and only the other one can have
    // triangles.
    void Collide(const JPH::Body& a, const JPH::Body& b, JPH::Mat44Arg placeA, JPH::Mat44Arg placeB,
                 JPH::CollideShapeSettings& how, JPH::CollideShapeCollector& found,
                 const JPH::ShapeFilter& filter) const
    {
        if (!a.IsSensor() && !b.IsSensor())
            how.mMaxSeparationDistance = std::min(LOOKS_AHEAD + Turns(a) + Turns(b), LOOKS_FURTHEST);
        if (a.IsSensor() || b.IsSensor() || !Mine(b) || !(Of(b).rounding > 0))
            return JPH::PhysicsSystem::sDefaultSimCollideBodyVsBody(a, b, placeA, placeB, how, found, filter);
        Rounding rounded(found, *b.GetShape(), Of(b).size, how.mMaxSeparationDistance);
        how.mMaxSeparationDistance += Of(b).rounding;
        JPH::PhysicsSystem::sDefaultSimCollideBodyVsBody(a, b, placeA, placeB, how, rounded, filter);
    }

    // See Seams.cpp. Whether a touch of a loose body, as Jolt tells it from the middle of that body, is none.
    bool Covered(const JPH::Body& body, const JPH::Body& other, const JPH::CollideShapeResult& hit) const;

    // See Blows.cpp. What a floor still has to brake after a blow into it, as weight times metres a second.
    struct Owed
    {
        JPH::BodyID body, floor;
        JPH::SubShapeID piece, under;                                  // Of the body, of the floor.
        JPH::Vec3 arm = JPH::Vec3::sZero(), away = JPH::Vec3::sZero(); // From the middle of the body; out of the floor.
        float brake = 0;
        std::size_t number = 0; // As they came.
    };
    std::vector<Owed> owes;
    std::mutex owing;
    void Soften(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                JPH::ContactSettings& settingsOf) const;
    void Answered(const JPH::Body& a, const JPH::Body& b, const JPH::SolvedContactManifold& answer);
    void Brake();
    void Forgive(const JPH::Body& body); // It is somewhere else now.
    static void Given(Kept& its, const JPH::Body& body)
    {
        its.given = body.GetLinearVelocity() - its.speed;
        its.givenSpin = body.GetAngularVelocity() - its.spin;
        its.pushed = its.given != JPH::Vec3::sZero() || its.givenSpin != JPH::Vec3::sZero();
    }
    static void Went(Kept& its, const JPH::Body& body)
    {
        its.speed = body.IsStatic() ? JPH::Vec3::sZero() : body.GetLinearVelocity();
        its.spin = body.IsStatic() ? JPH::Vec3::sZero() : body.GetAngularVelocity();
    }

    // See Bounces.cpp. How much bounce makes a thing come up as fast as it does with whole steps.
    void Bounce(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                JPH::ContactSettings& settingsOf) const;

    struct Tied
    {
        Joint joint;
        bool locked = false;
        JPH::Ref<JPH::Constraint> holds, lock;
    };
    std::map<std::uint32_t, Tied> joints;
    std::uint32_t lastJoint = 0;

    // See Joining.cpp.
    void Tie(std::uint32_t number, Tied& tied); // Anew, when it was tied already.
    void Untie(Tied& tied);
    void Enable(const Tied& tied);
    void EnableAll(const JPH::Body& body);
    void Forget(const JPH::Body& body); // How hard its joints pulled in the last step, for it is elsewhere now.

    // See Sticking.cpp.
    void Carry(const JPH::Body& body); // What sticks in it comes along to where it is now.
    void Loosen(JPH::Body& body);      // It sticks in nothing any more.
    void Drop(const JPH::Body& body);  // Nothing sticks in it any more.
    // The same body, or tied to it by joints, also by way of others: two limbs of somebody.
    bool Together(BodyId one, BodyId other) const;

    static JPH::uint RoundsOf(const Kept& its)
    {
        return its.rounds != 0 ? its.rounds : std::min(ROUNDS_ALONE + ROUNDS_EACH * its.under, ROUNDS);
    }

    // From its middle to its furthest corner, in metres.
    static float Reach(const JPH::Shape& shape)
    {
        const JPH::AABox bounds = shape.GetLocalBounds(); // About its middle.
        return JPH::Vec3::sMax(bounds.mMin.Abs(), bounds.mMax.Abs()).Length();
    }

    static void Settle(Kept& its, JPH::Body& body)
    {
        its.restMiddle = body.GetCenterOfMassPosition();
        its.restTurn = body.GetRotation();
        its.restFor = 0;
        if (!body.IsStatic())
            body.ResetSleepTimer(); // Jolt counts too.
    }

    void Deepen(const JPH::Body& body, float depth)
    {
        std::atomic<float>& most = depths[body.GetID().GetIndex()];
        float now = most.load(std::memory_order_relaxed);
        while (depth > now && !most.compare_exchange_weak(now, depth, std::memory_order_relaxed))
            ;
    }

    static void Remember(Kept& its, const JPH::Body& body)
    {
        its.middle = body.GetCenterOfMassPosition();
        its.turn = body.GetRotation();
    }

    // Jolt looks ahead along the way of a body, but not along its turning: the end of a long thin thing that spins fast
    // can come out below a floor, and then the floor pushes it further down. So the core of a body may never pass a
    // surface that stands still. When it did, the body goes back to where it was before the step.
    void TurnBack(JPH::Body& body)
    {
        if (!body.IsDynamic())
            return;
        Kept& its = Of(body);
        const JPH::Vec3 from = its.middle + its.turn * its.core;
        const JPH::Vec3 way = body.GetCenterOfMassPosition() + body.GetRotation() * its.core - from;
        const float went = way.LengthSq();
        if (went < 1e-10f)
            return;
        // The ball about its core was nowhere deeper in anything than the body itself. When the core went less far than
        // what was left of that ball, it cannot have passed anything, and there is no need to look.
        const float left = its.inner - depths[body.GetID().GetIndex()].load(std::memory_order_relaxed);
        if (its.looked == steps && left > 0 && went < left * left)
            return;
        JPH::RayCastSettings bothSides;
        bothSides.mBackFaceModeConvex = JPH::EBackFaceMode::IgnoreBackFaces; // What is inside something may leave it.
        bothSides.mTreatConvexAsSolid = false;
        JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> first;
        const JPH::RRayCast ray(from, way);
        system.GetNarrowPhaseQueryNoLock().CastRay(ray, bothSides, first,
                                                   JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(STILL)),
                                                   JPH::SpecifiedObjectLayerFilter(STILL), Stops(body));
        if (!first.HadHit())
            return;
        // No longer towards the surface, and slower round, or the next step does the same.
        const JPH::Vec3 out =
            Find(first.mHit.mBodyID)
                ->GetWorldSpaceSurfaceNormal(first.mHit.mSubShapeID2, ray.GetPointOnRay(first.mHit.mFraction));
        const JPH::Vec3 away = out.Dot(way) > 0 ? -out : out;

        // Again so soon: it sticks in the surface, which pushes it down each time. Then it is lifted out of it, as far
        // as there is room.
        JPH::Vec3 lift = JPH::Vec3::sZero();
        if (its.back != 0 && steps - its.back < 5)
        {
            const JPH::AABox box = body.GetShape()->GetLocalBounds(); // About its middle.
            const JPH::Vec3 across = its.turn.Conjugated() * away;
            const float deepest = (its.middle - ray.GetPointOnRay(first.mHit.mFraction)).Dot(away) +
                                  box.GetCenter().Dot(across) - box.GetExtent().Dot(across.Abs());
            lift = std::max(-deepest, 0.0f) * away;
            JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> above;
            if (lift.LengthSq() > 0)
                system.GetNarrowPhaseQueryNoLock().CastRay(
                    JPH::RRayCast(from, lift), bothSides, above,
                    JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(STILL)),
                    JPH::SpecifiedObjectLayerFilter(STILL), Stops(body));
            if (above.HadHit())
                lift *= above.mHit.mFraction * 0.5f;
        }
        its.back = steps;
        Bodies().SetPositionAndRotation(body.GetID(), its.middle + lift - its.turn * body.GetShape()->GetCenterOfMass(),
                                        its.turn, JPH::EActivation::DontActivate);
        const JPH::Vec3 speed = body.GetLinearVelocity();
        body.SetLinearVelocity(speed - std::min(speed.Dot(away), 0.0f) * away);
        body.SetAngularVelocity(body.GetAngularVelocity() * 0.5f);
    }

    // For a body with a weight, when its joints or its size changed.
    void SetInertia(JPH::Body& body);

    // Once a step for each body that is awake.
    void Rests(JPH::Body& body)
    {
        Kept& its = Of(body);
        if (body.IsDynamic() && !its.awake && body.GetLinearVelocity().Length() < SLOW * settings.unit &&
            body.GetAngularVelocity().Length() < SLOW_SPIN)
        {
            body.SetLinearVelocity(body.GetLinearVelocity() * (1 - SLOW_LOSES));
            body.SetAngularVelocity(body.GetAngularVelocity() * (1 - SLOW_LOSES));
        }
        const float turned = 2 * (its.restTurn.Conjugated() * body.GetRotation()).GetXYZ().Length();
        const float way = (body.GetCenterOfMassPosition() - its.restMiddle).Length() + turned * its.reach;
        if (way > its.rest.way * settings.unit)
            Settle(its, body);
        else if (way > 0 && its.rest.seconds > 0)
        {
            // Where it lay comes along at `way` in `seconds`, so that it may creep at up to twice that. Otherwise each
            // limb of somebody who sinks slowly would begin anew at a moment of its own, and they would never all be
            // calm at once.
            const float along = std::min(its.rest.way * settings.unit * STEP / (its.rest.seconds * way), 1.0f);
            its.restMiddle += along * (body.GetCenterOfMassPosition() - its.restMiddle);
            its.restTurn = its.restTurn.SLERP(body.GetRotation(), along);
        }
        its.restFor += STEP;
        const bool goes = body.IsKinematic() && (body.GetLinearVelocity() != JPH::Vec3::sZero() ||
                                                 body.GetAngularVelocity() != JPH::Vec3::sZero());
        if (its.awake || goes || its.restFor < its.rest.seconds)
            body.ResetSleepTimer();
    }

    // One that is loose now, and in the world.
    JPH::Body* Loose(BodyId body) const
    {
        JPH::Body* its = Find(body);
        return its != nullptr && its->IsDynamic() && its->IsInBroadPhase() ? its : nullptr;
    }

    // How far its furthest corner goes round in one part of a step, in metres.
    float Turns(const JPH::Body& body) const
    {
        return body.IsStatic() || !Mine(body) ? 0 : body.GetAngularVelocity().Length() * Of(body).reach * STEP / PARTS;
    }

    // Another part may have put bodies of its own into the world, of which nothing is kept here.
    bool Mine(const JPH::Body& body) const { return Of(body).name.body == Id(body.GetID()); }

    static void Describe(const JPH::Body& body, JPH::SubShapeID where, std::uint32_t& part, std::uint32_t& material)
    {
        // Every piece was given both: see Shape.cpp.
        part = static_cast<std::uint32_t>(body.GetShape()->GetSubShapeUserData(where));
        material = static_cast<const Material*>(body.GetShape()->GetMaterial(where))->number;
    }

    // In metres, and 0 for all but triangles.
    float RoundingOf(const JPH::Body& body, JPH::SubShapeID where) const
    {
        return static_cast<const Material*>(body.GetShape()->GetMaterial(where))->rounding * Of(body).size;
    }

    State Tell(const JPH::Body& body) const
    {
        State state;
        state.body = Id(body.GetID());
        state.user = body.GetUserData();
        state.place = {From(body.GetPosition(), settings.unit), From(body.GetRotation())};
        if (!body.IsStatic())
        {
            state.speed = From(body.GetLinearVelocity(), settings.unit);
            state.spin = From(body.GetAngularVelocity());
        }
        state.awake = body.IsActive();
        if (const JPH::Body* in = Find(Of(body).in))
        {
            state.speed = From(in->GetPointVelocity(body.GetCenterOfMassPosition()), settings.unit);
            state.spin = From(in->GetAngularVelocity());
            state.awake = in->IsActive();
        }
        return state;
    }

    // Everything loose that lies on the body, or against it.
    void WakeOthers(const JPH::Body& body)
    {
        JPH::CollideShapeSettings close;
        close.mMaxSeparationDistance = LIES_ON * settings.unit + Of(body).rounding;
        close.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
        JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
        system.GetNarrowPhaseQueryNoLock().CollideShape(
            body.GetShape(), JPH::Vec3::sOne(), body.GetCenterOfMassTransform(), close, body.GetPosition(), found,
            JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(MOVES)), JPH::SpecifiedObjectLayerFilter(MOVES),
            OnlyLoose(body));
        for (const JPH::CollideShapeResult& hit : found.mHits)
            WakeIt(*Find(hit.mBodyID2));
    }

    // Two driven bodies that both stand touch nobody new. So who was put somewhere else counts as moving for a moment.
    void Stir(JPH::Body& body)
    {
        if (body.IsKinematic())
            WakeIt(body);
    }

    void WakeIt(JPH::Body& body)
    {
        if (!body.IsInBroadPhase())
            return;
        if (!body.IsActive())
            Settle(Of(body), body);
        Bodies().ActivateBody(body.GetID());
    }
};
} // namespace bodies
} // namespace septim

#endif
